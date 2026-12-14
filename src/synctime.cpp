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
#include "synctime.h"

bool sync_time() {
  // get network config
  auto cfg = Config.getNW_CFG();
  DPRINT("NTP: " + String(cfg.ntp_server));
  DPRINT("TZ: " + String(cfg.tz));
  // get UTC time from SNTP
  configTime(0, 0, cfg.ntp_server);
  // configure local time
  setenv("TZ", cfg.tz, 1);
  tzset();
  struct tm timeInfo;
  if (!getLocalTime(&timeInfo)) {
    epd_print_topline("Could not obtain time info");
    vTaskDelay(2000);
    return false;
  } else {
    // the RTC keeps local time
    M5.Rtc.setDateTime(&timeInfo);
    epd_print_topline("RTC time synced with NTP");
    return true;
  }
}
