// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

// The M5Stack Arduino TAB5 SNTP code does not work
// working esp32 SNTP code borrowed from
// https://www.makerguides.com/how-to-synchronize-esp32-clock-with-sntp-server/
#include <Arduino.h>
#include <M5Unified.h>
#include <esp_sntp.h>
#include <utility/rtc/RTC_Base.hpp>

#include "nvs_config.h"
#include "synctime.h"

// copy local (system) time to the RTC
// date and time are written in a single RTC transaction: separate setDate() /
// setTime() calls could straddle a midnight rollover and leave the RTC a day
// off
static void set_rtc_from_local_time() {
  struct tm dt;
  getLocalTime(&dt);
  m5::rtc_date_t date(dt);
  m5::rtc_time_t time(dt);
  M5.Rtc.setDateTime(&date, &time);
  m5::rtc_datetime_t rtc;
  if (M5.Rtc.getDateTime(&rtc)) {
    log_d("RTC: %04d/%02d/%02d - %02d:%02d:%02d", rtc.date.year, rtc.date.month,
          rtc.date.date, rtc.time.hours, rtc.time.minutes, rtc.time.seconds);
  } else {
    log_d("RTC read back failed");
  }
}

static void notify(struct timeval *t) {
  set_rtc_from_local_time();
  Serial.println("Time synchronized");
}

static void setTimezone(const char *tz) {
  setenv("TZ", tz, 1);
  tzset();
}

// built-in defaults, used when wifi.txt has no "ntp server|TZ" line
static const char *DEFAULT_NTP_SERVER = "pool.ntp.org";
static const char *DEFAULT_TZ = "CET-1CEST,M3.5.0/02:00:00,M10.5.0/03:00:00";

// NTP server and time zone from the NVS wifi config (stored from wifi.txt on
// the SD card), read once: esp_sntp_setservername() keeps the pointer, so the
// strings must stay valid
static void get_time_config(const char *&server, const char *&tz) {
  static const char *cfg_server = nullptr;
  static const char *cfg_tz = nullptr;
  if (cfg_server == nullptr) {
    NETWORK_CFG cfg;
    if (read_wifi(cfg) && cfg.ntp_server != nullptr && cfg.tz != nullptr) {
      cfg_server = cfg.ntp_server;
      cfg_tz = cfg.tz;
    } else {
      cfg_server = DEFAULT_NTP_SERVER;
      cfg_tz = DEFAULT_TZ;
    }
    log_d("NTP server %s, TZ %s", cfg_server, cfg_tz);
  }
  server = cfg_server;
  tz = cfg_tz;
}

static void initSNTP(const char *server, const char *tz) {
  sntp_set_sync_interval(3 * 60 * 60 * 1000UL); // 3 hours
  sntp_set_time_sync_notification_cb(notify);
  esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
  // the configured server first, public pools as fall-back
  esp_sntp_setservername(0, server);
  esp_sntp_setservername(1, "0.europe.pool.ntp.org");
  esp_sntp_setservername(2, "1.pool.ntp.org");
  esp_sntp_init();
  setTimezone(tz);
}

static void wait4SNTP() {
  while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
    vTaskDelay(250);
    log_d("waiting for SNTP...");
  }
}

// SNTP sync is needed at least once every day
// the date stored in NVS prefs is compared with the RTC date
// datetime is SNTP synced if different, and NVS updated
// current RTC day as "yyyy-m-d" (only the date is needed, a single RTC read)
// returns false if the RTC can't be read
static bool read_rtc_day(String &day) {
  m5::rtc_date_t d;
  if (!M5.Rtc.getDate(&d)) {
    return false;
  }
  day = String(d.year) + "-" + String(d.month) + "-" + String(d.date);
  return true;
}

// sync the RTC with SNTP and store the new RTC day in NVS
static void sync_and_store_day() {
  sync_time();
  log_d("Time synced");
  RTC_DAY dt;
  if (!read_rtc_day(dt.day)) {
    log_d("RTC read failed after SNTP sync");
    return;
  }
  if (!write_dt(dt)) {
    log_d("error writing NVS SNTP day");
  }
}

void check_time() {
  String rtc_day;
  RTC_DAY dt;
  if (!read_rtc_day(rtc_day) || !read_dt(dt) || rtc_day != dt.day) {
    sync_and_store_day();
  }
}

// Initialize the RTC time with SNTP
// The M5 Arduino configTzTime() does not work at all
// But the esp32 code above does work
void sync_time() {
  const char *server, *tz;
  get_time_config(server, tz);
  initSNTP(server, tz);
  wait4SNTP();
  set_rtc_from_local_time();
}
