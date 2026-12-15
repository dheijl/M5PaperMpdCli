// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#include "wifi_utils.h"
#include "ui.h"

#include <M5Unified.h>
#include <WiFi.h>
#include <WiFiMulti.h>

static bool have_wifi = false;

bool is_wifi_connected() { return have_wifi; }

bool start_wifi() {

  if ((have_wifi) && (WiFi.status() == WL_CONNECTED)) {
    return true;
  }
  int retries = 5;

  while (retries-- > 0 && !have_wifi) {
    // Turn on WiFi
    WiFi.disconnect();
    WiFi.softAPdisconnect(true);
    ui_message("Connecting wifi...");
    WiFi.mode(WIFI_STA);
    auto ap = Config.getNW_CFG();
    WiFi.begin(ap.ssid, ap.psw);
    have_wifi = false;
    long now = millis();
    while ((millis() - now) < 10000) {
      if (WiFi.status() == WL_CONNECTED) {
        have_wifi = true;
        ui_message("Wifi connected");
        return have_wifi;
      }
    }
    stop_wifi();
    vTaskDelay(500);
  }
  ui_message("NO Wifi connection");
  return have_wifi;
}

void stop_wifi(bool wifi_off) {
  WiFi.disconnect(wifi_off);
  ui_message("Wifi disconnected");
  have_wifi = false;
}
