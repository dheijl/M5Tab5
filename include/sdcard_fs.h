// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#ifndef __SDCARD__FS__H_
#define __SDCARD__FS__H_

#include <SD.h>
#include "nvs_config.h"

class SD_Config {
private:
    static bool parse_wifi_file(File wifif, NETWORK_CFG& ap);
    static bool parse_players_file(File plf, PLAYERS& players,
                                   const PLAYERS& known);
    static bool parse_favs_file(File favf, FAVOURITES& favourites);

public:
    static bool read_wifi(NETWORK_CFG& ap);
    // players.txt: the host names are resolved now (needs WiFi); a host that
    // can't be resolved keeps the address of the same host in known (the
    // players stored in NVS)
    static bool read_players(PLAYERS& players, const PLAYERS& known);
    // favs.txt
    static bool read_favourites(FAVOURITES& favourites);
};

#endif
