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
// IMPLIED, INCLUDING BUT NOT LIMITED TO THWARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include <M5Unified.h>

#include "config.h"
#include "epdfunctions.h"

static M5Canvas topline(&M5.Display);    // 0 - 40
static M5Canvas canvas(&M5.Display);     // 40 - 880
static M5Canvas bottomline(&M5.Display); // 920 - 40

static void init_canvas(M5Canvas &c, int32_t w, int32_t h) {
  c.setColorDepth(8);
  c.setPsram(true);
  c.createSprite(w, h);
  c.setTextSize(3);
  c.setTextColor(TFT_BLACK, TFT_WHITE);
  c.fillSprite(TFT_WHITE);
}

// Don't use epd_fastest: M5GFX then doesn't wait for a running refresh of the
// same area to finish, so quickly repeated updates (the top line during
// startup) leave the old text on the panel. epd_fast is the same black/white
// rendering but waits.
static void push_canvas(M5Canvas &c, int32_t y, epd_mode_t mode) {
  M5.Display.setEpdMode(mode);
  c.pushSprite(0, y);
}

void epd_init() {
  // rotation 0 on M5GFX is portrait, the same as M5EPD SetRotation(90).
  // M5.Display and M5.Touch rotate together; M5.begin() already cleared the
  // panel.
  M5.Display.setRotation(0);
  // create canvases
  init_canvas(topline, 540, 40);
  init_canvas(canvas, 540, 880);
  // text area with a 10 pixel margin, wrapping lines start at the left margin
  canvas.setClipRect(10, 10, 520, 860);
  canvas.setTextWrap(true, false);
  init_canvas(bottomline, 540, 40);
}

void epd_print_topline(const String &s) {
  DPRINT(s);
  topline.fillSprite(TFT_WHITE);
  topline.drawString(s, 10, 10);
  push_canvas(topline, TOPLINE_Y, epd_mode_t::epd_fast);
}

void epd_print_canvas(const StatusLines &sl) {
  canvas.fillSprite(TFT_WHITE);
  canvas.setCursor(10, 10);
  canvas.setTextColor(TFT_BLACK, TFT_WHITE);
  for (auto line : sl) {
    DPRINT(line);
    canvas.setCursor(canvas.getCursorX(), canvas.getCursorY() + 14);
    canvas.println(line);
  }
  push_canvas(canvas, CANVAS_Y, epd_mode_t::epd_fast);
}

void epd_draw_menu(const MenuLines &lines, const int selected) {
  canvas.fillSprite(TFT_WHITE);
  int i = 0;
  for (auto l : lines) {
    DPRINT(l->text);
    if (i++ == selected) {
      canvas.setTextColor(TFT_WHITE, TFT_BLACK);
      canvas.drawString(l->text, l->x, l->y);
      canvas.setTextColor(TFT_BLACK, TFT_WHITE);
    } else {
      canvas.drawString(l->text, l->x, l->y);
    }
  }
  push_canvas(canvas, CANVAS_Y, epd_mode_t::epd_fast);
}

void epd_print_bottomline(const String &s) {
  DPRINT(s);
  bottomline.fillSprite(TFT_WHITE);
  bottomline.drawString(s, 10, 0);
  push_canvas(bottomline, BOTTOMLINE_Y, epd_mode_t::epd_fast);
}
