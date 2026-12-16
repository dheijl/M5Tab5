// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

#include <Arduino.h>

#include "nvs_config.h"
#include "utils.h"

bool read_wifi(NETWORK_CFG &nw_cfg) {
  Preferences prefs;
  if (!prefs.begin(NVS_WIFI, true)) {
    log_d("wifi prefs begin error");
    prefs.end();
    return false;
  }
  String ssid = prefs.getString("ssid");
  String psw = prefs.getString("psw");
  // optional, not stored when wifi.txt has no NTP line
  String ntp_server, tz;
  if (prefs.isKey("ntp_server") && prefs.isKey("tz")) {
    ntp_server = prefs.getString("ntp_server");
    tz = prefs.getString("tz");
  }
  prefs.end();
  log_d("%s %s", ssid.c_str(), psw.c_str());
  if (ssid.isEmpty() || psw.isEmpty()) {
    log_d("empty wifi prefs!");
    return false;
  }
  nw_cfg.ssid = strdup(ssid.c_str());
  nw_cfg.psw = strdup(psw.c_str());
  log_d("Wifi config: %s - %s", nw_cfg.ssid, nw_cfg.psw);
  if (!ntp_server.isEmpty() && !tz.isEmpty()) {
    nw_cfg.ntp_server = strdup(ntp_server.c_str());
    nw_cfg.tz = strdup(tz.c_str());
    log_d("NTP config: %s - %s", nw_cfg.ntp_server, nw_cfg.tz);
  }
  return true;
}

bool write_wifi(const NETWORK_CFG &nw_cfg) {
  Preferences prefs;
  bool result = false;
  if (!prefs.begin(NVS_WIFI, false)) {
    log_d("wifi prefs begin error");
    prefs.end();
    return result;
  }
  prefs.clear();
  log_d("wprefs: %s %s", nw_cfg.ssid, nw_cfg.psw);
  result = prefs.putString("ssid", nw_cfg.ssid) > 0;
  result = prefs.putString("psw", nw_cfg.psw) > 0 && result;
  if (nw_cfg.ntp_server != nullptr && nw_cfg.tz != nullptr) {
    log_d("wprefs: %s %s", nw_cfg.ntp_server, nw_cfg.tz);
    result = prefs.putString("ntp_server", nw_cfg.ntp_server) > 0 && result;
    result = prefs.putString("tz", nw_cfg.tz) > 0 && result;
  }
  if (!result) {
    log_d("wifi prefs put error");
  }
  prefs.end();
  return result;
}

// "name|host|ip|port"
static MPD_PLAYER *parse_nvs_player(const String &pl) {
  vector<string> parts = split(string(pl.c_str()), '|');
  uint16_t port;
  if (parts.size() != 4 || !parse_port(parts[3], port)) {
    log_d("invalid NVS player format: %s", pl.c_str());
    return nullptr;
  }
  auto mpd = new MPD_PLAYER();
  mpd->player_name = strdup(parts[0].c_str());
  mpd->player_hostname = strdup(parts[1].c_str());
  mpd->player_ip = strdup(parts[2].c_str());
  mpd->player_port = port;
  return mpd;
}

bool write_players(const PLAYERS &players) {
  Preferences prefs;
  if (!prefs.begin(NVS_PLAYER, false)) {
    log_d("players prefs begin error");
    prefs.end();
    return false;
  }
  prefs.clear();
  bool result = true;
  for (size_t i = 0; i < players.size(); i++) {
    const MPD_PLAYER &pl = *players[i];
    String data = String(pl.player_name) + "|" + String(pl.player_hostname) +
                  "|" + String(pl.player_ip) + "|" + String(pl.player_port);
    if (prefs.putString(std::to_string(i).c_str(), data) == 0) {
      log_d("players prefs put error");
      result = false;
      break;
    }
    log_d("NVS write player %u: %s", (unsigned)i, data.c_str());
  }
  prefs.end();
  return result;
}

bool read_players(PLAYERS &players) {
  Preferences prefs;
  if (!prefs.begin(NVS_PLAYER, true)) {
    log_d("players prefs begin error");
    prefs.end();
    return false;
  }
  for (size_t i = 0; i < MAX_PLAYERS; i++) {
    const std::string key = std::to_string(i);
    if (!prefs.isKey(key.c_str())) {
      break;
    }
    String pl = prefs.getString(key.c_str());
    log_d("NVS read player %u: %s", (unsigned)i, pl.c_str());
    if (auto mpd = parse_nvs_player(pl)) {
      players.push_back(mpd);
    }
  }
  if (players.empty()) {
    // stored by an older version: a single player
    String pl = prefs.isKey("player") ? prefs.getString("player") : String();
    if (!pl.isEmpty()) {
      log_d("NVS read (old) player: %s", pl.c_str());
      if (auto mpd = parse_nvs_player(pl)) {
        players.push_back(mpd);
      }
    }
  }
  prefs.end();
  return !players.empty();
}

uint16_t read_player_index() {
  Preferences prefs;
  if (!prefs.begin(NVS_CUR_MPD, true)) {
    // namespace doesn't exist yet
    prefs.end();
    return 0;
  }
  uint16_t index = prefs.getUShort("cur_mpd", 0);
  prefs.end();
  return index;
}

void write_player_index(uint16_t index) {
  Preferences prefs;
  if (!prefs.begin(NVS_CUR_MPD, false)) {
    log_d("cur_mpd prefs begin error");
    prefs.end();
    return;
  }
  if (prefs.putUShort("cur_mpd", index) == 0) {
    log_d("cur_mpd prefs put error");
  }
  prefs.end();
}

bool write_favourites(const FAVOURITES &favourites) {
  Preferences prefs;
  if (!prefs.begin(NVS_FAVS, false)) {
    log_d("favs prefs begin error");
    prefs.end();
    return false;
  }
  prefs.clear();
  bool result = true;
  for (size_t i = 0; i < favourites.size(); i++) {
    String data =
        String(favourites[i]->fav_name) + "|" + String(favourites[i]->fav_url);
    if (prefs.putString(std::to_string(i).c_str(), data) == 0) {
      log_d("favs prefs put error");
      result = false;
      break;
    }
  }
  prefs.end();
  log_d("NVS wrote %u favourites", (unsigned)favourites.size());
  return result;
}

bool read_favourites(FAVOURITES &favourites) {
  Preferences prefs;
  if (!prefs.begin(NVS_FAVS, true)) {
    // namespace doesn't exist yet
    prefs.end();
    return false;
  }
  for (size_t i = 0; i < MAX_FAVS; i++) {
    const std::string key = std::to_string(i);
    if (!prefs.isKey(key.c_str())) {
      break;
    }
    String fav = prefs.getString(key.c_str());
    // the URL may contain '|' (split() would drop empty parts anyway)
    int sep = fav.indexOf('|');
    if (sep > 0) {
      auto f = new FAVOURITE();
      f->fav_name = strdup(fav.substring(0, sep).c_str());
      f->fav_url = strdup(fav.substring(sep + 1).c_str());
      favourites.push_back(f);
    }
  }
  prefs.end();
  log_d("NVS read %u favourites", (unsigned)favourites.size());
  return !favourites.empty();
}

bool read_dt(RTC_DAY &day) {
  Preferences prefs;
  if (!prefs.begin(NVS_SNTP, true)) {
    log_d("SNTP prefs begin error");
    prefs.end();
    day.day = "0000-00-00";
    return false;
  }
  String sntp_day = prefs.getString("sntp_day");
  prefs.end();
  if (sntp_day.isEmpty()) {
    log_d("empty SNTP prefs!");
    return false;
  }
  log_d("NVS read SNTP day: %s", sntp_day.c_str());
  day.day = sntp_day;
  return true;
}

bool write_dt(RTC_DAY &day) {
  Preferences prefs;
  if (!prefs.begin(NVS_SNTP, false)) {
    log_d("SNTP prefs begin error");
    prefs.end();
    return false;
  }
  prefs.clear();
  string key = "sntp_day";
  String data = day.day;
  if (prefs.putString(key.c_str(), data) == 0) {
    log_d("SNTP prefs put error");
    return false;
  }
  log_d("NVS write SNTP day: %s", data.c_str());
  prefs.end();
  return true;
}
