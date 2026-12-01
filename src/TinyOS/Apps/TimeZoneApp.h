#pragma once
#include <deque>
#include <string>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TimeZones.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief The list of the time zones (opened from Settings): a tap selects the
 * zone (AppContext::setTimeZone()) and closes the list. The selected zone is
 * marked and scrolled into view.
 */
class TimeZoneApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Time zone";

  /// The zones as shown (e.g. for tests).
  size_t rowCount() const { return rows_.size(); }
  /// Selects the zone of the row (as a tap on it).
  void select(size_t row) {
    size_t count = 0;
    const TimeZone* zones = timeZones(count);
    if (row >= count) return;
    context().setTimeZone(zones[row].name);
    context().finish();
  }

 protected:
  void build(const Intent&) override {
    const int32_t w = width();
    bar_ = AppStyle::appBar(w, kName, theme());
    screen().addFixedWidget(bar_);
    size_t count = 0;
    const TimeZone* zones = timeZones(count);
    const std::string current = context().timeZone();
    int32_t y = AppStyle::kBarHeight + AppStyle::kGap;
    int32_t currentY = -1;
    for (size_t i = 0; i < count; ++i) {
      rows_.emplace_back(AppStyle::card(w, y), zones[i].label, icons::clock);
      tinymd::ListItem<RGB>& row = rows_.back();
      AppStyle::styleCard(row, theme());
      row.setSupportingText(zones[i].name);
      const bool selected = current == zones[i].name;
      row.setSelected(selected);
      if (selected) currentY = y;
      row.onClick = [this, i]() { select(i); };
      screen().addWidget(row);
      y += AppStyle::kRowHeight;
    }
    // the selected zone in the middle of the list (drawing clamps the offset)
    if (currentY > 0) {
      const int32_t offset = currentY - (height() - AppStyle::kRowHeight) / 2;
      if (offset > 0) screen().setScrollOffset(offset);
    }
  }

 private:
  tinymd::AppBar<RGB> bar_;
  std::deque<tinymd::ListItem<RGB>> rows_;  // deque: stable addresses for the screen
};

}  // namespace tinyos
