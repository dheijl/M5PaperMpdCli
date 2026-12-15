// Copyright (c) 2023 @dheijl (danny.heijl@telenet.be)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include <M5Unified.h>

#include "config.h"
#include "ui.h"
#include "utils.h"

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

void shutdown_and_wake(bool playing) {
  auto t = M5.Rtc.getTime();
  // sleep until the next minute (playing), the next 10 minutes (daytime) or
  // the next hour (nighttime)
  int sleep_time = 60;
  if (t.hours < 0) {
    // RTC read failed (fields are -1)
  } else if (playing) {
    sleep_time = 60 - t.seconds;
  } else if (t.hours > 7) {
    sleep_time = 600 - ((t.minutes % 10) * 60) - t.seconds;
  } else {
    sleep_time = 3600 - (t.minutes * 60) - t.seconds;
  }
  if (t.hours < 0) {
    ui_hint("RTC error - next update in 1 minute");
  } else {
    int wake = t.hours * 60 + t.minutes + (t.seconds + sleep_time) / 60;
    char buf[48];
    snprintf(buf, sizeof(buf), "Sleeping - next update at %02d:%02d",
             (wake / 60) % 24, wake % 60);
    ui_hint(buf);
  }
  vTaskDelay(250);
  M5.Power.setExtOutput(false);
  // Sets the RTC timer and an ESP32 timer wakeup, puts the display to sleep and
  // releases the power hold pin. On battery that cuts the power until the RTC
  // fires, on USB power it falls through to ESP32 deep sleep with the timer.
  M5.Power.timerSleep(sleep_time);
  // only reached if timerSleep refused to sleep
  esp_deep_sleep((uint64_t)(sleep_time + 1) * 1000000ULL);
}

int bat_percent() {
  const int32_t BAT_LOW = 3300;
  const int32_t BAT_HIGH = 4350;
  int32_t mv = M5.Power.getBatteryVoltage();
  auto clamped = std::min(std::max(mv, BAT_LOW), BAT_HIGH);
  return (clamped - BAT_LOW) * 100 / (BAT_HIGH - BAT_LOW);
}

bool read_sht30(float &temp, float &hum) {
  static constexpr uint8_t SHT30_ADDR = 0x44;
  static constexpr uint32_t I2C_FREQ = 100000;
  static constexpr uint8_t cmd[] = {0x24, 0x00}; // no clock stretching
  if (!M5.In_I2C.start(SHT30_ADDR, false, I2C_FREQ) ||
      !M5.In_I2C.write(cmd, sizeof(cmd)) || !M5.In_I2C.stop()) {
    return false;
  }
  vTaskDelay(pdMS_TO_TICKS(20)); // max. measurement time is 15 ms
  uint8_t data[6];
  if (!M5.In_I2C.start(SHT30_ADDR, true, I2C_FREQ) ||
      !M5.In_I2C.read(data, sizeof(data), true) || !M5.In_I2C.stop()) {
    return false;
  }
  uint16_t raw_t = (data[0] << 8) | data[1];
  uint16_t raw_h = (data[3] << 8) | data[4];
  temp = -45.0f + 175.0f * raw_t / 65535.0f;
  hum = 100.0f * raw_h / 65535.0f;
  return true;
}
