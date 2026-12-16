// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#ifndef __MENU_H__
#define __MENU_H__

#include "mpdcli.h"
#include "nvs_config.h"

// what the menu did
enum class MenuResult : uint8_t {
  Closed,        // Close, or nothing happened for a minute
  PlayerChanged, // another player was selected (and stored in NVS)
  Played,        // a favourite was started on the active player
};

// The menu, covering everything below the status bars: select the active
// player or play a favourite. Tap a row to select it. Returns when an action
// was done, Close was tapped, or nothing happened for a minute.
// player_index: the active player, updated when another one is selected
// st: set to the player state after playing a favourite
MenuResult menu_show(const PLAYERS &players, const FAVOURITES &favourites,
                     uint16_t &player_index, MpdState &st);

#endif
