// Copyright (c) 2023 @dheijl (danny.heijl@telenet.be)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of
// this software and associated documentation files (the "Software"), to deal in
// the Software without restriction, including without limitation the rights to
// use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
// the Software, and to permit persons to whom the Software is furnished to do so,
// subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
// FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
// IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
// CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

#pragma once

#include <Arduino.h>
#include <WiFiClient.h>

#include <map>
#include <string>

#include "nvs_config.h"

// everything the UI needs to know about the player, in typed form
struct MpdState {
  enum class Conn : uint8_t {
    Unreachable, // TCP connect failed
    NoResponse,  // connected, but no (complete) MPD response
    Ok,
  };
  enum class Play : uint8_t { Stop, Pause, Play };

  Conn conn = Conn::Unreachable;
  Play play = Play::Stop;

  // current song
  std::string file;   // path or stream URL
  std::string name;   // stream/station name
  std::string title;  // for streams: "Artist - Title" is split into both
  std::string artist;
  std::string album;

  // status
  std::string audio;  // raw MPD audio format, e.g. "44100:24:2" or "dsd64:2"
  std::string error;  // MPD "error:" field
  int bitrate_kbps = 0;
  int volume = -1;    // -1: no mixer
  int queue_length = 0;
  float elapsed = 0;  // seconds
  float duration = 0; // seconds, 0 = unknown (streams)

  bool ok() const { return conn == Conn::Ok; }
  bool is_playing() const { return ok() && play == Play::Play; }
  bool has_song() const { return !file.empty(); }
  bool is_stream() const { return file.find("://") != std::string::npos; }
  // "44.1 kHz | 24 bit | stereo | 320 kbps | vol 80%", empty if nothing known
  std::string format_description() const;
};

// a single MPD protocol connection: commands and complete-response reading
class MpdConnection {
public:
  enum class Result : uint8_t { Ok, Ack, Timeout };
  using KeyValues = std::map<std::string, std::string>;

  ~MpdConnection() { disconnect(); }
  // connect and read the "OK MPD x.y.z" banner
  MpdState::Conn connect(const char *host, uint16_t port);
  void disconnect() { client.stop(); }
  // send a command and read the complete response; key/value pairs (keys
  // lowercased, first occurrence wins) are stored in kv if given
  Result command(const char *cmd, KeyValues *kv = nullptr);
  const std::string &last_ack() const { return ack; }

private:
  Result read_response(std::string &response);
  WiFiClient client;
  std::string ack;
};

// connect, query status and current song, disconnect
MpdState mpd_fetch_state(const MPD_PLAYER &player);

// play/pause/stop depending on the player's actual state, then return the new
// state (all on one connection):
//   playing file   -> pause
//   playing stream -> stop (resuming a paused stream plays stale audio)
//   paused         -> resume
//   stopped        -> play
MpdState mpd_toggle_play(const MPD_PLAYER &player);
