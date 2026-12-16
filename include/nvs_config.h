// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

#ifndef __NVS_CONFIG__H__
#define __NVS_CONFIG__H__

#include <Preferences.h>

#include <vector>

typedef struct network_cfg {
    const char* ssid = nullptr;
    const char* psw = nullptr;
    // optional (second line of wifi.txt), nullptr: built-in default
    const char* ntp_server = nullptr;
    const char* tz = nullptr; // POSIX TZ string
} NETWORK_CFG;

typedef struct mpd_player {
    const char* player_name;
    const char* player_hostname;
    const char* player_ip;
    uint16_t player_port;
} MPD_PLAYER;

typedef struct favourite {
    const char* fav_name;
    const char* fav_url;
} FAVOURITE;

// heap allocated entries, they live as long as the program
typedef std::vector<MPD_PLAYER*> PLAYERS;
typedef std::vector<FAVOURITE*> FAVOURITES;

// same limits as the M5Paper (the favourites also have to fit in the 20 KB
// NVS partition)
static const constexpr size_t MAX_PLAYERS = 5;
static const constexpr size_t MAX_FAVS = 50;

typedef struct rtc_day {
    String day;
} RTC_DAY;

static const constexpr char* NVS_WIFI = "wifi";
static const constexpr char* NVS_PLAYER = "player";
static const constexpr char* NVS_CUR_MPD = "cur_mpd";
static const constexpr char* NVS_SNTP = "SNTP_DAY";
static const constexpr char* NVS_FAVS = "favs";

bool read_wifi(NETWORK_CFG& nw_cfg);
bool write_wifi(const NETWORK_CFG& nw_cfg);
// players are stored as keys "0", "1", ...; a single player stored by an
// older version (key "player") is read as a list of one
bool read_players(PLAYERS& players);
bool write_players(const PLAYERS& players);
// index of the active player, 0 if none stored
uint16_t read_player_index();
void write_player_index(uint16_t index);
bool read_favourites(FAVOURITES& favourites);
bool write_favourites(const FAVOURITES& favourites);
bool read_dt(RTC_DAY& dt);
bool write_dt(RTC_DAY& dt);



#endif
