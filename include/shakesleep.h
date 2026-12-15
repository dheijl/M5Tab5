// Copyright (c) 2026 @dheijl
// SPDX-License-Identifier: MIT

#pragma once
#include <M5Unified.h>

// Power the Tab5 off; a shake (BMI270 any-motion on INT1) powers it back on.
// INT1 is wired to the same power-on logic as the RX8130 RTC alarm, so this
// is a real power-off and waking is a cold boot, not a resume.
// Optionally also wake at a time of day (RTC alarm, M5.Power.timerSleep).
// Falls back to a plain powerOff() if the IMU can't be armed.
// Only returns if the power could not be cut (e.g. on USB power).
void shakeSleep(const m5::rtc_time_t *wake_at = nullptr);
