#include "ui.h"

#include <algorithm>

// common text line spacing for the Font4 x 1.2 areas
static constexpr int32_t LINE_H = 34;

// prepare a canvas for drawing: the PSRAM sprite is allocated on first use and
// kept (the canvases are function-local statics) to avoid allocating and
// freeing ~1.7 MB of PSRAM on every refresh. Text settings and background are
// reset on every call.
static void init_canvas(M5Canvas &canvas, int32_t w, int32_t h,
                        const lgfx::IFont *font, float text_size,
                        uint32_t bg_color) {
  if (canvas.getBuffer() == nullptr) {
    canvas.setPsram(true);
    if (canvas.createSprite(w, h) == nullptr) {
      log_e("sprite allocation failed (%ld x %ld)", (long)w, (long)h);
    }
  }
  canvas.setFont(font);
  canvas.setTextSize(text_size);
  canvas.setTextDatum(top_left);
  canvas.setTextWrap(false, false);
  canvas.setBaseColor(bg_color);
  canvas.fillScreen(bg_color);
}

// status bar (power, wifi, date/time, mpd player) canvases
static void init_status_canvas(M5Canvas &canvas) {
  init_canvas(canvas, UI_HALF_W, UI_STATUS_H, &fonts::FreeMonoBold12pt7b, 1.0,
              BLACK);
}

// big text / chart canvases
static void init_area_canvas(M5Canvas &canvas, int32_t h, uint32_t bg_color) {
  init_canvas(canvas, UI_FULL_W, h, &fonts::Font4, 1.2, bg_color);
}

// bar height in pixels for value on a 0..max_value scale, clamped to the chart
static int32_t bar_height(float value, float max_value) {
  int32_t h = (int32_t)roundf(value * UI_CHART_H / max_value);
  return std::clamp<int32_t>(h, 0, UI_CHART_H);
}

// power/charging display (wifi ui is to the right of it)
void display_power_ui() {
  auto bat_info = get_power();
  static M5Canvas pwr_canvas(&M5.Display);
  init_status_canvas(pwr_canvas);
  pwr_canvas.setTextColor(WHITE);
  // battery icon
  if (bat_info.bat_present) {
    int32_t level = std::clamp<int32_t>(bat_info.bat_level, 0, 100);
    int32_t wf = (60 * level) / 100;
    int bat_color = level >= 40 ? GREEN : RED;
    // white "empty" body first, then the charge level on top (square right
    // edge so there is no notch where fill and body meet)
    pwr_canvas.fillRoundRect(2, 2, 60, 26, 4, WHITE);
    if (wf > 0) {
      pwr_canvas.fillRoundRect(2, 2, wf, 26, 4, bat_color);
      if (wf > 4 && wf < 60) {
        pwr_canvas.fillRect(2 + wf - 4, 2, 4, 26, bat_color);
      }
    }
  } else {
    pwr_canvas.fillRoundRect(2, 2, 60, 26, 4, BLUE);
  }
  // battery level
  // right-aligned so "100%" (4 x 14px mono chars) fits between the icon and the
  // current
  pwr_canvas.setTextDatum(top_right);
  pwr_canvas.drawString((std::to_string(bat_info.bat_level) + "%").c_str(), 134,
                        4);
  pwr_canvas.setTextDatum(top_left);
  // battery current (+ = charge / - = discharge)
  pwr_canvas.setTextColor(bat_info.bat_current > 0 ? GREEN : WHITE);
  pwr_canvas.drawString((std::to_string(bat_info.bat_current) + " mA").c_str(),
                        140, 4);
  // external power
  if (bat_info.ext_power) {
    pwr_canvas.setTextColor(bat_info.is_charging ? GREEN : WHITE);
    pwr_canvas.drawString("EXTPWR", 260, 4);
  }
  pwr_canvas.pushSprite(UI_POWER_X, UI_POWER_Y);
}

// date-time display
void display_date_time_ui() {
  static M5Canvas dt_canvas(&M5.Display);
  init_status_canvas(dt_canvas);
  dt_canvas.setTextColor(WHITE);
  dt_canvas.setCursor(0, 4);
  // read date and time in a single RTC transaction so they can't straddle a
  // midnight rollover. No SNTP sync here: this runs every second and
  // check_time() takes care of syncing.
  m5::rtc_datetime_t dt;
  if (M5.Rtc.getDateTime(&dt)) {
    dt_canvas.printf("%04d/%02d/%02d - %02d:%02d:%02d", dt.date.year,
                     dt.date.month, dt.date.date, dt.time.hours,
                     dt.time.minutes, dt.time.seconds);
  } else {
    dt_canvas.setTextColor(RED);
    dt_canvas.print("RTC read error");
  }
  dt_canvas.pushSprite(UI_DATETIME_X, UI_DATETIME_Y);
}

// mpd player (status bar) and now playing info
void display_mpd_ui(MPD_Client *mpd_cli) {
  // mpd player
  static M5Canvas mpd_canvas(&M5.Display);
  init_status_canvas(mpd_canvas);
  mpd_canvas.setCursor(0, 4);
  const auto &player = mpd_cli->get_player();
  bool playing = mpd_cli->is_playing();
  mpd_canvas.setTextColor(playing ? GREEN : LIGHTGREY);
  mpd_canvas.printf("%s@%s", player.player_name, player.player_ip);
  mpd_canvas.pushSprite(UI_MPD_PLAYER_X, UI_MPD_PLAYER_Y);
  // now playing info
  static M5Canvas pl_canvas(&M5.Display);
  init_area_canvas(pl_canvas, UI_MPD_H, BG_COLOR);
  pl_canvas.setTextColor(playing ? ORANGE : DARKGREY);
  int32_t y = 4;
  for (const auto &l : mpd_cli->show_mpd_status()) {
    if (y + LINE_H > UI_MPD_H) {
      break; // no room for more lines
    }
    pl_canvas.setCursor(0, y);
    pl_canvas.print(l);
    y += LINE_H;
  }
  pl_canvas.pushSprite(0, UI_MPD_Y);
}

// P1 dongle: text, bar chart and chart labels
void display_dongle_ui(const P1_DATA &dongle_data) {
  // text
  static M5Canvas p1_canvas(&M5.Display);
  init_area_canvas(p1_canvas, UI_P1_TEXT_H, P1_BG_COLOR);
  int32_t y = 10;
  p1_canvas.setCursor(0, y);
  p1_canvas.setTextColor(GREEN);
  p1_canvas.print("Smart Meter data:");
  p1_canvas.setTextColor(ORANGE);
  const struct {
    const char *label;
    float value;
  } lines[] = {
      {"kW peak", dongle_data.highest_peak_pwr},
      {"kW <-", dongle_data.power_delivered},
      {"kW ->", dongle_data.power_returned},
      {"A l1", dongle_data.current_l1},
      {"A l3", dongle_data.current_l3},
      {"kWh used T1", dongle_data.energy_delivered_tariff1},
      {"kWh used T2", dongle_data.energy_delivered_tariff2},
      {"kWh returned T1", dongle_data.energy_returned_tariff1},
      {"kWh returned T2", dongle_data.energy_returned_tariff2},
      {"m3 gas used", dongle_data.gas_delivered},
  };
  for (const auto &line : lines) {
    y += LINE_H;
    p1_canvas.setCursor(0, y);
    p1_canvas.printf("%s: %.3f", line.label, line.value);
  }
  p1_canvas.pushSprite(0, UI_P1_TEXT_Y);

  // bar chart: x position, colour, value and full scale of each bar
  static constexpr float MAX_AMP = 30.0;
  static constexpr float MAX_KW = 15.0;
  static constexpr int32_t BAR_W = 55;
  const struct {
    int32_t x;
    uint32_t color;
    float value;
    float max_value;
    const char *label;
  } bars[] = {
      {5, LX_COLOR, dongle_data.current_l1, MAX_AMP, "L1"},
      {75, LX_COLOR, dongle_data.current_l3, MAX_AMP, "L3"},
      {155, KWH_COLOR, dongle_data.power_delivered, MAX_KW, "In"},
      {225, SUN_COLOR, dongle_data.power_returned, MAX_KW, "Out"},
      {305, PEAK_COLOR, dongle_data.highest_peak_pwr, MAX_KW, "Peak"},
  };
  static M5Canvas ch_canvas(&M5.Display);
  init_area_canvas(ch_canvas, UI_CHART_H, CH_BG_COLOR);
  // values above the bars: unscaled Font4 so e.g. "12.3" fits the 70 px bar
  // pitch; clamped so a full-height bar still shows its value (over the bar)
  ch_canvas.setTextSize(1.0);
  ch_canvas.setTextDatum(bottom_center);
  ch_canvas.setTextColor(BLACK);
  const int32_t value_min_y = ch_canvas.fontHeight() + 2;
  for (const auto &bar : bars) {
    int32_t h = bar_height(bar.value, bar.max_value);
    int32_t top = UI_CHART_H - h;
    ch_canvas.fillRect(bar.x, top, BAR_W, h, bar.color);
    char value[16];
    snprintf(value, sizeof(value), "%.1f", bar.value);
    ch_canvas.drawString(value, bar.x + BAR_W / 2,
                         std::max(top - 4, value_min_y));
  }
  ch_canvas.pushSprite(0, UI_CHART_Y);

  // chart labels
  static M5Canvas lbl_canvas(&M5.Display);
  init_area_canvas(lbl_canvas, UI_LABELS_H, BLACK);
  lbl_canvas.setTextColor(WHITE);
  for (const auto &bar : bars) {
    lbl_canvas.drawString(bar.label, bar.x, 5);
  }
  lbl_canvas.pushSprite(0, UI_LABELS_Y);
}
