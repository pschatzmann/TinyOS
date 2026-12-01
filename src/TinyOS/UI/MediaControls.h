#pragma once
/**
 * @file MediaControls.h
 * @brief The layout of the media player: the cover (or picture) area,
 * title, info line, progress, time and the buttons previous / play-pause /
 * stop / next.
 */
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include "TinyOS/FS/FileSystem.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/// Draws the "cover" of a player: a rounded square in the primary container
/// color with the icon, centered in r.
inline void drawCoverTile(tinygpu::ISurface<RGB>& target, const tinymd::Bounds& r, const Theme& theme,
                          IconPainter icon) {
  const int32_t size = r.w < r.h ? r.w : r.h;
  const tinymd::Bounds b(r.centerX() - size / 2, r.centerY() - size / 2, size, size);
  target.fillRoundRect(tinymd::toPx(b.x), tinymd::toPx(b.y), tinymd::toPx(b.w), tinymd::toPx(b.h), tinymd::toPx(b.w / 8),
                       theme.colors.primaryContainer);
  const int32_t inset = b.w / 4;
  if (icon != nullptr) {
    icon(target, tinymd::Bounds(b.x + inset, b.y + inset, b.w - 2 * inset, b.h - 2 * inset),
         theme.colors.onPrimaryContainer, 3);
  }
}

/// The cover of the music player: the tile with an icon.
class CoverWidget : public tinymd::Widget<RGB> {
 public:
  IconPainter icon = icons::music;
  void draw(tinygpu::ISurface<RGB>& target) override { drawCoverTile(target, bounds, theme(), icon); }
};

/**
 * @brief The controls of a player below its cover. The callbacks are called
 * from the widget callbacks.
 */
class MediaControls {
 public:
  std::function<void()> onPrevious, onPlayPause, onStop, onNext;

  /// Short screens (e.g. 240 x 260 or a landscape panel) get the compact
  /// layout: no info line of its own (it follows the time) and less space.
  static bool isCompact(int32_t height) { return height < 360; }

  /// Height of the controls below the cover (title to the buttons).
  static int32_t controlsHeight(int32_t height) { return isCompact(height) ? 24 + 10 + 22 + 56 : 24 + 26 + 10 + 22 + 60; }

  /// Height of the cover area: what is left above the controls; 0 if there
  /// is no room for a cover.
  static int32_t coverHeight(int32_t width, int32_t height, bool wide = false) {
    int32_t size = height - AppStyle::kBarHeight - AppStyle::kGap - 10 - controlsHeight(height);
    if (!wide && size > width - 120) size = width - 120;
    if (!wide && size > height / 3 && !isCompact(height)) size = height / 3;
    if (size < 40) size = 0;
    return size;
  }

  /// The cover area below the app bar: square (music) or over the width (video).
  static tinymd::Bounds coverArea(int32_t width, int32_t height, bool wide) {
    const int32_t size = coverHeight(width, height, wide);
    const int32_t y = AppStyle::kBarHeight + AppStyle::kGap;
    if (wide) return tinymd::Bounds(AppStyle::kMargin, y, width - 2 * AppStyle::kMargin, size);
    return tinymd::Bounds((width - size) / 2, y, size, size);
  }

  /// Adds the widgets to the screen below the cover area.
  /// wide: the cover area is over the width (video), as given to coverArea().
  void build(tinymd::Screen<RGB>& screen, const Theme& theme, int32_t width, int32_t height, bool wide = false) {
    theme_ = theme;
    width_ = width;
    compact_ = isCompact(height);
    const tinymd::Bounds cover = coverArea(width, height, wide);
    int32_t y = (cover.h > 0 ? cover.bottom() : AppStyle::kBarHeight + AppStyle::kGap) + 10;
    title_ = tinymd::Label<RGB>(tinymd::Bounds(16, y, width - 32, 22), "", tinymd::TypographyRole::kTitle);
    title_.setAlign(tinymd::TextAlign::kCenter);
    screen.addWidget(title_);
    y += 24;
    info_ = tinymd::Label<RGB>(tinymd::Bounds(16, y, width - 32, 18), "", tinymd::TypographyRole::kBody);
    info_.setAlign(tinymd::TextAlign::kCenter);
    info_.setVariantColor(true);
    info_.visible = !compact_;  // compact: after the time
    screen.addWidget(info_);
    if (!compact_) y += 26;
    progress_ = tinymd::LinearProgressIndicator<RGB>(tinymd::Bounds(24, y, width - 48, 6));
    screen.addWidget(progress_);
    y += 10;
    time_ = tinymd::Label<RGB>(tinymd::Bounds(24, y, width - 48, 18), "", tinymd::TypographyRole::kLabel);
    screen.addWidget(time_);
    y += 22;

    const int32_t b = compact_ ? 44 : 48, gap = 12, total = 4 * b + 3 * gap;
    int32_t x = (width - total) / 2;
    tinymd::IconButton<RGB>* buttons[4] = {&prev_, &playPause_, &stop_, &next_};
    IconPainter painters[4] = {icons::skipPrevious, icons::play, icons::stop, icons::skipNext};
    for (int i = 0; i < 4; ++i) {
      *buttons[i] = tinymd::IconButton<RGB>(tinymd::Bounds(x, y, b, b), painters[i]);
      buttons[i]->setVariant(i == 1 ? tinymd::IconButtonVariant::kFilled : tinymd::IconButtonVariant::kTonal);
      screen.addWidget(*buttons[i]);
      x += b + gap;
    }
    prev_.onClick = [this]() { call(onPrevious); };
    playPause_.onClick = [this]() { call(onPlayPause); };
    stop_.onClick = [this]() { call(onStop); };
    next_.onClick = [this]() { call(onNext); };
  }

  /// Shows or hides all controls (e.g. for a video shown full screen).
  void setVisible(bool visible) {
    title_.visible = progress_.visible = time_.visible = visible;
    info_.visible = visible && !compact_;
    prev_.visible = playPause_.visible = stop_.visible = next_.visible = visible;
  }

  /// Texts that are too wide end with "...".
  void setTitle(const std::string& text) {
    title_.setText(ellipsize(*theme_.typography.title, text, width_ - 32).c_str());
  }
  void setInfo(const std::string& text) {
    info_.setText(ellipsize(*theme_.typography.body, text, width_ - 32).c_str());
    info_text_ = text;
    updateTime();
  }
  void setProgress(float value) { progress_.setValue(value); }
  void setTime(const std::string& text) {
    time_text_ = text;
    updateTime();
  }
  void setPlaying(bool playing) { playPause_.setIcon(playing ? icons::pause : icons::play); }

  /// The files of the folder with one of the extensions, sorted.
  static std::vector<std::string> filesOfFolder(FileSystem* fs, const std::string& dir, const char* extensions) {
    std::vector<std::string> result;
    if (fs == nullptr) return result;
    for (const FileInfo& e : fs->listSorted(dir)) {
      if (!e.isDirectory && path::matchesExtension(e.name, extensions)) result.push_back(path::join(dir, e.name));
    }
    return result;
  }

 private:
  Theme theme_;
  int32_t width_ = 0;
  tinymd::Label<RGB> title_, info_, time_;
  tinymd::LinearProgressIndicator<RGB> progress_;
  tinymd::IconButton<RGB> prev_, playPause_, stop_, next_;
  std::string time_text_, info_text_;
  bool compact_ = false;

  /// The time; in the compact layout followed by the info.
  void updateTime() {
    std::string text = time_text_;
    if (compact_ && !info_text_.empty()) text += (text.empty() ? "" : "   ") + info_text_;
    time_.setText(ellipsize(*theme_.typography.label, text, width_ - 48).c_str());
  }

  static void call(const std::function<void()>& f) {
    if (f) f();
  }
};

}  // namespace tinyos
