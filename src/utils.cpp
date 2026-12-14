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
#include "epdfunctions.h"
#include "mpdcli.h"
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

void shutdown_and_wake() {
  auto t = M5.Rtc.getTime();
  // sleep time is adjusted to the next minute or hour
  int sleep_time = 60;
  String sleep_msg = "";
  if (t.hours < 0) {
    // RTC read failed (fields are -1)
    sleep_msg = "RTC error, sleeping for 1 minute";
  } else if (mpd.is_playing()) {
    sleep_msg = "Sleeping for 1 minute";
    sleep_time = 60 - t.seconds;
  } else {
    if (t.hours > 7) {
      // daytime
      sleep_msg = "Sleeping for 10 minutes";
      sleep_time = 600 - ((t.minutes % 10) * 60) - t.seconds;
    } else {
      // nighttime
      sleep_msg = "Sleeping for 1 hour";
      sleep_time = 3600 - (t.minutes * 60) - t.seconds;
    }
  }
  epd_print_bottomline(sleep_msg);
  vTaskDelay(250);
  M5.Power.setExtOutput(false);
  // Sets the RTC timer and an ESP32 timer wakeup, puts the display to sleep and
  // releases the power hold pin. On battery that cuts the power until the RTC
  // fires, on USB power it falls through to ESP32 deep sleep with the timer.
  M5.Power.timerSleep(sleep_time);
  // only reached if timerSleep refused to sleep
  esp_deep_sleep((uint64_t)(sleep_time + 1) * 1000000ULL);
}

// battery percentage, see https://github.com/m5stack/M5EPD/issues/48
static uint bat_percent() {
  const int32_t BAT_LOW = 3300;
  const int32_t BAT_HIGH = 4350;
  int32_t mv = M5.Power.getBatteryVoltage();
  auto clamped = std::min(std::max(mv, BAT_LOW), BAT_HIGH);
  auto perc = (float)(clamped - BAT_LOW) / (float)(BAT_HIGH - BAT_LOW) * 100.0f;
  return (uint)perc;
}

bool on_battery() {
  // compute battery percentage, >= 99% = on usb power, less = on battery
  return bat_percent() >= 99 ? false : true;
}

// SHT30 temperature/humidity sensor on the internal I2C bus.
// M5Unified has no driver for it, so read it directly (single shot, high
// repeatability).
static bool read_sht30(float &temp, float &hum) {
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

String get_status() {
  // heap and psram
  auto heap = ESP.getFreeHeap() / 1024;
  auto psram = ESP.getFreePsram() / (1024 * 1024);
  // temperature and humidity
  float temp = 0.0f;
  float hum = 0.0f;
  read_sht30(temp, hum);
  // format
  char stemp[10];
  char shum[10];
  dtostrf(temp, 2, 1, stemp);
  dtostrf(hum, 2, 1, shum);
  auto bat_perc = bat_percent();
  return String("B" + String(bat_perc) + "%,H" + String(heap) + "K,R" +
                String(psram) + "M," + "T" + stemp + "C,H" + shum + "%");
}

String get_date_time() {
  m5::rtc_datetime_t dt;
  if (!M5.Rtc.getDateTime(&dt)) {
    return String("RTC read error");
  }
  char buf[64];
  snprintf(buf, sizeof(buf), "%04d:%02d:%02d - %02d:%02d:%02d", dt.date.year,
           dt.date.month, dt.date.date, dt.time.hours, dt.time.minutes,
           dt.time.seconds);
  return String(buf);
}
