// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#include <Arduino.h>
#include <ESPmDNS.h>
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <WiFi.h>

#include <string.h>

#include "sdcard_fs.h"
#include "utils.h"

#define SD_SPI_CS_PIN 42
#define SD_SPI_SCK_PIN 43
#define SD_SPI_MOSI_PIN 44
#define SD_SPI_MISO_PIN 39

// set when a mount failed: without a card every SD.begin() takes ~0.9 s of
// retries, so don't try again during this boot
static bool sd_absent = false;

static bool sd_mount() {
  if (sd_absent) {
    return false;
  }
  SPI.begin(SD_SPI_SCK_PIN, SD_SPI_MISO_PIN, SD_SPI_MOSI_PIN, SD_SPI_CS_PIN);
  if (!SD.begin(SD_SPI_CS_PIN, SPI, 25000000)) {
    SD.end();
    sd_absent = true;
    return false;
  }
  return true;
}

bool SD_Config::read_wifi(NETWORK_CFG &nw_cfg) {
  bool result = false;
  if (!sd_mount()) {
    return result;
  }
  log_d("SD card present!");
  File wifif = SD.open("/wifi.txt", FILE_READ);
  if (wifif) {
    result = parse_wifi_file(wifif, nw_cfg);
  }
  SD.end();
  return result;
}

bool SD_Config::read_players(PLAYERS &players, const PLAYERS &known) {
  bool result = false;
  if (!sd_mount()) {
    return result;
  }
  log_d("Loading players");
  File plf = SD.open("/players.txt", FILE_READ);
  if (plf) {
    result = parse_players_file(plf, players, known);
  } else {
    log_d("error reading players.txt");
  }
  SD.end();
  return result;
}

bool SD_Config::read_favourites(FAVOURITES &favourites) {
  bool result = false;
  if (!sd_mount()) {
    return result;
  }
  log_d("Loading favourites");
  File favf = SD.open("/favs.txt", FILE_READ);
  if (favf) {
    result = parse_favs_file(favf, favourites);
  } else {
    log_d("error reading favs.txt");
  }
  SD.end();
  return result;
}

bool SD_Config::parse_wifi_file(File wifif, NETWORK_CFG &nw_cfg) {
  bool have_wifi = false;
  log_d("Parsing WiFi ssid/psw");
  String line = wifif.readStringUntil('\n');
  line.trim();
  log_d("%s", line.c_str());
  string wifi = line.c_str();
  if (wifi.length() > 1) {
    vector<string> parts = split(wifi, '|');
    if (parts.size() == 2) {
      nw_cfg.ssid = strdup(parts[0].c_str());
      nw_cfg.psw = strdup(parts[1].c_str());
      have_wifi = true;
    }
  } else {
    have_wifi = false;
  }
  // optional second line (as on the M5Paper): ntp server|POSIX TZ string
  if (have_wifi && wifif.available()) {
    line = wifif.readStringUntil('\n');
    line.trim();
    vector<string> parts = split(line.c_str(), '|');
    if (parts.size() == 2) {
      nw_cfg.ntp_server = strdup(parts[0].c_str());
      nw_cfg.tz = strdup(parts[1].c_str());
      log_d("NTP: %s, TZ: %s", nw_cfg.ntp_server, nw_cfg.tz);
    }
  }
  wifif.close();
  return have_wifi;
}

// Resolve the player host: an IP address is used as is, a .local name is
// looked up with mDNS, any other name with DNS (falling back to mDNS).
static bool resolve_host(const char *hostname, IPAddress &ip) {
  if (ip.fromString(hostname)) {
    return true;
  }
  const IPAddress null_ip((uint32_t)0);
  string name = hostname;
  auto pos = name.find(".local");
  if (pos == std::string::npos) {
    if (WiFi.hostByName(hostname, ip) && ip != null_ip) {
      log_d("DNS %s: %s", hostname, ip.toString().c_str());
      return true;
    }
  }
  // start mDNS once (resolve_host() is called for every player)
  static bool mdns_started = false;
  if (!mdns_started) {
    if (!MDNS.begin("m5tab5")) {
      log_d("MDNS begin failure!");
      return false;
    }
    mdns_started = true;
  }
  ip = null_ip;
  if (pos != std::string::npos) {
    // ESP32 MDNS bug: .local suffix has to be stripped !
    name.erase(pos);
    log_d("MDNS lookup: %s", name.c_str());
    ip = MDNS.queryHost(name.c_str());
  }
  if (ip == null_ip) {
    log_d("MDNS lookup: %s", hostname);
    ip = MDNS.queryHost(hostname);
  }
  log_d("MDNS IP: %s", ip == null_ip ? "not found" : ip.toString().c_str());
  return ip != null_ip;
}

// one player per line: name|host|port
bool SD_Config::parse_players_file(File plf, PLAYERS &players,
                                   const PLAYERS &known) {
  log_d("Parsing players:");
  while (plf.available() && players.size() < MAX_PLAYERS) {
    String line = plf.readStringUntil('\n');
    line.trim();
    log_d("%s", line.c_str());
    vector<string> parts = split(line.c_str(), '|');
    uint16_t port;
    if (parts.size() != 3 || !parse_port(parts[2], port)) {
      continue;
    }
    auto mpd = new MPD_PLAYER();
    mpd->player_name = strdup(parts[0].c_str());
    mpd->player_hostname = strdup(parts[1].c_str());
    mpd->player_port = port;
    IPAddress ip;
    if (resolve_host(mpd->player_hostname, ip)) {
      mpd->player_ip = strdup(ip.toString().c_str());
    } else {
      // keep the address stored earlier for this player, if any; else the
      // host name is looked up again on every connect
      mpd->player_ip = mpd->player_hostname;
      for (auto k : known) {
        if (strcmp(k->player_hostname, mpd->player_hostname) == 0) {
          mpd->player_ip = k->player_ip;
          break;
        }
      }
      log_d("player %s: can't resolve %s, using %s", mpd->player_name,
            mpd->player_hostname, mpd->player_ip);
    }
    log_d("%s %s %s %d", mpd->player_name, mpd->player_hostname,
          mpd->player_ip, mpd->player_port);
    players.push_back(mpd);
  }
  plf.close();
  if (players.empty()) {
    log_d("No players!");
  }
  return !players.empty();
}

// one favourite per line: name|url
bool SD_Config::parse_favs_file(File favf, FAVOURITES &favourites) {
  log_d("Parsing favourites");
  while (favf.available() && favourites.size() < MAX_FAVS) {
    String line = favf.readStringUntil('\n');
    line.trim();
    int sep = line.indexOf('|');
    if (sep > 0 && sep + 1 < (int)line.length()) {
      auto f = new FAVOURITE();
      f->fav_name = strdup(line.substring(0, sep).c_str());
      f->fav_url = strdup(line.substring(sep + 1).c_str());
      favourites.push_back(f);
    }
  }
  favf.close();
  log_d("Loaded %u favourites", (unsigned)favourites.size());
  return !favourites.empty();
}
