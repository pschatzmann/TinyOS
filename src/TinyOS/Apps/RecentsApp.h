#pragma once
#include <deque>
#include <string>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/UI/SystemTheme.h"

namespace tinyos {

/**
 * @brief The list of recently used apps (the recents button). A tap switches
 * to the app with its saved state; "Clear all" empties the list.
 */
class RecentsApp : public ScreenApplication {
 protected:
  void build(const Intent&) override {
    bar_ = AppStyle::appBar(width(), "Recent apps", theme());
    screen().addFixedWidget(bar_);
    clear_ = tinymd::Button<RGB>(tinymd::Bounds(width() / 2 - 60, height() - 48, 120, 40), "Clear all",
                                 tinymd::ButtonVariant::kTonal);
    clear_.onClick = [this]() {
      context().clearRecents();
      rebuild_ = true;
    };
    screen().addFixedWidget(clear_);
    // the list scrolls above the button
    list_ = tinymd::Container<RGB>(tinymd::Bounds(0, kBarHeight, width(), height() - kBarHeight - kFooterHeight));
    screen().addWidget(list_);
    fill();
  }

  bool tick(uint32_t) override {
    if (!rebuild_) return false;
    rebuild_ = false;
    fill();
    return true;
  }

 private:
  static constexpr int32_t kBarHeight = AppStyle::kBarHeight;
  static constexpr int32_t kRowHeight = AppStyle::kRowHeight;
  static constexpr int32_t kFooterHeight = 56;
  tinymd::AppBar<RGB> bar_;
  tinymd::Container<RGB> list_;
  tinymd::Button<RGB> clear_;
  tinymd::Label<RGB> empty_;
  std::deque<tinymd::ListItem<RGB>> rows_;
  std::deque<std::string> subtitles_;
  bool rebuild_ = false;

  void fill() {
    list_.clearChildren();
    rows_.clear();
    subtitles_.clear();
    const std::vector<RecentEntry>& recents = context().recents();
    clear_.visible = !recents.empty();
    if (recents.empty()) {
      empty_ = tinymd::Label<RGB>(tinymd::Bounds(0, height() / 2 - 12, width(), 24), "No recent apps",
                                  tinymd::TypographyRole::kBody);
      empty_.setAlign(tinymd::TextAlign::kCenter);
      list_.addChild(empty_);
      return;
    }
    int32_t y = kBarHeight + AppStyle::kGap;
    for (const RecentEntry& entry : recents) {
      const AppInfo* info = context().registry().find(entry.app);
      if (info == nullptr) continue;
      rows_.emplace_back(AppStyle::card(width(), y), info->name.c_str(), info->icon);
      tinymd::ListItem<RGB>& row = rows_.back();
      AppStyle::styleCard(row, theme());
      subtitles_.push_back(entry.intent.path.empty() ? std::string() : path::fileName(entry.intent.path));
      if (!subtitles_.back().empty()) row.setSupportingText(subtitles_.back().c_str());
      const RecentEntry target = entry;
      row.onClick = [this, target]() { context().switchTo(target.app, target.intent); };
      list_.addChild(row);
      y += kRowHeight;
    }
  }
};

}  // namespace tinyos
