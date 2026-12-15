// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#pragma once

#include <string>
#include <vector>

#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>

using std::string;
using std::vector;

#undef DEBUG
// #define DEBUG
#undef DEBUGMPDMESSAGES

#ifdef DEBUG
#define DPRINT(x) Serial.println(x);
#else
#define DPRINT(x)
#endif

typedef struct network_cfg {
  const char *ssid;
  const char *psw;
  const char *ntp_server;
  const char *tz;
} NETWORK_CFG;

typedef struct mpd_player {
  const char *player_name;
  const char *player_hostname;
  const char *player_ip;
  uint16_t player_port;
  const char *ntp_server;
  const char *tz;
} MPD_PLAYER;

typedef struct favourite {
  const char *fav_name;
  const char *fav_url;
} FAVOURITE;

typedef vector<MPD_PLAYER *> PLAYERS;
typedef vector<FAVOURITE *> FAVOURITES;

class Configuration {
private:
  uint16_t player_index;
  NETWORK_CFG nw_cfg;
  PLAYERS mpd_players;
  FAVOURITES favourites;
  bool load_SD_config();
  bool load_FLASH_config();
  bool save_FLASH_config();

public:
  const NETWORK_CFG &getNW_CFG();
  const PLAYERS &getPlayers();
  const FAVOURITES &getFavourites();
  bool load_config();
  void set_player_index(uint16_t new_pl);
  uint16_t get_player_index() const { return player_index; }
  const MPD_PLAYER &get_active_mpd();
};

extern Configuration &Config;
