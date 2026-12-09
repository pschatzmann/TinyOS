#pragma once
#include <memory>

#include "TinyOS/Config.h"
#include "TinyOS/Core/Clock.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/UI/SystemTheme.h"

namespace tinyos {

/**
 * @brief Draws the status bar (time, date, WiFi, battery) at the top and the
 * navigation bar (back, home, recents) at the bottom of the physical
 * display. Each bar is rendered into its own small buffer and written to its
 * position on the display.
 */
class SystemBars {
 public:
  enum Button { kNone = -1, kBack = 0, kHome = 1, kRecents = 2 };

  void begin(tinygpu::LCDBoard& board, int32_t statusHeight, int32_t navHeight) {
    begin(board, board.display(), statusHeight, navHeight);
  }
  /// The bars are written to `display` (e.g. a PointerDisplay over the panel of the board).
  void begin(tinygpu::LCDBoard& board, tinygpu::DisplayDriver<RGB>& display, int32_t statusHeight, int32_t navHeight) {
    display_ = &display;
    width_ = static_cast<int32_t>(board.width());
    height_ = static_cast<int32_t>(board.height());
    statusHeight_ = statusHeight;
    navHeight_ = navHeight;
  }

  void setTheme(const Theme& theme) { theme_ = theme; }

  /// battery: percent or -1 (not shown); wifi: 0..4 bars or -1 (not shown).
  void drawStatus(const ClockTime& time, int battery, int wifi) {
    if (display_ == nullptr || statusHeight_ <= 0) return;
    tinygpu::Surface<RGB>& s = surface(status_, statusHeight_);
    const RGB bg = statusBackground();
    const RGB fg = theme_.colors.onPrimary;
    s.clear(bg);
    tinygpu::IFont<RGB>& font = SystemFonts::body();
    const int32_t ty = (statusHeight_ - textHeight(font)) / 2;
    const std::string clock = formatTime(time);
    font.drawText(s, 8, static_cast<int16_t>(ty), clock.c_str(), fg, bg, false);

    // the icons at the right
    int32_t x = width_ - 6;
    const int32_t iconH = statusHeight_ * 70 / 100;
    const int32_t iconY = (statusHeight_ - iconH) / 2;
    if (battery >= 0) {
      x -= iconH * 60 / 100;
      tinymd::drawBattery<RGB>(s, tinymd::Bounds(x, iconY, iconH * 60 / 100, iconH), battery, fg, fg, bg);
      x -= 6;
    }
    if (wifi >= 0) {
      x -= iconH;
      tinymd::drawWifiStrength<RGB>(s, tinymd::Bounds(x, iconY, iconH, iconH), wifi, fg,
                                    tinymd::blend(fg, bg, 0.6f));
    }

    // the date between the time and the icons: in the middle if there is room,
    // else next to the time; "Mon, 30 Nov", or "30 Nov" on narrow displays
    const int32_t left = 8 + textWidth(font, clock.c_str()) + 8;
    const int32_t right = x - 8;
    std::string date = formatDate(time);
    if (!date.empty() && textWidth(font, date.c_str()) > right - left) date = formatShortDate(time);
    const int32_t dateW = date.empty() ? 0 : textWidth(font, date.c_str());
    if (dateW > 0 && dateW <= right - left) {
      int32_t dateX = (width_ - dateW) / 2;
      if (dateX < left || dateX + dateW > right) dateX = left;
      font.drawText(s, static_cast<int16_t>(dateX), static_cast<int16_t>(ty), date.c_str(), fg, bg, false);
    }
    display_->writeData(s, 0, 0);
  }

  /// pressed: the button that is held down (highlighted), or kNone.
  void drawNav(int pressed) {
    if (display_ == nullptr || navHeight_ <= 0) return;
    tinygpu::Surface<RGB>& s = surface(nav_, navHeight_);
    const RGB bg = rgb(0x000000);
    const RGB fg = rgb(0xE0E0E0);
    s.clear(bg);
    IconPainter painters[3] = {icons::navBack, icons::navHome, icons::navRecents};
    for (int i = 0; i < 3; ++i) {
      const tinymd::Bounds zone = buttonBounds(i);
      if (i == pressed) {
        s.fillCircle(tinymd::toPx(zone.centerX()), tinymd::toPx(zone.centerY()),
                     tinymd::toPx(navHeight_ * 42 / 100), rgb(0x3C3C3C));
      }
      painters[i](s, zone, fg, 2);
    }
    display_->writeData(s, 0, static_cast<size_t>(height_ - navHeight_));
  }

  /// The navigation button at x (in the navigation bar).
  int buttonAt(int32_t x) const {
    if (width_ <= 0) return kNone;
    int b = static_cast<int>(x * 3 / width_);
    return b < 0 ? 0 : b > 2 ? 2 : b;
  }

  int32_t statusHeight() const { return statusHeight_; }
  int32_t navHeight() const { return navHeight_; }

 private:
  tinygpu::DisplayDriver<RGB>* display_ = nullptr;
  Theme theme_ = systemTheme(false);
  int32_t width_ = 0, height_ = 0, statusHeight_ = 0, navHeight_ = 0;
  std::unique_ptr<tinygpu::Surface<RGB>> status_, nav_;

  RGB statusBackground() const { return tinymd::blend(theme_.colors.primary, rgb(0x000000), 0.35f); }

  tinymd::Bounds buttonBounds(int i) const {
    const int32_t zoneW = width_ / 3;
    const int32_t size = navHeight_ < zoneW ? navHeight_ : zoneW;
    return tinymd::Bounds(i * zoneW + (zoneW - size) / 2, (navHeight_ - size) / 2, size, size);
  }

  tinygpu::Surface<RGB>& surface(std::unique_ptr<tinygpu::Surface<RGB>>& s, int32_t h) {
    if (!s) {
      s.reset(new tinygpu::Surface<RGB>(static_cast<size_t>(width_), static_cast<size_t>(h), tinygpu::FontRGB565));
      s->begin();
    }
    return *s;
  }
};

}  // namespace tinyos
