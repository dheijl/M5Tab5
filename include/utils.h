// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

#ifndef __UTILS__H__
#define __UTILS__H__

#include <cstdint>
#include <string>
#include <vector>

using std::string;
using std::vector;

vector<string> split(const string& s, char delim);
// parse a TCP port number (1 .. 65535); false if s isn't one (std::stoi would
// throw, and an uncaught exception reboots the Tab5)
bool parse_port(const string& s, uint16_t& port);

#endif