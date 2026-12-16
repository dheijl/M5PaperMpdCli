// Copyright (c) 2023-2026 @dheijl
// SPDX-License-Identifier: MIT

#include "menu.h"

#include <M5Unified.h>
#include <esp_task_wdt.h>

#include <algorithm>

#include "config.h"
#include "flash_fs.h"
#include "ui.h"
#include "wifi_utils.h"

// favourites per page: all rows but the "Back" row
static constexpr int FAVS_PER_PAGE = UI_MENU_ROWS - 1;
// close the menu when nothing happens for this long
static constexpr uint32_t MENU_TIMEOUT_MS = 60 * 1000;

static int favourite_pages() {
  const int nfavs = Config.getFavourites().size();
  // main menu: play/pause, player, the pages and "Close"
  return std::min((nfavs + FAVS_PER_PAGE - 1) / FAVS_PER_PAGE,
                  UI_MENU_ROWS - 3);
}

void Menu::show(const MpdState &st) {
  const auto &favs = Config.getFavourites();
  const int npages = favourite_pages();
  std::vector<std::string> items;
  items.push_back(st.ok() ? st.toggle_action() : "Play / pause");
  items.push_back(std::string("Player: ") +
                  Config.getPlayers()[Config.get_player_index()]->player_name);
  for (int page = 0; page < npages; page++) {
    const int from = page * FAVS_PER_PAGE + 1;
    const int to = std::min<int>(from + FAVS_PER_PAGE - 1, favs.size());
    items.push_back("Favourites " + std::to_string(from) + " - " +
                    std::to_string(to));
  }
  items.push_back("Close");
  ui_hint("Rocker: up / down, press = select");

  int selected = 0;
  while (true) {
    selected = this->run("Menu", "", items, selected, -1);
    if (selected <= -1 || selected == (int)items.size() - 1) {
      return; // time-out or Close
    }
    if (selected == 0) {
      ui_message("MPD: " + String(items[0].c_str()));
      if (start_wifi()) {
        mpd_toggle_play(Config.get_active_mpd());
      }
      return;
    }
    const Sub sub = selected == 1 ? this->select_player()
                                  : this->select_favourite(selected - 2);
    if (sub != Sub::Back) {
      return; // done, or time-out: don't wait another minute in the main menu
    }
    // Back from a submenu: main menu again
  }
}

Menu::Sub Menu::select_player() {
  const auto &players = Config.getPlayers();
  std::vector<std::string> items;
  for (auto p : players) {
    items.push_back(p->player_name);
  }
  const int current = Config.get_player_index();
  items.push_back("< Back");
  int selected = this->run("Player", "", items, current, current);
  if (selected < 0) {
    return Sub::TimeOut;
  }
  if (selected >= (int)players.size()) {
    return Sub::Back;
  }
  ui_message("Player: " + String(players[selected]->player_name));
  Config.set_player_index((uint16_t)selected);
  NVS_Config::write_player_index(selected);
  return Sub::Done;
}

Menu::Sub Menu::select_favourite(int page) {
  const auto &favs = Config.getFavourites();
  const int from = page * FAVS_PER_PAGE;
  const int to = std::min<int>(from + FAVS_PER_PAGE, favs.size());
  std::vector<std::string> items;
  for (int i = from; i < to; i++) {
    items.push_back(favs[i]->fav_name);
  }
  items.push_back("< Back");
  const std::string page_text =
      std::to_string(page + 1) + " / " + std::to_string(favourite_pages());
  int selected = this->run("Favourites", page_text, items, 0, -1);
  if (selected < 0) {
    return Sub::TimeOut;
  }
  if (selected >= to - from) {
    return Sub::Back;
  }
  const FAVOURITE &fav = *favs[from + selected];
  ui_message("Play " + String(fav.fav_name));
  if (start_wifi()) {
    mpd_play_favourite(Config.get_active_mpd(), fav);
  }
  return Sub::Done;
}

int Menu::run(const std::string &title, const std::string &page,
              const std::vector<std::string> &items, int selected,
              int marked) {
  const int n = std::min<int>(items.size(), UI_MENU_ROWS);
  bool repaint = true;
  uint32_t last_input = millis();
  while (millis() - last_input < MENU_TIMEOUT_MS) {
    esp_task_wdt_reset();
    if (repaint) {
      repaint = false;
      ui_draw_menu(title, page, items, selected, marked);
    }
    vTaskDelay(pdMS_TO_TICKS(10));
    M5.update();
    if (M5.BtnA.wasPressed()) { // up
      selected = (selected + n - 1) % n;
      repaint = true;
    } else if (M5.BtnC.wasPressed()) { // down
      selected = (selected + 1) % n;
      repaint = true;
    } else if (M5.BtnB.wasPressed()) { // select
      return selected;
    }
    // touch: the first tap on a row highlights it, a second one selects it
    for (size_t i = 0; i < M5.Touch.getCount(); ++i) {
      auto det = M5.Touch.getDetail(i);
      if (!det.wasPressed()) {
        continue;
      }
      DPRINT("TOUCH X=" + String(det.x) + ", Y=" + String(det.y));
      int row = ui_menu_row_at(det.y, n);
      if (row < 0) {
        continue;
      }
      last_input = millis();
      if (row == selected) {
        return selected;
      }
      selected = row;
      repaint = true;
    }
    if (repaint) {
      last_input = millis();
    }
  }
  return -1;
}
