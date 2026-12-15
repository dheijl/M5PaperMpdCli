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
#include <esp_sleep.h>
#include <esp_task_wdt.h>

#include <time.h>

#include "config.h"
#include "epdfunctions.h"
#include "menu.h"
#include "mpdcli.h"
#include "synctime.h"
#include "utils.h"
#include "wifi_utils.h"

static Menu menu;

// 60 seconds WDT
#define WDT_TIMEOUT 60

static bool restartByRTC = false;
static bool is_playing = false;
static int time_out = 0;

void setup() {
  auto cfg = M5.config();
  // M5Unified only calls Serial.begin() when a baud rate is set
  cfg.serial_baudrate = 115200;
  // keep the RTC timer flag so we can tell an RTC wake-up from a button/USB
  // power-on
  cfg.disable_rtc_irq = false;
  M5.begin(cfg);
  // PCF8563 Control_status_2 (0x01): bit0 TIE, bit1 AIE, bit2 TF, bit3 AF.
  // Like M5EPD did: an RTC wake-up needs the timer flag AND its interrupt
  // enable. Don't use M5.Rtc.getIRQstatus(): it also counts the alarm flag,
  // which is often left set, and then every boot looks like an RTC wake-up.
  uint8_t rtc_ctrl2 = M5.In_I2C.readRegister8(0x51, 0x01, 100000);
  bool rtc_irq = (rtc_ctrl2 & 0x05) == 0x05;
  M5.Rtc.disableIRQ();
  M5.Rtc.clearIRQ();
  // On USB power the ESP32 stays powered while sleeping, so the RTC timer
  // can only wake it from deep sleep (reset reason DEEPSLEEP). On battery the
  // power is cut, so an RTC wake-up is a power-on reset with the RTC flag set.
  // Note: a reset/upload on USB after the still-armed RTC timer expired also
  // looks like an RTC power-on; that cannot be told apart.
  auto reset_reason = esp_reset_reason();
  bool deep_sleep_timer = reset_reason == ESP_RST_DEEPSLEEP &&
                          esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
  bool rtc_power_on = reset_reason != ESP_RST_DEEPSLEEP && rtc_irq;
  DPRINT("reset reason " + String((int)reset_reason) + ", RTC ctrl2 0x" +
         String(rtc_ctrl2, HEX));
  if (deep_sleep_timer || rtc_power_on) {
    restartByRTC = true;
    DPRINT("Reboot by RTC");
  } else {
    restartByRTC = false;
    DPRINT("Reboot by power button / USB");
  }
  // start watchdog timer in case somethings hangs
  esp_task_wdt_config_t wdt_cfg = {
      .timeout_ms = WDT_TIMEOUT * 1000,
      .idle_core_mask = 0,
      .trigger_panic = true, // enable panic so ESP32 restarts
  };
  // the Arduino core already started the task WDT
  if (esp_task_wdt_reconfigure(&wdt_cfg) != ESP_OK) {
    esp_task_wdt_init(&wdt_cfg);
  }
  esp_task_wdt_add(NULL); // add current thread to WDT watch
  // setup EPD canvases
  epd_init();
  // try to load configuration from flash or SD
  while (!Config.load_config()) {
    epd_print_topline("No NVS-Config or SD-CONFIG");
    vTaskDelay(200);
    M5.Power.powerOff();
  }
  epd_print_topline("Config loaded");

  if (!start_wifi()) {
    vTaskDelay(500);
    shutdown_and_wake();
  }
  // sync time with NTP if not RTC wake-up
  if (!restartByRTC) {
    sync_time();
  }

  auto res = mpd.show_mpd_status();
  epd_print_canvas(res);
  if (restartByRTC) {
    stop_wifi(true);
    vTaskDelay(200);
    epd_print_topline("Power on by RTC timer");
    vTaskDelay(200);
    shutdown_and_wake();
  } else {
    epd_print_topline("Power on by PWR Btn/USB");
    epd_print_bottomline("Press any button for Menu");
    stop_wifi(false);
    menu.CreateMenus();
  }
}

void loop() {
  if (time_out > 60) {
    esp_task_wdt_reset();
    stop_wifi(true);
    shutdown_and_wake();
  }
  M5.update();
  if (M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.BtnC.wasPressed()) {
    esp_task_wdt_reset();
    epd_print_bottomline("menu activated");
    menu.Show();
    start_wifi();
    vTaskDelay(500);
    auto res = mpd.show_mpd_status();
    epd_print_canvas(res);
    epd_print_bottomline("Press any button for Menu");
    stop_wifi(false);
    time_out = 0;
  }
  vTaskDelay(100);
  time_out++;
}
