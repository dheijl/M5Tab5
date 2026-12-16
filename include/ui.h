// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

#ifndef __UI_H__
#define __UI_H__

#include <Arduino.h>
#include <M5Unified.h>
#include <M5GFX.h>

#include <string>
#include <vector>

#include "power.h"
#include "mpdcli.h"
#include "p1dongle.h"

constexpr static uint32_t BG_COLOR = lgfx::color888(0, 51, 102);
constexpr static uint32_t P1_BG_COLOR = lgfx::color888(92, 83, 122);
constexpr static uint32_t CH_BG_COLOR = lgfx::color888(48, 43, 66);
constexpr static uint32_t LX_COLOR = lgfx::color888(201, 112, 38);
constexpr static uint32_t KWH_COLOR = lgfx::color888(95, 88, 199);
constexpr static uint32_t SUN_COLOR = lgfx::color888(138, 222, 173);
constexpr static uint32_t PEAK_COLOR = lgfx::color888(255, 0, 0);
// NOTE: the M5GFX named colors (RED, GREEN, ...) are RGB565 ints; storing them
// in a uint32_t makes LovyanGFX interpret them as RGB888 (RED becomes green)

// screen layout (720 x 1280 portrait)
//   y    0 ..   32: power (left)     | wifi (right)
//   y   32 ..   64: date/time (left) | mpd player (right)
//   y   64 ..  284: mpd now playing: state, play/pause button, song, format
//   y  284 ..  364: mpd progress and error
//   y  364 ..  764: P1 dongle text
//   y  764 .. 1280: P1 dongle bar chart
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
constexpr static int32_t UI_MPD_INFO_H = 220;
constexpr static int32_t UI_MPD_PROG_Y = UI_MPD_Y + UI_MPD_INFO_H;
constexpr static int32_t UI_MPD_PROG_H = UI_MPD_H - UI_MPD_INFO_H;
// play/pause button, top right of the mpd info area (screen coordinates)
constexpr static int32_t UI_MPD_BTN_W = 144;
constexpr static int32_t UI_MPD_BTN_H = 80;
constexpr static int32_t UI_MPD_BTN_X = UI_FULL_W - UI_MPD_BTN_W - 8;
constexpr static int32_t UI_MPD_BTN_Y = UI_MPD_Y + 8;
// menu button (always shown), left of the play/pause button
constexpr static int32_t UI_MENU_BTN_W = UI_MPD_BTN_H;
constexpr static int32_t UI_MENU_BTN_X = UI_MPD_BTN_X - 32 - UI_MENU_BTN_W;
constexpr static int32_t UI_MENU_BTN_Y = UI_MPD_BTN_Y;
// the menu covers everything below the status bars
constexpr static int32_t UI_MENU_Y = UI_MPD_Y;
constexpr static int32_t UI_MENU_H = 1280 - UI_MENU_Y;
constexpr static int32_t UI_MENU_TITLE_H = 96;
constexpr static int32_t UI_MENU_ROW_H = 88;
constexpr static int32_t UI_MENU_ROWS = 12;
constexpr static int32_t UI_P1_TEXT_Y = UI_MPD_Y + UI_MPD_H;
constexpr static int32_t UI_P1_TEXT_H = 400;
constexpr static int32_t UI_CHART_Y = UI_P1_TEXT_Y + UI_P1_TEXT_H;
constexpr static int32_t UI_CHART_H = 516;

void display_power_ui();
void display_date_time_ui();
// full mpd display: status bar entry, now playing info and progress
void display_mpd_ui(const MPD_PLAYER &player, const MpdState &st,
                    float elapsed);
// progress row only (elapsed time ticking between MPD queries)
void display_mpd_progress_ui(const MpdState &st, float elapsed);
// true if screen point (x, y) is on the play/pause button (only shown when
// the player is reachable)
bool mpd_button_hit(const MpdState &st, int32_t x, int32_t y);
// true if screen point (x, y) is on the menu button
bool menu_button_hit(int32_t x, int32_t y);
// the menu: title, page text (top right, may be empty), at most
// UI_MENU_ROWS items; selected: highlighted row (-1: none), marked: row with
// a dot (the active player, -1: none)
void display_menu_ui(const std::string &title, const std::string &page,
                     const std::vector<std::string> &items, int selected,
                     int marked);
// the menu row at screen y, -1 if none
int menu_row_at(int32_t y, size_t n_items);
void display_dongle_ui(const P1_DATA& dongle_data);

#endif