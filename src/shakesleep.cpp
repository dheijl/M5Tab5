// Copyright (c) 2026 @dheijl
// SPDX-License-Identifier: MIT

// Shake-to-wake power-off for the M5Tab5.
//
// Based on the factory firmware (github.com/m5stack/M5Tab5-UserDemo,
// hal_imu.cpp sleepAndShakeWakeup): the BMI270 INT1 line is wired to the
// power-on logic, like the RTC alarm. Arm the BMI270 "any-motion" feature on
// INT1 and cut the power: the next shake powers the Tab5 back on (cold boot).
//
// M5Unified uploads the standard BMI270 config file in M5.begin(), which
// contains the any-motion feature, so only a few register writes are needed.
// M5.begin() soft-resets the BMI270 on the next boot, which disarms INT1 again.
// Register layout from Bosch BMI270 Sensor API (bmi270.c / bmi2_defs.h).

#include <M5Unified.h>

#include "shakesleep.h"

static constexpr uint32_t I2C_FREQ = 400000;

// BMI270 registers
static constexpr uint8_t REG_CHIP_ID = 0x00;
static constexpr uint8_t REG_INT_STATUS_0 = 0x1C; // feature IRQ, clear on read
static constexpr uint8_t REG_INT_STATUS_1 = 0x1D; // data IRQ, clear on read
static constexpr uint8_t REG_FEAT_PAGE = 0x2F;
static constexpr uint8_t REG_FEATURES = 0x30; // 16 byte feature page window
static constexpr uint8_t REG_INT1_IO_CTRL = 0x53;
static constexpr uint8_t REG_INT_LATCH = 0x55;
static constexpr uint8_t REG_INT1_MAP_FEAT = 0x56;
static constexpr uint8_t REG_INT_MAP_DATA = 0x58;
static constexpr uint8_t REG_PWR_CONF = 0x7C;
static constexpr uint8_t REG_PWR_CTRL = 0x7D;

static constexpr uint8_t BMI270_CHIP_ID = 0x24;

// any-motion lives in feature page 1, bytes 0x0C..0x0F:
//   word 0: duration[12:0] (1 LSB = 20 ms), x/y/z select bits 13/14/15
//   word 1: threshold[10:0] (1 LSB = 0.48 mg), enable = bit 7 of byte 0x0F
static constexpr uint8_t ANY_MOT_PAGE = 1;
static constexpr uint8_t ANY_MOT_OFS = 0x0C;
static constexpr uint8_t ANY_MOT_INT_MASK = 0x40; // INT1_MAP_FEAT bit

// Factory firmware used 0x32 / 0xFF (1 s above 122 mg): needs a serious shake.
// Bosch defaults are 0x05 / 0xAA (100 ms above 83 mg). In between:
// a light shake or picking it up, but not a single bump on the table.
// Lower either value for more sensitivity, raise it if it wakes by itself.
static constexpr uint16_t ANY_MOT_DURATION = 0x0A; // 10 * 20 ms = 200 ms
static constexpr uint16_t ANY_MOT_THRESHOLD = 0xAA; // 170 * 0.48 mg = 82 mg

static uint8_t find_bmi270() {
  for (uint8_t addr : {0x68, 0x69}) {
    if (M5.In_I2C.readRegister8(addr, REG_CHIP_ID, I2C_FREQ) == BMI270_CHIP_ID) {
      return addr;
    }
  }
  return 0;
}

static bool arm_any_motion(uint8_t addr) {
  auto wr = [addr](uint8_t reg, uint8_t val) {
    return M5.In_I2C.writeRegister8(addr, reg, val, I2C_FREQ);
  };

  // feature config must be written with advanced power save off
  if (!wr(REG_PWR_CONF, 0x00)) {
    return false;
  }
  delay(1);
  // accel only: any-motion doesn't need gyro/aux, saves ~0.6 mA while off
  if (!wr(REG_PWR_CTRL, 0x04)) {
    return false;
  }
  delay(2);

  // read-modify-write feature page 1
  uint8_t page[16];
  if (!wr(REG_FEAT_PAGE, ANY_MOT_PAGE) ||
      !M5.In_I2C.readRegister(addr, REG_FEATURES, page, sizeof(page), I2C_FREQ)) {
    return false;
  }
  uint16_t w0 = (ANY_MOT_DURATION & 0x1FFF) | 0xE000; // x, y and z
  uint16_t w1 = (page[ANY_MOT_OFS + 2] | (page[ANY_MOT_OFS + 3] << 8));
  w1 = (w1 & ~0x07FF) | (ANY_MOT_THRESHOLD & 0x07FF) | 0x8000; // enable
  page[ANY_MOT_OFS + 0] = w0 & 0xFF;
  page[ANY_MOT_OFS + 1] = w0 >> 8;
  page[ANY_MOT_OFS + 2] = w1 & 0xFF;
  page[ANY_MOT_OFS + 3] = w1 >> 8;
  if (!M5.In_I2C.writeRegister(addr, REG_FEATURES, page, sizeof(page), I2C_FREQ)) {
    return false;
  }

  // verify, the feature engine silently ignores writes it doesn't accept
  uint8_t check[16];
  if (!M5.In_I2C.readRegister(addr, REG_FEATURES, check, sizeof(check), I2C_FREQ) ||
      memcmp(page + ANY_MOT_OFS, check + ANY_MOT_OFS, 4) != 0) {
    log_d("shakeSleep: any-motion config readback mismatch");
    return false;
  }

  // route only any-motion to INT1: no data-ready IRQs (M5Unified maps them all)
  // INT1: output enabled, push-pull, active high (bits: out_en 3, od 2, lvl 1)
  // latched, so a short shake keeps the power-on line asserted
  if (!wr(REG_INT_MAP_DATA, 0x00) || !wr(REG_INT1_MAP_FEAT, ANY_MOT_INT_MASK) ||
      !wr(REG_INT_LATCH, 0x01) || !wr(REG_INT1_IO_CTRL, 0x0A)) {
    return false;
  }

  // clear anything already latched, or the line would power us straight back on
  delay(20);
  M5.In_I2C.readRegister8(addr, REG_INT_STATUS_0, I2C_FREQ);
  M5.In_I2C.readRegister8(addr, REG_INT_STATUS_1, I2C_FREQ);
  return true;
}

void shakeSleep(const m5::rtc_time_t *wake_at) {
  // a stale RTC alarm flag would also power the Tab5 back on immediately
  M5.Rtc.disableIRQ();
  M5.Rtc.clearIRQ();

  uint8_t addr = find_bmi270();
  if (addr == 0 || !arm_any_motion(addr)) {
    log_d("shakeSleep: BMI270 not armed, plain power off");
  }

  if (wake_at != nullptr) {
    // timerSleep(time) arms the RTC alarm and cuts the power
    M5.Power.timerSleep(*wake_at);
  } else {
    M5.Power.powerOff();
  }
}
