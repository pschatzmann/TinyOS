#pragma once
/**
 * @file Icons.h
 * @brief Line icons of TinyOS. Every icon is an IconPainter: it draws a glyph
 * centered in the box r with the color and line thickness, so it can be used
 * for launcher tiles, list items and icon buttons alike.
 */
#include <math.h>

#include "TinyOS/Config.h"

namespace tinyos {
namespace icons {

using Surface = tinygpu::ISurface<RGB>;
using tinymd::Bounds;

inline void line(Surface& t, int32_t x0, int32_t y0, int32_t x1, int32_t y1, RGB c, uint8_t th) {
  tinymd::drawLineThick<RGB>(t, x0, y0, x1, y1, c, th);
}

inline void box(Surface& t, int32_t x, int32_t y, int32_t w, int32_t h, RGB c, uint8_t th) {
  line(t, x, y, x + w, y, c, th);
  line(t, x + w, y, x + w, y + h, c, th);
  line(t, x + w, y + h, x, y + h, c, th);
  line(t, x, y + h, x, y, c, th);
}

inline void fill(Surface& t, int32_t x, int32_t y, int32_t w, int32_t h, RGB c) {
  if (w <= 0 || h <= 0 || x < 0 || y < 0) return;
  t.fillRect(tinymd::toPx(x), tinymd::toPx(y), tinymd::toPx(w), tinymd::toPx(h), c);
}

inline void ring(Surface& t, int32_t cx, int32_t cy, int32_t r, RGB c, uint8_t th) {
  if (r <= 0 || cx < r || cy < r) return;
  for (int i = 0; i < th && r - i > 0; ++i) t.drawCircle(tinymd::toPx(cx), tinymd::toPx(cy), tinymd::toPx(r - i), c);
}

/// The square that the glyph is drawn in: centered in r, with a margin.
inline Bounds square(const Bounds& r, int percent = 80) {
  const int32_t s = (r.w < r.h ? r.w : r.h) * percent / 100;
  return Bounds(r.centerX() - s / 2, r.centerY() - s / 2, s, s);
}

// ---- app icons ---------------------------------------------------------------

/// Calculator: body, display and 3 x 3 keys.
inline void calculator(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t w = b.w * 70 / 100, x = b.centerX() - w / 2;
  box(t, x, b.y, w, b.h, c, th);
  const int32_t pad = b.w / 10;
  fill(t, x + pad, b.y + pad, w - 2 * pad + 1, b.h / 5, c);
  const int32_t top = b.y + pad * 2 + b.h / 5;
  const int32_t cell = (w - 2 * pad) / 3;
  const int32_t rows = (b.y + b.h - pad - top) / 3;
  const int32_t k = cell * 55 / 100;
  for (int row = 0; row < 3; ++row) {
    for (int col = 0; col < 3; ++col) {
      fill(t, x + pad + col * cell + (cell - k) / 2, top + row * rows + (rows - k) / 2, k, k, c);
    }
  }
}

/// Open book.
inline void book(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t x0 = b.x, x1 = b.x + b.w, cx = b.centerX();
  const int32_t y0 = b.y + b.h / 6, y1 = b.y + b.h - b.h / 6, sag = b.h / 10;
  // left page
  line(t, cx, y0 + sag, x0, y0, c, th);
  line(t, x0, y0, x0, y1 - sag, c, th);
  line(t, x0, y1 - sag, cx, y1, c, th);
  // right page
  line(t, cx, y0 + sag, x1, y0, c, th);
  line(t, x1, y0, x1, y1 - sag, c, th);
  line(t, x1, y1 - sag, cx, y1, c, th);
  // spine
  line(t, cx, y0 + sag, cx, y1, c, th);
  // text lines
  for (int i = 1; i <= 3; ++i) {
    const int32_t y = y0 + (y1 - y0) * i / 5;
    line(t, x0 + b.w / 10, y, cx - b.w / 10, y + sag / 2, c, 1);
    line(t, cx + b.w / 10, y + sag / 2, x1 - b.w / 10, y, c, 1);
  }
}

/// A page with a folded corner (generic document).
inline void file(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t w = b.w * 72 / 100, x = b.centerX() - w / 2, fold = w * 35 / 100;
  line(t, x, b.y, x + w - fold, b.y, c, th);
  line(t, x + w - fold, b.y, x + w, b.y + fold, c, th);
  line(t, x + w, b.y + fold, x + w, b.y + b.h, c, th);
  line(t, x + w, b.y + b.h, x, b.y + b.h, c, th);
  line(t, x, b.y + b.h, x, b.y, c, th);
  line(t, x + w - fold, b.y, x + w - fold, b.y + fold, c, th);
  line(t, x + w - fold, b.y + fold, x + w, b.y + fold, c, th);
}

/// A page with lines of text.
inline void textFile(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  file(t, r, c, th);
  const Bounds b = square(r);
  const int32_t w = b.w * 72 / 100, x = b.centerX() - w / 2;
  for (int i = 0; i < 3; ++i) {
    const int32_t y = b.y + b.h * (45 + i * 17) / 100;
    line(t, x + w / 5, y, x + w - w / 5, y, c, 1);
  }
}

/// A page with a pencil: the text editor.
inline void editor(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t w = b.w * 60 / 100, x = b.x + b.w / 10;
  box(t, x, b.y, w, b.h, c, th);
  for (int i = 0; i < 4; ++i) {
    const int32_t y = b.y + b.h * (20 + i * 17) / 100;
    line(t, x + w / 5, y, x + w - w / 4, y, c, 1);
  }
  // pencil
  const int32_t px0 = b.x + b.w * 50 / 100, py0 = b.y + b.h * 95 / 100;
  const int32_t px1 = b.x + b.w * 95 / 100, py1 = b.y + b.h * 40 / 100;
  line(t, px0 + b.w / 12, py0 - b.h / 12, px1, py1, c, th + 2);
  line(t, px0, py0, px0 + b.w / 12, py0 - b.h / 12, c, th);
}

/// Envelope.
inline void mail(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t h = b.h * 70 / 100, y = b.centerY() - h / 2;
  box(t, b.x, y, b.w, h, c, th);
  line(t, b.x, y, b.centerX(), y + h * 60 / 100, c, th);
  line(t, b.centerX(), y + h * 60 / 100, b.x + b.w, y, c, th);
}

/// Telephone: a handset (the handle bent around the lower left, the earpiece
/// at the top and the mouthpiece at the right).
inline void phone(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 84);
  const float cx = b.x + b.w * 0.88f, cy = b.y + b.h * 0.12f, rad = b.w * 0.74f;
  const uint8_t body = static_cast<uint8_t>(b.w / 5 > th ? b.w / 5 : th);
  const uint8_t pad = static_cast<uint8_t>(body * 2);
  // the handle: a quarter circle from the left (180 degrees) to the bottom (90 degrees)
  const int kSteps = 10;
  for (int i = 0; i < kSteps; ++i) {
    const float a0 = 3.14159265f * (1.0f - 0.5f * i / kSteps), a1 = 3.14159265f * (1.0f - 0.5f * (i + 1) / kSteps);
    line(t, static_cast<int32_t>(cx + cosf(a0) * rad), static_cast<int32_t>(cy + sinf(a0) * rad),
         static_cast<int32_t>(cx + cosf(a1) * rad), static_cast<int32_t>(cy + sinf(a1) * rad), c, body);
  }
  // the earpiece (top end) and the mouthpiece (right end): toward the center
  const float len = rad * 0.36f;
  line(t, static_cast<int32_t>(cx - rad), static_cast<int32_t>(cy), static_cast<int32_t>(cx - rad + len),
       static_cast<int32_t>(cy), c, pad);
  line(t, static_cast<int32_t>(cx), static_cast<int32_t>(cy + rad), static_cast<int32_t>(cx),
       static_cast<int32_t>(cy + rad - len), c, pad);
}

/// Information: an "i" in a circle.
inline void info(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 84);
  const int32_t cx = b.centerX(), cy = b.centerY(), rad = b.w / 2;
  ring(t, cx, cy, rad, c, th);
  fill(t, cx - th, cy - rad * 55 / 100, 2 * th, 2 * th, c);
  line(t, cx, cy - rad * 15 / 100, cx, cy + rad * 55 / 100, c, th + 1);
}

/// Folder.
inline void folder(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t top = b.y + b.h * 15 / 100, tab = b.y + b.h * 28 / 100, bottom = b.y + b.h * 85 / 100;
  const int32_t tabEnd = b.x + b.w * 40 / 100;
  line(t, b.x, top, tabEnd, top, c, th);
  line(t, tabEnd, top, tabEnd + b.w / 10, tab, c, th);
  line(t, tabEnd + b.w / 10, tab, b.x + b.w, tab, c, th);
  line(t, b.x + b.w, tab, b.x + b.w, bottom, c, th);
  line(t, b.x + b.w, bottom, b.x, bottom, c, th);
  line(t, b.x, bottom, b.x, top, c, th);
  line(t, b.x, tab + b.h / 10, b.x + b.w, tab + b.h / 10, c, 1);
}

/// Clock face with hands.
inline void clock(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 84);
  const int32_t cx = b.centerX(), cy = b.centerY(), rad = b.w / 2;
  ring(t, cx, cy, rad, c, th);
  for (int i = 0; i < 12; i += 3) {
    const float a = i * 3.14159265f / 6.0f;
    line(t, cx + static_cast<int32_t>(sinf(a) * rad * 0.75f), cy - static_cast<int32_t>(cosf(a) * rad * 0.75f),
         cx + static_cast<int32_t>(sinf(a) * rad * 0.9f), cy - static_cast<int32_t>(cosf(a) * rad * 0.9f), c, 1);
  }
  line(t, cx, cy, cx, cy - rad * 60 / 100, c, th);
  line(t, cx, cy, cx + rad * 45 / 100, cy + rad * 20 / 100, c, th);
}

/// Picture: frame, mountains and sun.
inline void image(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t h = b.h * 78 / 100, y = b.centerY() - h / 2, bottom = y + h;
  box(t, b.x, y, b.w, h, c, th);
  line(t, b.x, bottom - h / 6, b.x + b.w * 35 / 100, y + h * 45 / 100, c, th);
  line(t, b.x + b.w * 35 / 100, y + h * 45 / 100, b.x + b.w * 60 / 100, bottom - h / 4, c, th);
  line(t, b.x + b.w * 55 / 100, bottom - h * 35 / 100, b.x + b.w * 72 / 100, y + h * 55 / 100, c, th);
  line(t, b.x + b.w * 72 / 100, y + h * 55 / 100, b.x + b.w, bottom - h / 6, c, th);
  ring(t, b.x + b.w * 72 / 100, y + h * 27 / 100, b.w / 10, c, 1);
}

/// Gear.
inline void settings(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 84);
  const int32_t cx = b.centerX(), cy = b.centerY(), rad = b.w / 2;
  ring(t, cx, cy, rad * 30 / 100, c, th);
  ring(t, cx, cy, rad * 65 / 100, c, th);
  for (int i = 0; i < 8; ++i) {
    const float a = i * 3.14159265f / 4.0f;
    line(t, cx + static_cast<int32_t>(cosf(a) * rad * 0.65f), cy + static_cast<int32_t>(sinf(a) * rad * 0.65f),
         cx + static_cast<int32_t>(cosf(a) * rad), cy + static_cast<int32_t>(sinf(a) * rad), c, th + 2);
  }
}

/// Two stacked cards: the recent apps.
inline void recents(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 70);
  const int32_t off = b.w / 5;
  box(t, b.x + off, b.y, b.w - off, b.h - off, c, th);
  box(t, b.x, b.y + off, b.w - off, b.h - off, c, th);
}

// ---- navigation and actions ---------------------------------------------------------

/// Navigation bar: back (triangle pointing left).
inline void navBack(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 50);
  line(t, b.x + b.w, b.y, b.x, b.centerY(), c, th);
  line(t, b.x, b.centerY(), b.x + b.w, b.y + b.h, c, th);
  line(t, b.x + b.w, b.y + b.h, b.x + b.w, b.y, c, th);
}

/// Navigation bar: home (circle).
inline void navHome(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 52);
  ring(t, b.centerX(), b.centerY(), b.w / 2, c, th);
}

/// Navigation bar: recents (square).
inline void navRecents(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 44);
  box(t, b.x, b.y, b.w, b.h, c, th);
}

/// Arrow pointing left (app bar back / up).
inline void arrowBack(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 50);
  line(t, b.x, b.centerY(), b.x + b.w, b.centerY(), c, th);
  line(t, b.x, b.centerY(), b.x + b.w / 2, b.y, c, th);
  line(t, b.x, b.centerY(), b.x + b.w / 2, b.y + b.h, c, th);
}

/// Waste bin.
inline void trash(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 60);
  line(t, b.x, b.y + b.h / 6, b.x + b.w, b.y + b.h / 6, c, th);
  line(t, b.x + b.w / 3, b.y, b.x + b.w * 2 / 3, b.y, c, th);
  box(t, b.x + b.w / 8, b.y + b.h / 6, b.w * 3 / 4, b.h * 5 / 6, c, th);
}

/// Floppy disk: save.
inline void save(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 56);
  box(t, b.x, b.y, b.w, b.h, c, th);
  box(t, b.x + b.w / 4, b.y, b.w / 2, b.h / 3, c, 1);
  box(t, b.x + b.w / 5, b.y + b.h / 2 + 1, b.w * 3 / 5, b.h / 2 - 1, c, 1);
}

// ---- media ---------------------------------------------------------------------

/// Two beamed eighth notes: music.
inline void music(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t x0 = b.x + b.w * 30 / 100, x1 = b.x + b.w * 85 / 100;
  const int32_t top0 = b.y + b.h * 15 / 100, top1 = b.y + b.h * 5 / 100;
  const int32_t y0 = b.y + b.h * 75 / 100, y1 = b.y + b.h * 65 / 100;
  const int32_t rad = b.w * 13 / 100;
  line(t, x0, y0, x0, top0, c, th);
  line(t, x1, y1, x1, top1, c, th);
  line(t, x0, top0, x1, top1, c, th + 2);
  if (x0 > rad && y0 > rad) t.fillCircle(tinymd::toPx(x0 - rad + 1), tinymd::toPx(y0), tinymd::toPx(rad), c);
  if (x1 > rad && y1 > rad) t.fillCircle(tinymd::toPx(x1 - rad + 1), tinymd::toPx(y1), tinymd::toPx(rad), c);
}

/// Film strip: video.
inline void video(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t h = b.h * 70 / 100, y = b.centerY() - h / 2;
  box(t, b.x, y, b.w, h, c, th);
  const int32_t hole = b.w / 10;
  for (int i = 0; i < 4; ++i) {
    const int32_t x = b.x + b.w * (12 + i * 22) / 100;
    fill(t, x, y + hole / 2 + 1, hole, hole, c);
    fill(t, x, y + h - hole - hole / 2, hole, hole, c);
  }
  // play triangle in the middle
  tinymd::fillTriangle<RGB>(t, b.centerX() - b.w / 8, b.centerY() - b.h / 8, b.centerX() - b.w / 8,
                            b.centerY() + b.h / 8, b.centerX() + b.w / 7, b.centerY(), c);
}

/// Play (filled triangle).
inline void play(Surface& t, const Bounds& r, RGB c, uint8_t) {
  const Bounds b = square(r, 46);
  tinymd::fillTriangle<RGB>(t, b.x + b.w / 8, b.y, b.x + b.w / 8, b.y + b.h, b.x + b.w, b.centerY(), c);
}

/// Pause (two bars).
inline void pause(Surface& t, const Bounds& r, RGB c, uint8_t) {
  const Bounds b = square(r, 44);
  fill(t, b.x + b.w / 8, b.y, b.w / 4 + 1, b.h, c);
  fill(t, b.x + b.w * 5 / 8, b.y, b.w / 4 + 1, b.h, c);
}

/// Stop (square).
inline void stop(Surface& t, const Bounds& r, RGB c, uint8_t) {
  const Bounds b = square(r, 40);
  fill(t, b.x, b.y, b.w, b.h, c);
}

/// Next track (triangle and bar).
inline void skipNext(Surface& t, const Bounds& r, RGB c, uint8_t) {
  const Bounds b = square(r, 44);
  tinymd::fillTriangle<RGB>(t, b.x, b.y, b.x, b.y + b.h, b.x + b.w * 75 / 100, b.centerY(), c);
  fill(t, b.x + b.w * 78 / 100, b.y, b.w / 5, b.h + 1, c);
}

/// Previous track (bar and triangle).
inline void skipPrevious(Surface& t, const Bounds& r, RGB c, uint8_t) {
  const Bounds b = square(r, 44);
  fill(t, b.x, b.y, b.w / 5, b.h + 1, c);
  tinymd::fillTriangle<RGB>(t, b.x + b.w, b.y, b.x + b.w, b.y + b.h, b.x + b.w * 25 / 100, b.centerY(), c);
}

// ---- to-do ---------------------------------------------------------------------

/// An empty check box.
inline void checkbox(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 56);
  box(t, b.x, b.y, b.w, b.h, c, th);
}

/// A check box with a check mark.
inline void checkboxChecked(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 56);
  fill(t, b.x, b.y, b.w + 1, b.h + 1, c);
  const RGB white = rgb(0xFFFFFF);
  line(t, b.x + b.w * 22 / 100, b.y + b.h * 52 / 100, b.x + b.w * 42 / 100, b.y + b.h * 72 / 100, white, th);
  line(t, b.x + b.w * 42 / 100, b.y + b.h * 72 / 100, b.x + b.w * 80 / 100, b.y + b.h * 30 / 100, white, th);
}

/// A list with check marks: the to-do app.
inline void todo(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t rowH = b.h / 3, mark = rowH * 60 / 100;
  for (int i = 0; i < 3; ++i) {
    const int32_t y = b.y + i * rowH + (rowH - mark) / 2;
    box(t, b.x, y, mark, mark, c, 1);
    if (i < 2) {
      line(t, b.x + mark * 20 / 100, y + mark / 2, b.x + mark * 45 / 100, y + mark * 80 / 100, c, th);
      line(t, b.x + mark * 45 / 100, y + mark * 80 / 100, b.x + mark, y, c, th);
    }
    line(t, b.x + mark + b.w / 8, y + mark / 2, b.x + b.w, y + mark / 2, c, th);
  }
}

/// A calendar page: binding rings, the header and a grid of days.
inline void calendar(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r);
  const int32_t top = b.y + b.h / 8;
  box(t, b.x, top, b.w, b.h - b.h / 8, c, th);
  line(t, b.x, top + b.h / 4, b.x + b.w, top + b.h / 4, c, th);
  line(t, b.x + b.w / 4, b.y, b.x + b.w / 4, top + b.h / 8, c, th);
  line(t, b.x + b.w * 3 / 4, b.y, b.x + b.w * 3 / 4, top + b.h / 8, c, th);
  const int32_t cell = b.w / 5, dot = cell * 45 / 100;
  for (int row = 0; row < 2; ++row)
    for (int col = 0; col < 3; ++col)
      fill(t, b.x + cell * (col + 1) + (cell - dot) / 2 - cell / 2 + cell / 4,
           top + b.h / 4 + b.h / 8 + row * cell + (cell - dot) / 2, dot, dot, c);
}

// ---- clock ---------------------------------------------------------------------

/// Alarm clock: a clock face with two bells and feet.
inline void alarm(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 90);
  const int32_t cx = b.centerX(), cy = b.centerY() + b.h / 16, rad = b.w * 36 / 100;
  ring(t, cx, cy, rad, c, th);
  line(t, cx, cy, cx, cy - rad * 60 / 100, c, th);
  line(t, cx, cy, cx + rad * 45 / 100, cy, c, th);
  // the bells
  line(t, b.x + b.w / 10, b.y + b.h / 5, b.x + b.w * 3 / 10, b.y + b.h / 20, c, th + 1);
  line(t, b.x + b.w * 9 / 10, b.y + b.h / 5, b.x + b.w * 7 / 10, b.y + b.h / 20, c, th + 1);
  // the feet
  line(t, cx - rad * 70 / 100, cy + rad * 70 / 100, cx - rad, cy + rad + b.h / 10, c, th);
  line(t, cx + rad * 70 / 100, cy + rad * 70 / 100, cx + rad, cy + rad + b.h / 10, c, th);
}

/// Hourglass: the timer.
inline void hourglass(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 80);
  const int32_t x0 = b.x + b.w / 5, x1 = b.x + b.w - b.w / 5, top = b.y, bottom = b.y + b.h, mid = b.centerY();
  line(t, x0 - b.w / 10, top, x1 + b.w / 10, top, c, th);
  line(t, x0 - b.w / 10, bottom, x1 + b.w / 10, bottom, c, th);
  line(t, x0, top, b.centerX(), mid, c, th);
  line(t, x1, top, b.centerX(), mid, c, th);
  line(t, b.centerX(), mid, x0, bottom, c, th);
  line(t, b.centerX(), mid, x1, bottom, c, th);
  tinymd::fillTriangle<RGB>(t, b.centerX(), bottom - b.h / 4, x0 + b.w / 10, bottom - 1, x1 - b.w / 10, bottom - 1, c);
}

/// Stopwatch: a dial with a button on top and a hand.
inline void stopwatch(Surface& t, const Bounds& r, RGB c, uint8_t th) {
  const Bounds b = square(r, 86);
  const int32_t cx = b.centerX(), cy = b.centerY() + b.h / 12, rad = b.w * 40 / 100;
  ring(t, cx, cy, rad, c, th);
  fill(t, cx - b.w / 12, b.y, b.w / 6, b.h / 10, c);
  line(t, cx, b.y + b.h / 10, cx, cy - rad, c, th);
  line(t, cx, cy, cx + rad * 50 / 100, cy - rad * 50 / 100, c, th);
}

}  // namespace icons
}  // namespace tinyos
