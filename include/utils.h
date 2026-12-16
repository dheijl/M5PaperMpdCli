// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#pragma once
#include <Arduino.h>
#include <string>
#include <vector>

using std::string;
using std::vector;

// sleep until the next update (sooner while playing), then restart
void shutdown_and_wake(bool playing);
// battery charge (0 - 100) from the battery voltage
int bat_percent();
// SHT30 temperature (C) and relative humidity (%)
bool read_sht30(float &temp, float &hum);
vector<string> split(const string &s, char delim);
// parse a TCP port number (1 .. 65535); false if s isn't one (std::stoi would
// throw, and an uncaught exception reboots the M5Paper)
bool parse_port(const string &s, uint16_t &port);
