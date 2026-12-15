// Copyright (c) 2025-2026 @dheijl
// SPDX-License-Identifier: MIT

#include <Arduino.h>

#ifndef __POWER__H__
typedef struct {
    bool bat_present;
    int32_t bat_level;
    int32_t bat_current;
    bool ext_power;
    bool charging_enabled;
    bool is_charging;
} BatteryInfo;
#define __POWER__H__

BatteryInfo get_power();

void display_power_ui();

#endif