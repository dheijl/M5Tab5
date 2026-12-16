// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#include "menu.h"

#include <M5Unified.h>

#include <algorithm>
#include <string>
#include <vector>

#include "ui.h"
#include "wifi_connect.h"

// favourites per page: all rows but the "Back" row
static constexpr int FAVS_PER_PAGE = UI_MENU_ROWS - 1;
// close the menu when nothing happens for this long
static constexpr uint32_t MENU_TIMEOUT_MS = 60 * 1000;
// how long a tapped row stays highlighted before the action starts
static constexpr uint32_t TAP_FEEDBACK_MS = 150;

static int favourite_pages(const FAVOURITES &favs) {
  // main menu: the player, the pages and "Close"
  return std::min<int>((favs.size() + FAVS_PER_PAGE - 1) / FAVS_PER_PAGE,
                       UI_MENU_ROWS - 2);
}

// show a menu page until a row is tapped; returns the row, or -1 on time-out
static int run(const std::string &title, const std::string &page,
               const std::vector<std::string> &items, int marked) {
  const int n = std::min<int>(items.size(), UI_MENU_ROWS);
  display_menu_ui(title, page, items, -1, marked);
  const uint32_t start = millis();
  uint32_t clock_ms = start;
  while (millis() - start < MENU_TIMEOUT_MS) {
    vTaskDelay(pdMS_TO_TICKS(20));
    // keep the clock in the status bar running (without polling the RTC,
    // which shares the I2C bus with the touch controller, every 20 ms)
    if (millis() - clock_ms >= 1000) {
      clock_ms += 1000;
      display_date_time_ui();
    }
    M5.update();
    auto touch = M5.Touch.getDetail();
    if (!touch.wasPressed()) {
      continue;
    }
    const int row = menu_row_at(touch.y, n);
    if (row < 0) {
      continue;
    }
    // highlight the tapped row (it stays highlighted while the action runs)
    display_menu_ui(title, page, items, row, marked);
    vTaskDelay(pdMS_TO_TICKS(TAP_FEEDBACK_MS));
    return row;
  }
  return -1;
}

// what a submenu did
enum class Sub { Done, Back, TimeOut };

// Done: another player was selected
static Sub select_player(const PLAYERS &players, uint16_t &player_index) {
  std::vector<std::string> items;
  const int n = std::min<int>(players.size(), UI_MENU_ROWS - 1);
  for (int i = 0; i < n; i++) {
    items.push_back(players[i]->player_name);
  }
  items.push_back("< Back");
  const int selected = run("Player", "", items, player_index);
  if (selected < 0) {
    return Sub::TimeOut;
  }
  if (selected >= n || selected == player_index) {
    return Sub::Back;
  }
  player_index = (uint16_t)selected;
  write_player_index(player_index);
  return Sub::Done;
}

// Done: a favourite was started
static Sub select_favourite(const FAVOURITES &favs, int page,
                             const MPD_PLAYER &player, MpdState &st) {
  const int from = page * FAVS_PER_PAGE;
  const int to = std::min<int>(from + FAVS_PER_PAGE, favs.size());
  std::vector<std::string> items;
  for (int i = from; i < to; i++) {
    items.push_back(favs[i]->fav_name);
  }
  items.push_back("< Back");
  const std::string page_text = std::to_string(page + 1) + " / " +
                                std::to_string(favourite_pages(favs));
  const int selected = run("Favourites", page_text, items, -1);
  if (selected < 0) {
    return Sub::TimeOut;
  }
  if (selected >= to - from) {
    return Sub::Back;
  }
  if (WiFi.status() != WL_CONNECTED) {
    connect_wifi(); // dropped while the menu was open
  }
  st = mpd_play_favourite(player, *favs[from + selected]);
  return Sub::Done;
}

MenuResult menu_show(const PLAYERS &players, const FAVOURITES &favourites,
                     uint16_t &player_index, MpdState &st) {
  const int npages = favourite_pages(favourites);
  std::vector<std::string> items;
  items.push_back(std::string("Player: ") +
                  players[player_index]->player_name);
  for (int page = 0; page < npages; page++) {
    const int from = page * FAVS_PER_PAGE + 1;
    const int to = std::min<int>(from + FAVS_PER_PAGE - 1, favourites.size());
    items.push_back("Favourites " + std::to_string(from) + " - " +
                    std::to_string(to));
  }
  items.push_back("Close");

  while (true) {
    const int selected = run("Menu", "", items, -1);
    if (selected < 0 || selected == (int)items.size() - 1) {
      return MenuResult::Closed; // time-out or Close
    }
    if (selected == 0) {
      switch (select_player(players, player_index)) {
      case Sub::Done:
        return MenuResult::PlayerChanged;
      case Sub::TimeOut:
        return MenuResult::Closed;
      case Sub::Back:
        break;
      }
    } else {
      switch (select_favourite(favourites, selected - 1,
                               *players[player_index], st)) {
      case Sub::Done:
        return MenuResult::Played;
      case Sub::TimeOut:
        return MenuResult::Closed;
      case Sub::Back:
        break;
      }
    }
    // Back from a submenu: main menu again
  }
}
