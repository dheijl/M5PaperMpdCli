// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#pragma once

#include "config.h"

class SD_Config {
private:
  static bool parse_wifi_file(File wifif, NETWORK_CFG &ap);
  static bool parse_players_file(File plf, PLAYERS &players);
  static bool parse_favs_file(File favf, FAVOURITES &favourites);

public:
  static bool read_wifi(NETWORK_CFG &ap);
  static bool read_players(PLAYERS &players);
  static bool read_favourites(FAVOURITES &favourites);
};
