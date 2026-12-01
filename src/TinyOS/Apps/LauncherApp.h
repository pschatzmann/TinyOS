#pragma once
#include <stdlib.h>

#include <algorithm>
#include <deque>
#include <string>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/Core/Clock.h"
#include "TinyOS/UI/SystemTheme.h"

namespace tinyos {

/// Text with a 1 pixel shadow, for text on the wallpaper.
inline void drawShadowText(tinygpu::ISurface<RGB>& target, tinygpu::IFont<RGB>& font, int32_t x, int32_t y,
                           const char* text, RGB color) {
  font.drawText(target, static_cast<int16_t>(x + 1), static_cast<int16_t>(y + 1), text, rgb(0x000000),
                rgb(0x000000), false);
  font.drawText(target, static_cast<int16_t>(x), static_cast<int16_t>(y), text, color, color, false);
}

/// Vertical color gradient that fills its bounds.
class WallpaperWidget : public tinymd::Widget<RGB> {
 public:
  void setColors(RGB top, RGB bottom) {
    top_ = top;
    bottom_ = bottom;
  }
  void draw(tinygpu::ISurface<RGB>& target) override {
    const int32_t h = bounds.h > 0 ? bounds.h : 1;
    for (int32_t y = 0; y < h; ++y) {
      const int32_t ty = bounds.y + y;
      if (ty < 0 || ty >= static_cast<int32_t>(target.height())) continue;
      target.fillRect(tinymd::toPx(bounds.x), tinymd::toPx(ty), tinymd::toPx(bounds.w), 1,
                      tinymd::blend(top_, bottom_, static_cast<float>(y) / h));
    }
  }

 private:
  RGB top_, bottom_;
};

/// The big clock of the home screen: time and date.
class ClockWidget : public tinymd::Widget<RGB> {
 public:
  void setTime(const ClockTime& t) {
    time_ = formatTime(t);
    date_ = formatDate(t);
  }
  void draw(tinygpu::ISurface<RGB>& target) override {
    tinygpu::IFont<RGB>& big = SystemFonts::large();
    tinygpu::IFont<RGB>& small = SystemFonts::body();
    const RGB white = rgb(0xFFFFFF);
    int32_t y = bounds.y + 12;
    drawShadowText(target, big, bounds.centerX() - textWidth(big, time_.c_str()) / 2, y, time_.c_str(), white);
    y += textHeight(big) + 4;
    if (!date_.empty()) {
      drawShadowText(target, small, bounds.centerX() - textWidth(small, date_.c_str()) / 2, y, date_.c_str(), white);
    }
  }

 private:
  std::string time_, date_;
};

/// An app on the home screen: a colored tile with the icon and the name below.
class AppIconWidget : public tinymd::Widget<RGB> {
 public:
  static constexpr int32_t kLabelGap = 6;

  std::function<void()> onClick;

  void setApp(const AppInfo* info) { info_ = info; }
  void setTileSize(int32_t size) { tile_ = size; }

  void draw(tinygpu::ISurface<RGB>& target) override {
    if (info_ == nullptr) return;
    const int32_t x = bounds.centerX() - tile_ / 2;
    const int32_t y = bounds.y + 4;
    const RGB color = pressed_ ? tinymd::blend(info_->color, rgb(0x000000), 0.3f) : info_->color;
    target.fillRoundRect(tinymd::toPx(x), tinymd::toPx(y), tinymd::toPx(tile_), tinymd::toPx(tile_),
                         tinymd::toPx(tile_ / 4), color);
    if (info_->icon != nullptr) {
      const int32_t inset = tile_ / 5;
      info_->icon(target, tinymd::Bounds(x + inset, y + inset, tile_ - 2 * inset, tile_ - 2 * inset), rgb(0xFFFFFF),
                  2);
    }
    tinygpu::IFont<RGB>& font = SystemFonts::small();
    const std::string label = ellipsize(font, info_->name, bounds.w - 4);
    drawShadowText(target, font, bounds.centerX() - textWidth(font, label.c_str()) / 2, y + tile_ + kLabelGap,
                   label.c_str(), rgb(0xFFFFFF));
  }

  bool onGesture(const tinygpu::GestureEvent& event) override {
    if (event.type == tinygpu::GestureType::kTap) {
      if (onClick) onClick();
      return true;
    }
    return false;
  }

  /// Highlights the tile (used while the app is started).
  void setPressed(bool pressed) { pressed_ = pressed; }

 private:
  const AppInfo* info_ = nullptr;
  int32_t tile_ = 48;
  bool pressed_ = false;
};

/**
 * @brief The home screen: a wallpaper with a clock and a grid of the apps
 * that are registered (and not hidden). A tap starts the app.
 */
class LauncherApp : public ScreenApplication {
 public:
  bool onBack() override { return true; }  // nothing to go back to

  /// Keeps the scroll position: the OS gives it back when home is shown again.
  void saveState(Intent& intent) override { intent.data = std::to_string(screen().scrollOffset()); }

  /// The scroll position of the app grid (0 = top).
  int32_t scrollOffset() { return screen().scrollOffset(); }
  void setScrollOffset(int32_t offset) { screen().setScrollOffset(offset); }

 protected:
  void build(const Intent& intent) override {
    const bool dark = context().isDarkMode();
    const RGB primary = theme().colors.primary;
    wallpaper_.setColors(tinymd::blend(primary, rgb(0x000000), dark ? 0.55f : 0.1f),
                         tinymd::blend(primary, rgb(0x000000), dark ? 0.95f : 0.8f));
    screen().addWidget(wallpaper_);

    clock_.bounds = tinymd::Bounds(0, 0, width(), kClockHeight);
    updateClock();
    screen().addWidget(clock_);

    const std::vector<const AppInfo*> apps = context().registry().launcherApps();
    int32_t columns = width() / 76;
    if (columns < 3) columns = 3;
    if (columns > 6) columns = 6;
    const int32_t cellW = width() / columns;
    int32_t tile = cellW - 24;
    if (tile > 56) tile = 56;
    if (tile < 32) tile = 32;
    const int32_t cellH = tile + AppIconWidget::kLabelGap + textHeight(SystemFonts::small()) + 18;
    const int32_t top = kClockHeight + 8;
    for (size_t i = 0; i < apps.size(); ++i) {
      const int32_t col = static_cast<int32_t>(i) % columns;
      const int32_t row = static_cast<int32_t>(i) / columns;
      icons_.emplace_back();
      AppIconWidget& icon = icons_.back();
      icon.bounds = tinymd::Bounds(col * cellW, top + row * cellH, cellW, cellH);
      icon.setApp(apps[i]);
      icon.setTileSize(tile);
      const std::string name = apps[i]->name;
      icon.onClick = [this, &icon, name]() {
        icon.setPressed(true);
        context().launch(name);
      };
      screen().addWidget(icon);
    }
    const int32_t rows = (static_cast<int32_t>(apps.size()) + columns - 1) / columns;
    const int32_t content = top + rows * cellH + 8;
    wallpaper_.bounds = tinymd::Bounds(0, 0, width(), content > height() ? content : height());
    // back where it was left (drawing clamps it, e.g. after an app was removed)
    const int32_t offset = atoi(intent.data.c_str());
    if (offset > 0 && content > height()) screen().setScrollOffset(std::min(offset, content - height()));
  }

  bool tick(uint32_t) override { return updateClock(); }

 private:
  static constexpr int32_t kClockHeight = 84;
  WallpaperWidget wallpaper_;
  ClockWidget clock_;
  std::deque<AppIconWidget> icons_;  // deque: stable addresses for the screen
  int minute_ = -1;

  bool updateClock() {
    ClockTime t;
    context().now(t);
    if (t.minute == minute_) return false;
    minute_ = t.minute;
    clock_.setTime(t);
    return true;
  }
};

}  // namespace tinyos
