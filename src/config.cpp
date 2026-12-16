// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#include "config.h"

#include "ui.h"
#include "flash_fs.h"
#include "sdcard_fs.h"
#include "utils.h"
#include <ESPmDNS.h>
#include <wifi_utils.h>

static Configuration config;

Configuration &Config = config;

///
/// try to load a config from SD or from flash
///
bool Configuration::load_config() {
  if (this->load_SD_config()) {
    if (this->save_FLASH_config()) {
      ui_message("Configuration saved to FLASH");
    } else {
      ui_message("Error saving to FLASH");
    }
  } else {
    if (!this->load_FLASH_config()) {
      return false;
    }
  }
  return true;
}

void Configuration::set_player_index(uint16_t new_pl) {
  this->player_index = new_pl;
}

const MPD_PLAYER &Configuration::get_active_mpd() {
  auto player = &*(this->mpd_players[config.player_index]);
  auto null_ip = IPAddress((uint32_t)0);
  // convert .local hostname to ip if needed
  // start mDNS once (this is called for every MPD action)
  static bool mdns_started = false;
  if (!mdns_started) {
    if (!MDNS.begin("m5paper")) {
      ui_message("MDNS begin failure!");
      return *player;
    }
    mdns_started = true;
  }
  if (player->player_ip == NULL) {
    string localname = string(player->player_hostname);
    auto pos = localname.find(".local");
    auto ip = null_ip;
    if (pos != std::string::npos) {
      // ESP32 MDNS bug: .local suffix has to be stripped !
      localname.erase(pos, localname.length());
      // for (auto& c : localname) { c = toupper(c); }
      ui_message("MDNS lookup: " + String(localname.c_str()));
      ip = MDNS.queryHost(localname.c_str());
    }
    if (ip == null_ip) {
      localname += ".local";
      ui_message("MDNS lookup: " + String(localname.c_str()));
      ip = MDNS.queryHost(player->player_hostname);
    }
    if (ip != null_ip) {
      ui_message("MDNS IP: " + ip.toString());
      player->player_ip = strdup(ip.toString().c_str());
    } else {
      ui_message("MDNS IP: not found");
      player->player_ip = strdup(player->player_hostname);
    }
  }
  return *player;
}

const NETWORK_CFG &Configuration::getNW_CFG() { return this->nw_cfg; }

const PLAYERS &Configuration::getPlayers() { return this->mpd_players; }

const FAVOURITES &Configuration::getFavourites() { return this->favourites; }

bool Configuration::load_SD_config() {
  ui_message("Check SD config");
  if (SD_Config::read_wifi(this->nw_cfg) &&
      SD_Config::read_players(this->mpd_players) &&
      SD_Config::read_favourites(this->favourites)) {
    return true;
  } else {
    return false;
  }
}

bool Configuration::load_FLASH_config() {
  ui_message("Load FLASH config");
  if (NVS_Config::read_wifi(this->nw_cfg) &&
      NVS_Config::read_players(this->mpd_players) &&
      NVS_Config::read_favourites(this->favourites) &&
      NVS_Config::read_player_index()) {
    return true;
  } else {
    return false;
  }
}

bool Configuration::save_FLASH_config() {
  ui_message("Save FLASH config");
  if (NVS_Config::write_wifi(this->nw_cfg) &&
      NVS_Config::write_players(this->mpd_players) &&
      NVS_Config::write_favourites(this->favourites)) {
    return true;
  } else {
    return false;
  }
}
