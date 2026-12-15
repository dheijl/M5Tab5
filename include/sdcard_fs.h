// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#ifndef __SDCARD__FS__H_
#define __SDCARD__FS__H_

#include <SD.h>
#include "nvs_config.h"

class SD_Config {
private:
    static bool parse_wifi_file(File wifif, NETWORK_CFG& ap);
    static bool parse_player_file(File plf, MPD_PLAYER& players);
    //static bool parse_favs_file(File favf, FAVOURITES& favourites);

public:
    static bool read_wifi(NETWORK_CFG& ap);
    static bool read_player(MPD_PLAYER& player);
    //static bool read_favourites(FAVOURITES& favourites);
};

#endif
