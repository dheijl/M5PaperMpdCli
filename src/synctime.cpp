// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#include <M5Unified.h>
#include <esp_sntp.h>

#include "config.h"
#include "ui.h"
#include "synctime.h"

bool sync_time() {
  // get network config
  auto cfg = Config.getNW_CFG();
  DPRINT("NTP: " + String(cfg.ntp_server));
  DPRINT("TZ: " + String(cfg.tz));
  // M5.begin() already set the system time from the RTC, so getLocalTime()
  // would return at once with that time instead of waiting for NTP (and
  // writing it back shifted the RTC by the UTC offset on every boot). Wait
  // until SNTP actually synced.
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  // get UTC time from SNTP
  configTime(0, 0, cfg.ntp_server);
  // configure local time
  setenv("TZ", cfg.tz, 1);
  tzset();
  uint32_t start = millis();
  while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
    if (millis() - start > 10000) {
      ui_message("NTP time sync failed");
      return false;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  struct tm timeInfo;
  if (!getLocalTime(&timeInfo)) {
    ui_message("Could not obtain time info");
    return false;
  }
  // the RTC keeps local time
  M5.Rtc.setDateTime(&timeInfo);
  ui_message("RTC time synced with NTP");
  return true;
}
