// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

#include "utils.h"

#include <cstdlib>

vector<string> split(const string &s, char delim) {
  vector<string> result;
  size_t start;
  size_t end = 0;

  while ((start = s.find_first_not_of(delim, end)) != std::string::npos) {
    end = s.find(delim, start);
    result.push_back(s.substr(start, end - start));
  }
  return result;
}

bool parse_port(const string &s, uint16_t &port) {
  char *end = nullptr;
  long v = strtol(s.c_str(), &end, 10);
  if (s.empty() || *end != '\0' || v < 1 || v > 65535) {
    return false;
  }
  port = (uint16_t)v;
  return true;
}
