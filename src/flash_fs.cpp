// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#include <M5Unified.h>
#include <Preferences.h>

#include "flash_fs.h"

#include "ui.h"
#include "utils.h"

#include <string.h>
#include <string>

static const constexpr char *NVS_WIFI = "wifi";
static const constexpr char *NVS_PLAYERS = "players";
static const constexpr char *NVS_FAVS = "favs";
static const constexpr char *NVS_CUR_MPD = "curmpd";

bool NVS_Config::write_wifi(const NETWORK_CFG &nw_cfg) {
  Preferences prefs;
  bool result = false;
  if (!prefs.begin(NVS_WIFI, false)) {
    ui_message("wifi prefs begin error");
    prefs.end();
    vTaskDelay(2000);
    return result;
  }
  prefs.clear();
  DPRINT("wprefs: " + String(nw_cfg.ssid) + "|" + String(nw_cfg.psw));
  // report a failure of any of them, not just of the last one
  result = prefs.putString("ssid", nw_cfg.ssid) > 0;
  result = prefs.putString("psw", nw_cfg.psw) > 0 && result;
  result = prefs.putString("ntp_server", nw_cfg.ntp_server) > 0 && result;
  result = prefs.putString("tz", nw_cfg.tz) > 0 && result;
  if (!result) {
    ui_message("wifi prefs put error");
    vTaskDelay(2000);
  }
  prefs.end();
  return result;
}

bool NVS_Config::read_wifi(NETWORK_CFG &nw_cfg) {
  Preferences prefs;
  if (!prefs.begin(NVS_WIFI, true)) {
    ui_message("wifi prefs begin error");
    prefs.end();
    vTaskDelay(2000);
    return false;
  }
  String ssid = prefs.getString("ssid");
  String psw = prefs.getString("psw");
  String ntp_server = prefs.getString("ntp_server");
  String tz = prefs.getString("tz");
  prefs.end();
  DPRINT(ssid + "|" + psw);
  if (ssid.isEmpty() || psw.isEmpty()) {
    ui_message("empty wifi prefs!");
    return false;
  }
  if (ntp_server.isEmpty() || tz.isEmpty()) {
    ui_message("empty NTP prefs!");
    return false;
  }
  nw_cfg.ssid = strdup(ssid.c_str());
  nw_cfg.psw = strdup(psw.c_str());
  nw_cfg.ntp_server = strdup(ntp_server.c_str());
  nw_cfg.tz = strdup(tz.c_str());
  DPRINT("Wifi config: " + String(nw_cfg.ssid) + "|" + String(nw_cfg.psw));
  DPRINT("NTP config: " + String(nw_cfg.ntp_server) + "|" + String(nw_cfg.tz));
  return true;
}

bool NVS_Config::write_players(const PLAYERS &players) {
  Preferences prefs;
  bool result = false;
  if (!prefs.begin(NVS_PLAYERS, false)) {
    ui_message("players prefs begin error");
    prefs.end();
    vTaskDelay(2000);
    return result;
  }
  prefs.clear();
  result = true;
  int i = 0;
  for (auto pl : players) {
    string key = std::to_string(i);
    String data = String(pl->player_name) + "|" + String(pl->player_hostname) +
                  "|" + String(std::to_string(pl->player_port).c_str());
    if (prefs.putString(key.c_str(), data) == 0) {
      result = false;
      ui_message("players prefs put error");
      vTaskDelay(2000);
      break;
    }
    DPRINT(data.c_str());
    ++i;
  }
  prefs.end();
  ui_message("Saved " + String(i) + "players");
  return result;
}

bool NVS_Config::read_players(PLAYERS &players) {
  Preferences prefs;
  bool result = false;
  if (!prefs.begin(NVS_PLAYERS, true)) {
    ui_message("players prefs begin error");
    prefs.end();
    vTaskDelay(2000);
    return result;
  }
  int i = 0;
  while (true) {
    string key = std::to_string(i);
    if (!prefs.isKey(key.c_str())) {
      break;
    }
    String pl = prefs.getString(key.c_str());
    if (pl.isEmpty()) {
      break;
    } else {
      vector<string> parts = split(string(pl.c_str()), '|');
      uint16_t port;
      if (parts.size() == 3 && !parse_port(parts[2], port)) {
        ui_message("invalid port: " + pl);
      } else if (parts.size() == 3) {
        auto mpd = new MPD_PLAYER();
        mpd->player_name = strdup(parts[0].c_str());
        mpd->player_hostname = strdup(parts[1].c_str());
        mpd->player_ip = NULL;
        mpd->player_port = port;
        players.push_back(mpd);
        ui_message(String(mpd->player_name) + " " +
                          String(mpd->player_hostname) + ":" +
                          String(mpd->player_port));
      }
    }
    DPRINT(pl);
    ++i;
  }
  if (i > 0) {
    result = true;
  }
  prefs.end();
  ui_message("Loaded " + String(i) + " players");
  return result;
}

bool NVS_Config::write_favourites(const FAVOURITES &favourites) {
  Preferences prefs;
  bool result = false;
  if (!prefs.begin("favs", false)) {
    ui_message("favs prefs begin error");
    prefs.end();
    vTaskDelay(2000);
    return result;
  }
  prefs.clear();
  result = true;
  int i = 0;
  for (auto f : favourites) {
    string key = std::to_string(i);
    String data = String(f->fav_name) + "|" + String(f->fav_url);
    if (prefs.putString(key.c_str(), data) == 0) {
      result = false;
      ui_message("favs prefs put error");
      vTaskDelay(2000);
      break;
    }
    DPRINT(data.c_str());
    ++i;
  }
  prefs.end();
  ui_message("Saved " + String(i) + "favourites");
  return result;
}

bool NVS_Config::read_favourites(FAVOURITES &favourites) {
  Preferences prefs;
  bool result = false;
  if (!prefs.begin("favs", true)) {
    ui_message("favs prefs begin error");
    prefs.end();
    vTaskDelay(2000);
    return result;
  }
  int i = 0;
  while (true) {
    string key = std::to_string(i);
    if (!prefs.isKey(key.c_str())) {
      break;
    }
    String fav = prefs.getString(key.c_str());
    if (fav.isEmpty()) {
      break;
    }
    DPRINT(fav);
    // name|url, split at the first '|' (the URL may contain one)
    int sep = fav.indexOf('|');
    if (sep > 0 && sep + 1 < (int)fav.length()) {
      FAVOURITE *f = new FAVOURITE();
      f->fav_name = strdup(fav.substring(0, sep).c_str());
      f->fav_url = strdup(fav.substring(sep + 1).c_str());
      favourites.push_back(f);
    }
    ++i;
  }
  if (i > 0) {
    result = true;
  }
  prefs.end();
  ui_message("Loaded " + String(favourites.size()) + " favourites");
  return result;
}

void NVS_Config::write_player_index(uint16_t new_pl) {
  Preferences prefs;
  if (!prefs.begin(NVS_CUR_MPD, false)) {
    ui_message("cur_mpd prefs begin error");
    prefs.end();
    vTaskDelay(2000);
    return;
  }
  DPRINT("wprefs player: " + String(new_pl));
  Config.set_player_index(new_pl);
  bool result = prefs.putUShort("cur_mpd", new_pl) > 0;
  if (!result) {
    ui_message("cur_mpd prefs put error");
    vTaskDelay(2000);
  }
  prefs.end();
}

bool NVS_Config::read_player_index() {
  Preferences prefs;
  if (!prefs.begin(NVS_CUR_MPD, true)) {
    prefs.end();
    ui_message("No cur_mpd prefs!");
    write_player_index(0);
    Config.set_player_index(0);
    return true;
  }
  bool result = false;
  int cur_mpd = prefs.getUShort("cur_mpd", 999);
  DPRINT("cur_mpd = " + String(cur_mpd));
  if (cur_mpd != 999) {
    Config.set_player_index(cur_mpd);
    result = true;
  }
  prefs.end();
  return result;
}
