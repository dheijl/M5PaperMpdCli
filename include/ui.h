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

#pragma once

#include <Arduino.h>

#include <string>
#include <vector>

#include "config.h"
#include "mpdcli.h"

// screen layout (540 x 960 portrait), every area is its own canvas:
//   y   0 ..  56: header: date/time (left), battery (right), black bar
//   y  56 .. 880: main area: now playing + sensors, or a menu
//   y 880 .. 960: footer: hint (next wake-up, menu keys) or message
// Until the now playing screen is first shown, messages are listed from the
// top of the screen down (boot log).
constexpr int32_t UI_W = 540;
constexpr int32_t UI_HEADER_Y = 0;
constexpr int32_t UI_HEADER_H = 56;
constexpr int32_t UI_MAIN_Y = UI_HEADER_Y + UI_HEADER_H;
constexpr int32_t UI_MAIN_H = 824;
constexpr int32_t UI_FOOTER_Y = UI_MAIN_Y + UI_MAIN_H;
constexpr int32_t UI_FOOTER_H = 960 - UI_FOOTER_Y;

// menus: a title row and up to UI_MENU_ROWS item rows
constexpr int32_t UI_MENU_TITLE_H = 72;
constexpr int32_t UI_MENU_ROW_H = 54;
constexpr int UI_MENU_ROWS = (UI_MAIN_H - UI_MENU_TITLE_H) / UI_MENU_ROW_H;

void ui_init();
// progress / status message: a new line of the boot log, or the footer
// once the now playing screen has been shown
void ui_message(const String &s);
// hint (footer), wrapped over 2 lines if needed
void ui_hint(const String &s);
// header + now playing + sensors, in a single e-paper refresh
void ui_show_mpd(const MPD_PLAYER &player, const MpdState &st);
// footer hint while waiting for input on the now playing screen
void ui_input_hint(const MpdState &st);
// true if screen point (x, y) is on the state ("Playing", ...) button of the
// now playing screen (only a button when the player is reachable)
bool ui_state_button_hit(const MpdState &st, int32_t x, int32_t y);
// menu in the main area; selected: highlighted row, marked: row with a
// "current" dot (-1: none); page: e.g. "2/3" (right of the title)
void ui_draw_menu(const std::string &title, const std::string &page,
                  const std::vector<std::string> &items, int selected,
                  int marked);
// the menu row at screen y, -1 if none
int ui_menu_row_at(int32_t y, size_t n_items);
