#pragma once
#include <string>
#include <vector>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/SystemInfo.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief About (opened from the menu of Settings): TinyOS and its version,
 * and the system information (uptime, memory, storage, CPU, display, loop
 * rate and apps), updated every second.
 */
class AboutApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "About";

  /// The system information as shown (e.g. for tests).
  const std::vector<SystemInfo::Line>& info() const { return lines_; }

 protected:
  void build(const Intent&) override {
    const int32_t w = width();
    bar_ = AppStyle::appBar(w, kName, theme());
    screen().addFixedWidget(bar_);

    int32_t y = AppStyle::kBarHeight + AppStyle::kGap + 4;
    title_ = tinymd::Label<RGB>(tinymd::Bounds(AppStyle::kMargin + 4, y, w - 32, 28), "TinyOS " TINYOS_VERSION,
                                tinymd::TypographyRole::kHeadline);
    screen().addWidget(title_);
    y += 32;
    subtitle_ = tinymd::Label<RGB>(tinymd::Bounds(AppStyle::kMargin + 4, y, w - 32, 20),
                                   "A small app system for microcontrollers", tinymd::TypographyRole::kLabel);
    subtitle_.setVariantColor(true);
    screen().addWidget(subtitle_);
    y += 36;

    // the system information: a card with a row per value
    systemTitle_ = tinymd::Label<RGB>(tinymd::Bounds(AppStyle::kMargin + 4, y, w - 32, 22), "System",
                                      tinymd::TypographyRole::kTitle);
    screen().addWidget(systemTitle_);
    y += 28;
    lines_ = SystemInfo::lines(context());
    const int32_t rows = static_cast<int32_t>(lines_.size() < kMaxInfo ? lines_.size() : kMaxInfo);
    panel_.bounds = AppStyle::card(w, y, 12 + rows * kInfoRow);
    panel_.color = theme().colors.surface;
    screen().addWidget(panel_);
    y += 6;
    const int32_t nameW = 84;
    for (int32_t i = 0; i < rows; ++i) {
      const int32_t x = AppStyle::kMargin + 12;
      names_[i] = tinymd::Label<RGB>(tinymd::Bounds(x, y, nameW, 20), "", tinymd::TypographyRole::kLabel);
      names_[i].setVariantColor(true);
      values_[i] = tinymd::Label<RGB>(tinymd::Bounds(x + nameW, y, w - 2 * AppStyle::kMargin - 24 - nameW, 20), "",
                                      tinymd::TypographyRole::kLabel);
      screen().addWidget(names_[i]);
      screen().addWidget(values_[i]);
      y += kInfoRow;
    }
    refresh();
  }

  bool tick(uint32_t nowMs) override {
    if (nowMs - lastMs_ < 1000) return false;
    lastMs_ = nowMs;
    refresh();
    return true;
  }

 private:
  static constexpr size_t kMaxInfo = 12;
  static constexpr int32_t kInfoRow = 22;

  /// A filled rectangle (the card behind the system information).
  struct Panel : public tinymd::Widget<RGB> {
    RGB color;
    void draw(tinygpu::ISurface<RGB>& target) override {
      target.fillRect(tinymd::toPx(bounds.x), tinymd::toPx(bounds.y), tinymd::toPx(bounds.w), tinymd::toPx(bounds.h),
                      color);
    }
  };

  tinymd::AppBar<RGB> bar_;
  tinymd::Label<RGB> title_, subtitle_, systemTitle_;
  Panel panel_;
  tinymd::Label<RGB> names_[kMaxInfo], values_[kMaxInfo];
  std::vector<SystemInfo::Line> lines_;
  uint32_t lastMs_ = 0;

  void refresh() {
    lines_ = SystemInfo::lines(context());
    for (size_t i = 0; i < kMaxInfo; ++i) {
      const bool has = i < lines_.size();
      names_[i].setText(has ? lines_[i].first.c_str() : "");
      values_[i].setText(has ? lines_[i].second.c_str() : "");
    }
  }
};

}  // namespace tinyos
