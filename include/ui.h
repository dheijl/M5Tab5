#ifndef __UI_H__
#define __UI_H__

#include <Arduino.h>
#include <M5Unified.h>
#include <M5GFX.h>

#include "power.h"
#include "mpdcli.h"
#include "p1dongle.h"

constexpr static uint32_t BG_COLOR = lgfx::color888(0, 51, 102);
constexpr static uint32_t P1_BG_COLOR = lgfx::color888(92, 83, 122);
constexpr static uint32_t CH_BG_COLOR = lgfx::color888(240, 182, 127);
constexpr static uint32_t LX_COLOR = lgfx::color888(201, 112, 38);
constexpr static uint32_t KWH_COLOR = lgfx::color888(95, 88, 199);
constexpr static uint32_t SUN_COLOR = lgfx::color888(138, 222, 173);
constexpr static uint32_t PEAK_COLOR = lgfx::color888(255, 0, 0);
// NOTE: the M5GFX named colors (RED, GREEN, ...) are RGB565 ints; storing them
// in a uint32_t makes LovyanGFX interpret them as RGB888 (RED becomes green)

// screen layout (720 x 1280 portrait)
//   y    0 ..   32: power (left)     | wifi (right)
//   y   32 ..   64: date/time (left) | mpd player (right)
//   y   64 ..  364: mpd now playing
//   y  364 ..  764: P1 dongle text
//   y  764 .. 1164: P1 dongle bar chart
//   y 1164 .. 1280: bar chart labels
constexpr static int32_t UI_FULL_W = 720;
constexpr static int32_t UI_HALF_W = 360;
constexpr static int32_t UI_STATUS_H = 32;
constexpr static int32_t UI_POWER_X = 0;
constexpr static int32_t UI_POWER_Y = 0;
constexpr static int32_t UI_WIFI_X = UI_HALF_W;
constexpr static int32_t UI_WIFI_Y = 0;
constexpr static int32_t UI_DATETIME_X = 0;
constexpr static int32_t UI_DATETIME_Y = UI_STATUS_H;
constexpr static int32_t UI_MPD_PLAYER_X = UI_HALF_W;
constexpr static int32_t UI_MPD_PLAYER_Y = UI_STATUS_H;
constexpr static int32_t UI_MPD_Y = 2 * UI_STATUS_H;
constexpr static int32_t UI_MPD_H = 300;
constexpr static int32_t UI_P1_TEXT_Y = UI_MPD_Y + UI_MPD_H;
constexpr static int32_t UI_P1_TEXT_H = 400;
constexpr static int32_t UI_CHART_Y = UI_P1_TEXT_Y + UI_P1_TEXT_H;
constexpr static int32_t UI_CHART_H = 400;
constexpr static int32_t UI_LABELS_Y = UI_CHART_Y + UI_CHART_H;
constexpr static int32_t UI_LABELS_H = 116;

void display_power_ui();
void display_date_time_ui();
void display_mpd_ui(MPD_Client* mpd_cli);
void display_dongle_ui(const P1_DATA& dongle_data);

#endif