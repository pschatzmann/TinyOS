#pragma once
#include <deque>
#include <string>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief The times after which the screen goes off and the device sleeps
 * (opened from Settings): a tap selects the time (AppContext::setSleepAfterMs(),
 * stored in the settings) and closes the list. The selected time is marked.
 */
class SleepTimeApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Sleep";

  /// The selectable times in seconds (0 = never).
  static const uint32_t* times(size_t& count) {
    static const uint32_t values[] = {15, 30, 60, 120, 300, 600, 1800, 0};
    count = sizeof(values) / sizeof(values[0]);
    return values;
  }

  /// "After 1 minute", "Never", ... for a time in ms.
  static std::string text(uint32_t ms) {
    const uint32_t s = ms / 1000;
    if (s == 0) return "Never";
    if (s < 60 || s % 60 != 0) return "After " + std::to_string(s) + " seconds";
    const uint32_t min = s / 60;
    return "After " + std::to_string(min) + (min == 1 ? " minute" : " minutes");
  }

  size_t rowCount() const { return rows_.size(); }
  /// Selects the time of the row (as a tap on it).
  void select(size_t row) {
    size_t count = 0;
    const uint32_t* values = times(count);
    if (row >= count) return;
    context().setSleepAfterMs(values[row] * 1000);
    context().finish();
  }

 protected:
  void build(const Intent&) override {
    const int32_t w = width();
    bar_ = AppStyle::appBar(w, kName, theme());
    screen().addFixedWidget(bar_);
    size_t count = 0;
    const uint32_t* values = times(count);
    const uint32_t current = context().sleepAfterMs();
    int32_t y = AppStyle::kBarHeight + AppStyle::kGap;
    for (size_t i = 0; i < count; ++i) {
      labels_.push_back(text(values[i] * 1000));
      rows_.emplace_back(AppStyle::card(w, y), labels_.back().c_str(), icons::clock);
      tinymd::ListItem<RGB>& row = rows_.back();
      AppStyle::styleCard(row, theme());
      row.setSelected(current == values[i] * 1000);
      row.onClick = [this, i]() { select(i); };
      screen().addWidget(row);
      y += AppStyle::kRowHeight;
    }
  }

 private:
  tinymd::AppBar<RGB> bar_;
  std::deque<std::string> labels_;           // deque: stable c_str() for the rows
  std::deque<tinymd::ListItem<RGB>> rows_;  // deque: stable addresses for the screen
};

}  // namespace tinyos
