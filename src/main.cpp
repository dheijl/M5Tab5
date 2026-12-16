// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

// for monitor: sudo modprobe ch341 and/or cp210x

#include <Arduino.h>
#include <M5GFX.h>
#include <M5Unified.h>

#include "mpdcli.h"
#include "power.h"
#include "sdcard_fs.h"
#include "shakesleep.h"
#include "synctime.h"
#include "ui.h"
#include "wifi_connect.h"

#include "p1dongle.h"

static SD_Config sd_card;
static m5::rtc_datetime_t now;

static MPD_PLAYER mpd_pl;
static MpdState mpd_state;     // last queried player state
static uint32_t mpd_fetch_ms;  // millis() of that query
static P1_DATA dongle_data;

typedef struct task_timers {
  bool sec_elapsed;
  bool min_elapsed;
  bool five_min_elapsed;
  bool display_timer_elapsed;
  bool need_timesync;
} TASK_TIMERS;

const uint32_t DISPLAY_TIME_SECS = 20; // seconds display stays on after touch
const uint32_t MPD_REFRESH_SECS = 5;   // re-query MPD while the display is on
static uint32_t display_timer = 0;     // seconds since last touch

// CPU clock while the display is off (0 = don't change).
// Measuring: tap the screen, the battery current shown right after wake was
// measured before the clock is raised again, i.e. the idle current at this
// clock. Compare with 0 to see what it saves.
// Lower limit: the MIPI-DSI controller keeps streaming the framebuffer from
// PSRAM even with the panel asleep, and its memory bus clock follows the CPU
// clock. 40 MHz -> "lcd.dsi: can't fetch data from external memory fast
// enough, underrun" and a garbled screen. Supported: 360, 180, 90, 40, ...
const uint32_t IDLE_CPU_MHZ = 90;
static uint32_t full_cpu_mhz = 0; // clock at boot, restored on wake

static void set_cpu_mhz(uint32_t mhz);

static TASK_TIMERS UpdateTimers(bool sleeping);
static bool CheckTouch(int32_t &x, int32_t &y);
static void RefreshMpd();
static void TickMpd();
static bool UpdateStatus(const TASK_TIMERS &tasktimers);
static void CheckPowerOff();
static void ShowData();
static void log_ram();

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Power.setExtOutput(false, m5::ext_port_mask_t(255));
  WiFi.setPins(SDIO2_CLK, SDIO2_CMD, SDIO2_D0, SDIO2_D1, SDIO2_D2, SDIO2_D3,
               SDIO2_RST);

  Serial.begin(115200);
  // bring up the C6 (esp_hosted) in the background while we init the rest
  start_wifi_early();
  full_cpu_mhz = getCpuFrequencyMhz();
  Serial.printf("CPU %" PRIu32 " MHz, supported: %s\n", full_cpu_mhz,
                getSupportedCpuFrequencyMhz());
  // display
  M5.Display.setRotation(0);
  M5.Display.setTextDatum(top_left);
  M5.Display.fillScreen(DARKGREY);
  M5.Display.setTextColor(GREENYELLOW);
  M5.Display.setFont(&fonts::FreeMonoBold12pt7b);
  M5.Display.setTextScroll(true);
  M5.Display.waitDisplay();
  M5.Display.setBrightness(10);

  // display battery/power state on top line
  display_power_ui();

  // check battery low
  M5.Display.setCursor(0, 64);
  auto bat_info = get_power();
  if (bat_info.bat_present) {
    if ((bat_info.bat_level < 20) && !bat_info.ext_power) {
      M5.Display.println("Battery low - please connect external power.");
      vTaskDelay(2000);
      M5.Power.powerOff();
    }
  }
  // initialize NVS network config from SD if SD present
  NETWORK_CFG nw_cfg;
  if (SD_Config::read_wifi(nw_cfg)) {
    log_d("saving wifi to NVS: %s %s", nw_cfg.ssid, nw_cfg.psw);
    if (!write_wifi(nw_cfg)) {
      log_d("error writing NVS wifi!");
    }
  }
  // start wifi connection and show on topline
  connect_wifi();
  check_time();

  // display datetime on second line, using SNTP sync once a day
  display_date_time_ui();

  // initialize NVS player config from SD if SD present
  // needs WIFI for MDNS lookup
  MPD_PLAYER player;
  if (SD_Config::read_player(player)) {
    log_d("saving player to NVS: %s %s %s %d", player.player_name,
          player.player_hostname, player.player_ip, player.player_port);
    if (!write_player(player)) {
      log_d("error writing NVS player!");
    }
  }

  // connect to MPD player and show status
  if (!read_player(mpd_pl)) {
    mpd_pl.player_name = "NVS error";
    mpd_pl.player_hostname = "NVS error";
    mpd_pl.player_ip = "0.0.0.0";
    mpd_pl.player_port = 0;
  } else {
    ShowData();
  }

  M5.Display.setCursor(0, 64);
}

void loop() {
  static bool sleeping = false;

  // update timers
  TASK_TIMERS tasktimers = UpdateTimers(sleeping);
  // check touchscreen: wake up, or when awake operate the play/pause button
  // or refresh everything
  int32_t tx, ty;
  if (CheckTouch(tx, ty)) {
    display_timer = 0;
    if (!sleeping && mpd_button_hit(mpd_state, tx, ty)) {
      mpd_state = mpd_toggle_play(mpd_pl);
      mpd_fetch_ms = millis();
      display_mpd_ui(mpd_pl, mpd_state, mpd_state.elapsed);
    } else {
      sleeping = false;
      ShowData();
    }
  }
  // if display showing: update time/power status
  if (!sleeping) {
    sleeping = UpdateStatus(tasktimers);
  }
  // every 5 mins: check if on battery and not playing => poweroff
  if (tasktimers.five_min_elapsed)
    CheckPowerOff();
  // once every day: SNTP time sync needed
  if (tasktimers.need_timesync) {
    check_time();
  }
  // and continue
  vTaskDelay(100);
}

/// @brief CheckPowerOff: check every 5 minutes if poweroff desired
static void CheckPowerOff() {
  auto bi = get_power();
  if (!bi.bat_present) {
    return;
  }
  // battery low and not on external power
  if (bi.bat_level < 20 && !bi.ext_power) {
    WiFi.disconnect();
    M5.Power.powerOff();
  }
  WiFi.setSleep(false);
  // not playing and not on external power: power off, shake to wake
  if (!mpd_fetch_state(mpd_pl).is_playing() && !bi.ext_power) {
    WiFi.disconnect();
    shakeSleep();
  } else {
    WiFi.setSleep(true);
  }
}

/// @brief check if touchscreen pressed
/// @param x, y: touch position if pressed
/// @returns bool
static bool CheckTouch(int32_t &x, int32_t &y) {
  M5.update();
  auto touch = M5.Touch.getDetail();
  if (touch.wasPressed()) {
    x = touch.x;
    y = touch.y;
    return true;
  }
  return false;
}

/// @brief query MPD and redraw the mpd display
static void RefreshMpd() {
  mpd_state = mpd_fetch_state(mpd_pl);
  mpd_fetch_ms = millis();
  display_mpd_ui(mpd_pl, mpd_state, mpd_state.elapsed);
}

/// @brief once a second while the display is on: re-query MPD every
/// MPD_REFRESH_SECS (or when the song should have ended), otherwise just
/// advance the elapsed time locally. An unreachable player is only retried on
/// a tap, to avoid blocking the loop on connect timeouts.
static void TickMpd() {
  if (!mpd_state.ok()) {
    return;
  }
  float since_fetch = (millis() - mpd_fetch_ms) / 1000.0f;
  float elapsed = mpd_state.elapsed;
  if (mpd_state.is_playing()) {
    elapsed += since_fetch;
  }
  bool song_ended = mpd_state.is_playing() && mpd_state.duration > 0 &&
                    elapsed >= mpd_state.duration;
  if (since_fetch >= MPD_REFRESH_SECS || song_ended) {
    RefreshMpd();
  } else if (mpd_state.is_playing()) {
    display_mpd_progress_ui(mpd_state, elapsed);
  }
}

/// @brief show MPD and P1-Dongle data
static void ShowData() {
  // update power display (values without wifi and display, and still at the
  // idle CPU clock when waking up)
  display_power_ui();
  set_cpu_mhz(full_cpu_mhz);
  // prepare WiFi and display
  WiFi.setSleep(false);
  M5.Display.powerSaveOff();
  M5.Display.setBrightness(10);
  if (WiFi.status() != WL_CONNECTED) {
    connect_wifi();
  }
  // show mpd status
  RefreshMpd();
  // show P1 meter dongle data
  if (p1_request(dongle_data)) {
    display_dongle_ui(dongle_data);
  }
  WiFi.setSleep(true);
}

/// @brief the display is showing: update as necessary and enter sleep mode if
/// necessary
/// @param TASK_TIMERS
/// @returns bool: enter sleep or not(yet)
static bool UpdateStatus(const TASK_TIMERS &tasktimers) {

  if (tasktimers.sec_elapsed) {
    display_date_time_ui();
    TickMpd();
  }
  if (tasktimers.min_elapsed) {
    display_power_ui();
  }
  if (tasktimers.display_timer_elapsed) {
    M5.Display.setBrightness(0);
    M5.Display.powerSaveOn();
    WiFi.setSleep(true);
    log_ram();
    if (IDLE_CPU_MHZ != 0) {
      set_cpu_mhz(IDLE_CPU_MHZ);
    }
    return true;
  }
  return false;
}

/// @brief update the timers that say what to do
/// @param sleeping
/// @returns TASK_TIMERS
static TASK_TIMERS UpdateTimers(bool sleeping) {
  static int8_t last_second = 0;
  static int8_t last_minute = 0;
  static int8_t last_day = 0;
  static uint32_t minutes_elapsed = 0;

  TASK_TIMERS tasktimers = {false, false, false, false, false};

  now = M5.Rtc.getDateTime();
  if (now.time.seconds != last_second) {
    tasktimers.sec_elapsed = true;
    last_second = now.time.seconds;
    if (!sleeping) {
      display_timer++;
      if (display_timer >= DISPLAY_TIME_SECS) {
        tasktimers.display_timer_elapsed = true;
        display_timer = 0;
      }
    }
  }
  if (now.time.minutes != last_minute) {
    minutes_elapsed++;
    last_minute = now.time.minutes;
    tasktimers.min_elapsed = true;
    if (minutes_elapsed == 5) {
      minutes_elapsed = 0;
      tasktimers.five_min_elapsed = true;
    }
  }
  if (now.date.date != last_day) {
    tasktimers.need_timesync = true;
    last_day = now.date.date;
  }
  return tasktimers;
}

/// @brief change the CPU clock, log the result
static void set_cpu_mhz(uint32_t mhz) {
  if (mhz == 0 || getCpuFrequencyMhz() == mhz) {
    return;
  }
  bool ok = setCpuFrequencyMhz(mhz);
  Serial.printf("set CPU %" PRIu32 " MHz: %s, now %" PRIu32 " MHz\n", mhz, ok ? "ok" : "FAILED",
                getCpuFrequencyMhz());
}

/// @brief show relevant RAM/PSRAM size
static void log_ram() {
  log_d("Total heap: %d", ESP.getHeapSize());
  log_d("Free heap: %d", ESP.getFreeHeap());
  log_d("Total PSRAM: %d", ESP.getPsramSize());
  log_d("Free PSRAM: %d", ESP.getFreePsram());
}
