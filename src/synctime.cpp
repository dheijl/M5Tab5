// Copyright (c) 2023 @dheijl (danny.heijl@telenet.be)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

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

static void initSNTP(const char *tz) {
  sntp_set_sync_interval(3 * 60 * 60 * 1000UL); // 3 hours
  sntp_set_time_sync_notification_cb(notify);
  esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
  esp_sntp_setservername(0, "pool.ntp.org");
  esp_sntp_setservername(1, "0.be.pool.ntp.org");
  esp_sntp_setservername(2, "0.europe.pool.ntp.org");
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
  initSNTP("CET-1CEST,M3.5.0/02:00:00,M10.5.0/03:00:00");
  wait4SNTP();
  set_rtc_from_local_time();
}
