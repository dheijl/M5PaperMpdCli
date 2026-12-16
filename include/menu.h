// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#pragma once

#include <string>
#include <vector>

#include "mpdcli.h"

// The menu, shown in the main area of the screen. Navigation: rocker up /
// down moves the selection, pressing the rocker selects. Touch: tap a row to
// highlight it, tap it again to select it.
class Menu {
public:
  // run the menu until an action was done, Close was selected, or nothing
  // happened for a minute; st: the current player state (for the play/pause
  // label)
  void show(const MpdState &st);

private:
  // returns the selected row, or -1 on time-out
  int run(const std::string &title, const std::string &page,
          const std::vector<std::string> &items, int selected, int marked);
  // what a submenu did
  enum class Sub { Done, Back, TimeOut };
  Sub select_player();
  Sub select_favourite(int page);
};
