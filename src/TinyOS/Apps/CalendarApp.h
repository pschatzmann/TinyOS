#pragma once
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <deque>
#include <string>
#include <vector>

#include "TinyOS/Core/JsonText.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/Settings.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/// A day of the (Gregorian) calendar.
struct Date {
  int year = 2026;
  int month = 1;  ///< 1..12
  int day = 1;    ///< 1..31

  static bool isLeapYear(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
  static int daysInMonth(int y, int m) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && isLeapYear(y) ? 29 : days[(m - 1) % 12];
  }
  /// 0 = Monday .. 6 = Sunday (Sakamoto's method).
  int weekday() const {
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = year;
    if (month < 3) y -= 1;
    const int sunday0 = (y + y / 4 - y / 100 + y / 400 + t[month - 1] + day) % 7;
    return (sunday0 + 6) % 7;
  }
  /// The first day of the month that is `delta` months away.
  Date addMonths(int delta) const {
    int index = year * 12 + (month - 1) + delta;
    Date d;
    d.year = index / 12;
    d.month = index % 12 + 1;
    d.day = 1;
    return d;
  }
  /// "2026-11-30"
  std::string iso() const {
    char buf[16];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
    return buf;
  }
  /// Reads "2026-11-30". False if it is not a valid date.
  static bool parse(const std::string& s, Date& out) {
    int y = 0, m = 0, d = 0;
    if (sscanf(s.c_str(), "%d-%d-%d", &y, &m, &d) != 3) return false;
    if (m < 1 || m > 12 || d < 1 || d > daysInMonth(y, m)) return false;
    out.year = y;
    out.month = m;
    out.day = d;
    return true;
  }
  /// "Mon, 30 Nov 2026"
  std::string text() const {
    static const char* days[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    char buf[32];
    snprintf(buf, sizeof(buf), "%s, %d %s %d", days[weekday()], day, monthName(month, true), year);
    return buf;
  }
  static const char* monthName(int m, bool shortName = false) {
    static const char* names[] = {"January", "February", "March",     "April",   "May",      "June",
                                  "July",    "August",   "September", "October", "November", "December"};
    static const char* shortNames[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    return (shortName ? shortNames : names)[(m - 1) % 12];
  }
  bool operator==(const Date& o) const { return year == o.year && month == o.month && day == o.day; }
  bool operator!=(const Date& o) const { return !(*this == o); }
  bool sameMonth(const Date& o) const { return year == o.year && month == o.month; }

  /// Today from the clock; without a date (no NTP / RTC): the build date.
  static Date today(const ClockTime& t) {
    Date d;
    if (t.hasDate) {
      d.year = t.year;
      d.month = t.month + 1;
      d.day = t.day;
      return d;
    }
    // __DATE__: "Nov 30 2026"
    char mon[4] = {0};
    int day = 1, year = 2026;
    if (sscanf(__DATE__, "%3s %d %d", mon, &day, &year) == 3) {
      for (int m = 1; m <= 12; ++m)
        if (strcmp(mon, monthName(m, true)) == 0) d.month = m;
      d.day = day;
      d.year = year;
    }
    return d;
  }
};

/**
 * @brief The events of the calendar, stored as a JSON file with TinyJSON:
 *
 *   {"events": [{"date": "2026-11-30", "time": "09:30", "title": "Dentist"}]}
 */
class Agenda {
 public:
  struct Event {
    std::string date;   ///< "2026-11-30"
    std::string time;   ///< "09:30" or "" (all day)
    std::string title;
  };

  static constexpr size_t kMaxBytes = 64 * 1024;

  bool begin(FileSystem* fs, const std::string& path = "/.tinyos/calendar.json") {
    fs_ = fs;
    path_ = path;
    return load();
  }

  bool load() {
    events_.clear();
    std::string json;
    if (fs_ == nullptr || !fs_->readText(path_, json, kMaxBytes)) return false;
    return parse(json);
  }

  /// Reads the events (the fields of an event: date, time, title).
  bool parse(const std::string& json) {
    events_.clear();
    Event current;
    // the strings in chunks: a title may be longer than TinyJSON's value buffer
    auto onDate = jsonText([&current](const std::string& s) {
      current = Event();
      current.date = s;
      return true;
    });
    auto onTime = jsonText([&current](const std::string& s) {
      current.time = s;
      return true;
    });
    auto onTitle = jsonText([this, &current](const std::string& s) {
      current.title = s;
      Date d;
      if (Date::parse(current.date, d)) events_.push_back(current);
      return true;
    });
    TinyJSON::Reader reader;
    reader.onString("events[].date", onDate);
    reader.onString("events[].time", onTime);
    reader.onString("events[].title", onTitle);
    const bool ok = reader.parse(json.data(), json.size()).error == TinyJSON::Error::None;
    sort();
    return ok;
  }

  bool save() {
    if (fs_ == nullptr) return false;
    const std::string folder = path::parent(path_);
    if (folder != "/" && !fs_->isDirectory(folder)) fs_->makeDirectory(folder);
    return fs_->writeText(path_, toJson());
  }

  std::string toJson() const {
    struct StringSink : public TinyJSON::Sink {
      std::string text;
      TinyJSON::Error write(const char* data, size_t length) override {
        text.append(data, length);
        return TinyJSON::Error::None;
      }
    } sink;
    TinyJSON::Writer writer(sink);
    writer.beginObject();
    writer.beginArray("events");
    for (const Event& e : events_) {
      writer.beginObject();
      writer.write("date", e.date.c_str());
      writer.write("time", e.time.c_str());
      writer.write("title", e.title.c_str());
      writer.endObject();
    }
    writer.endArray();
    writer.endObject();
    return sink.text;
  }

  /// Adds an event (saved at once). False if the date is not valid.
  bool add(const Date& date, const std::string& time, const std::string& title) {
    events_.push_back(Event{date.iso(), time, title});
    sort();
    return save();
  }

  /// Removes the event (saved at once).
  void remove(const Event& event) {
    for (auto it = events_.begin(); it != events_.end(); ++it) {
      if (it->date == event.date && it->time == event.time && it->title == event.title) {
        events_.erase(it);
        save();
        return;
      }
    }
  }

  /// The events of a day, sorted by time (all-day events first).
  std::vector<Event> on(const Date& date) const {
    std::vector<Event> result;
    const std::string key = date.iso();
    for (const Event& e : events_)
      if (e.date == key) result.push_back(e);
    return result;
  }

  bool hasEvents(const Date& date) const {
    const std::string key = date.iso();
    for (const Event& e : events_)
      if (e.date == key) return true;
    return false;
  }

  const std::vector<Event>& events() const { return events_; }
  size_t size() const { return events_.size(); }

  /// "9:5" / "09:05" -> "09:05"; "" stays ""; false if it is not a time.
  static bool normalizeTime(const std::string& input, std::string& out) {
    std::string s = input;
    s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
    if (s.empty()) {
      out.clear();
      return true;
    }
    int h = -1, m = -1;
    char extra = 0;
    if (sscanf(s.c_str(), "%d:%d%c", &h, &m, &extra) != 2 && sscanf(s.c_str(), "%d.%d%c", &h, &m, &extra) != 2) {
      return false;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59) return false;
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", h, m);
    out = buf;
    return true;
  }

 private:
  FileSystem* fs_ = nullptr;
  std::string path_ = "/.tinyos/calendar.json";
  std::vector<Event> events_;

  void sort() {
    std::stable_sort(events_.begin(), events_.end(), [](const Event& a, const Event& b) {
      if (a.date != b.date) return a.date < b.date;
      return a.time < b.time;
    });
  }
};

/// The days of a month: weekday names and a 7 x 6 grid; reports the tapped
/// day (onSelect) and swipes (onSwipe of the GestureArea: to the next or the
/// previous month).
class MonthWidget : public tinymd::GestureArea<RGB> {
 public:
  std::function<void(const Date&)> onSelect;
  Date month;     ///< the shown month (day ignored)
  Date selected;  ///< the selected day
  Date today;
  const Agenda* agenda = nullptr;

  static constexpr int32_t kHeaderHeight = 18;

  int32_t cellHeight() const { return (bounds.h - kHeaderHeight) / 6; }

  void draw(tinygpu::ISurface<RGB>& target) override {
    const Theme& t = theme();
    target.fillRect(tinymd::toPx(bounds.x), tinymd::toPx(bounds.y), tinymd::toPx(bounds.w), tinymd::toPx(bounds.h),
                    t.colors.surface);
    tinygpu::IFont<RGB>& small = SystemFonts::tiny();
    const int32_t cw = bounds.w / 7, ch = cellHeight();
    // small cells (short screens) get the smaller font
    tinygpu::IFont<RGB>& font = ch < 22 ? SystemFonts::small() : SystemFonts::body();
    static const char* names[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"};
    for (int c = 0; c < 7; ++c) {
      const int32_t x = bounds.x + c * cw + (cw - textWidth(small, names[c])) / 2;
      small.drawText(target, static_cast<int16_t>(x), static_cast<int16_t>(bounds.y + 4), names[c],
                     t.colors.onSurfaceVariant, t.colors.surface, false);
    }
    const int first = Date{month.year, month.month, 1}.weekday();
    const int days = Date::daysInMonth(month.year, month.month);
    for (int d = 1; d <= days; ++d) {
      const int cell = first + d - 1;
      const int32_t cx = bounds.x + (cell % 7) * cw + cw / 2;
      const int32_t cy = bounds.y + kHeaderHeight + (cell / 7) * ch + ch / 2;
      const Date date{month.year, month.month, d};
      // at least around the number (small cells: the circle may reach into the next row)
      const int32_t r = std::max<int32_t>(std::min(cw, ch) / 2 - 2, textHeight(font) / 2 + 2);
      RGB color = t.colors.onSurface;
      RGB bg = t.colors.surface;
      if (date == selected) {
        bg = t.colors.primaryContainer;
        color = t.colors.onPrimaryContainer;
        target.fillCircle(tinymd::toPx(cx), tinymd::toPx(cy), tinymd::toPx(r), bg);
      }
      if (date == today) {
        bg = t.colors.primary;
        color = t.colors.onPrimary;
        target.fillCircle(tinymd::toPx(cx), tinymd::toPx(cy), tinymd::toPx(r - (date == selected && r > 12 ? 3 : 0)), bg);
      }
      // large enough for any int (sign + 10 digits + terminator)
      char buf[12];
      snprintf(buf, sizeof(buf), "%d", d);
      font.drawText(target, static_cast<int16_t>(cx - textWidth(font, buf) / 2),
                    static_cast<int16_t>(cy - textHeight(font) / 2), buf, color, bg, false);
      if (agenda != nullptr && agenda->hasEvents(date)) {
        const RGB dot = date == today ? t.colors.onPrimary : t.colors.primary;
        target.fillCircle(tinymd::toPx(cx), tinymd::toPx(cy + r - 3), 2, dot);
      }
    }
  }

 protected:
  /// The day of the tapped cell.
  bool tap(const tinygpu::Point& p) override {
    const int32_t cw = bounds.w / 7, ch = cellHeight();
    const int32_t col = (p.x - bounds.x) / cw;
    const int32_t row = (p.y - bounds.y - kHeaderHeight) / ch;
    if (col < 0 || col > 6 || row < 0 || row > 5 || p.y < bounds.y + kHeaderHeight) return true;
    const int d = row * 7 + col - Date{month.year, month.month, 1}.weekday() + 1;
    if (d >= 1 && d <= Date::daysInMonth(month.year, month.month) && onSelect) onSelect(Date{month.year, month.month, d});
    return true;
  }
};

/**
 * @brief Calendar and agenda: a month with today and the days with events
 * marked, and the events of the selected day below it.
 *
 * - Tap a day to see its events; swipe the month or use the arrows to change it.
 * - + adds an event to the selected day: a title and an optional time ("9:30").
 * - Long press an event to delete it. The menu has Today and Exit.
 *
 * The events are kept in /.tinyos/calendar.json (Agenda, TinyJSON). Today
 * comes from the clock of the system (see TinyOS::clock); without a date
 * (no NTP or RTC) the date of the build is used.
 */
class CalendarApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Calendar";

  static AppInfo& install(TinyOS& os, const char* name = kName) {
    return os.registerApp<CalendarApp>(name, icons::calendar).setColor(0xF4511E);
  }

  bool onBack() override {
    if (screen().isDialogPresented()) {
      screen().dismissDialog();
      return true;
    }
    if (adding_) {
      endAdding();
      return true;
    }
    return false;
  }

  void saveState(Intent& intent) override { intent = Intent(kActionMain, "", selected_.iso()); }

  Agenda& agenda() { return agenda_; }
  const Date& selected() const { return selected_; }
  const Date& shownMonth() const { return month_.month; }
  bool isAdding() const { return adding_; }

  /// Shows the day (and its month).
  void select(const Date& date) {
    selected_ = date;
    month_.month = Date{date.year, date.month, 1};
    month_.selected = date;
    rebuild_ = true;
  }

  /// Changes the shown month by delta (the selection moves to its first day,
  /// or to today in the month of today).
  void changeMonth(int delta) {
    Date first = month_.month.addMonths(delta);
    select(first.sameMonth(today_) ? today_ : first);
  }

  /// Adds an event to the selected day. False if the title is empty or the time
  /// is not valid.
  bool add(const std::string& title, const std::string& time) {
    std::string t = title;
    while (!t.empty() && t.front() == ' ') t.erase(t.begin());
    while (!t.empty() && t.back() == ' ') t.pop_back();
    std::string normalized;
    if (t.empty() || !Agenda::normalizeTime(time, normalized)) return false;
    agenda_.add(selected_, normalized, t);
    rebuild_ = true;
    return true;
  }

 protected:
  void build(const Intent& intent) override {
    const int32_t w = width(), h = height();
    agenda_.begin(fileSystem());
    ClockTime now;
    context().now(now);
    today_ = Date::today(now);
    Date start = today_;
    if (!intent.data.empty()) Date::parse(intent.data, start);

    bar_ = AppStyle::appBar(w, kName, theme());
    menuButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawMenu<RGB>);
    menuButton_.onClick = [this]() {
      keyboard_.hide();
      screen().presentDialog(menu_);
    };
    bar_.trailing = &menuButton_;
    cancelButton_ = tinymd::IconButton<RGB>(bar_.leadingRect(), tinymd::drawClose<RGB>);
    cancelButton_.onClick = [this]() { endAdding(); };
    confirmButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawCheckmark<RGB>);
    confirmButton_.onClick = [this]() { confirmAdd(); };
    buildMenu();

    compact_ = h < 360;
    // wide and short (landscape): the month left, the agenda right
    wide_ = compact_ && w >= h * 3 / 2 && w >= 400;
    const int32_t monthW = wide_ ? w / 2 : w;
    const bool tight = compact_ && !wide_;  // e.g. 240 x 260: small agenda rows
    rowH_ = tight ? 40 : AppStyle::kRowHeight;
    // the month: header with the arrows, then the grid
    int32_t y = AppStyle::kBarHeight;
    const int32_t headerH = compact_ ? 32 : 40;
    prev_ = tinymd::IconButton<RGB>(tinymd::Bounds(4, y + (headerH - 36) / 2, 36, 36), icons::arrowBack);
    prev_.onClick = [this]() { changeMonth(-1); };
    next_ = tinymd::IconButton<RGB>(tinymd::Bounds(monthW - 40, y + (headerH - 36) / 2, 36, 36),
                                    tinymd::drawChevronRight<RGB>);
    next_.onClick = [this]() { changeMonth(1); };
    monthLabel_ = tinymd::Label<RGB>(tinymd::Bounds(44, y + (headerH - 22) / 2, monthW - 88, 22), "",
                                     tinymd::TypographyRole::kTitle);
    monthLabel_.setAlign(tinymd::TextAlign::kCenter);
    y += headerH;
    // the grid leaves room for the day and its first events (one on short screens)
    const int32_t agendaH = wide_ ? 0 : 22 + (compact_ ? 1 : 2) * rowH_;
    int32_t cellH = (h - y - 4 - MonthWidget::kHeaderHeight - agendaH) / 6;
    if (cellH > 36) cellH = 36;
    if (cellH < 16) cellH = 16;
    month_.bounds = tinymd::Bounds(0, y, monthW, MonthWidget::kHeaderHeight + 6 * cellH);
    month_.today = today_;
    month_.agenda = &agenda_;
    month_.onSelect = [this](const Date& d) { select(d); };
    month_.onSwipe = [this](bool toNext) { changeMonth(toNext ? 1 : -1); };
    y += month_.bounds.h + 4;

    // the agenda of the selected day: below the month, or right of it
    agendaX_ = wide_ ? monthW : 0;
    agendaW_ = w - agendaX_;
    if (wide_) y = AppStyle::kBarHeight + 8;
    dayLabel_ = tinymd::Label<RGB>(tinymd::Bounds(agendaX_ + AppStyle::kMargin + 4, y, agendaW_ - 32, 20), "",
                                   tinymd::TypographyRole::kBody);
    y += 22;
    list_ = tinymd::Container<RGB>(tinymd::Bounds(agendaX_, y, agendaW_, h - y));
    list_.onLongPress = [this](int32_t px, int32_t py) { return onLongPress(px, py); };
    fab_ = tinymd::FloatingActionButton<RGB>(tinymd::Bounds(w - 72, h - 72, 56, 56), tinymd::drawPlus<RGB>);
    fab_.onClick = [this]() { startAdding(); };
    fab_.visible = !compact_;

    // the form for a new event
    const int32_t formY = AppStyle::kBarHeight + 8;
    formDate_ = tinymd::Label<RGB>(tinymd::Bounds(AppStyle::kMargin, formY, w - 2 * AppStyle::kMargin, 18), "",
                                   tinymd::TypographyRole::kLabel);
    formDate_.setVariantColor(true);
    titleField_ = tinymd::TextField<RGB>(
        tinymd::Bounds(AppStyle::kMargin, formY + 22, w - 2 * AppStyle::kMargin, 44), "Title");
    timeField_ = tinymd::TimeField<RGB>(tinymd::Bounds(AppStyle::kMargin, formY + 72, 140, 44), "Time (optional)",
                                        "e.g. 9:30");
    AppStyle::styleField(titleField_, theme());
    AppStyle::styleField(timeField_, theme());
    titleField_.onSubmit = [this]() { confirmAdd(); };
    timeField_.onSubmit = [this]() { confirmAdd(); };
    int32_t kbH = h * 2 / 5;
    if (kbH < 140) kbH = 140;
    if (kbH > 220) kbH = 220;
    keyboard_ = tinymd::Keyboard<RGB>(tinymd::Bounds(0, h - kbH, w, kbH));
    // the title: the keyboard; the time: the keypad with the valid digits
    keyboard_.manage(titleField_);
    auto showKeyboard = titleField_.onFocus;
    titleField_.onFocus = [this, showKeyboard]() {
      keypad_.hide();
      timeField_.blur();
      if (showKeyboard) showKeyboard();
    };
    keypad_ = tinymd::TimeKeypad<RGB>(tinymd::Bounds(0, h - kbH, w, kbH));
    keypad_.setTarget(timeField_);
    timeField_.onFocus = [this]() {
      keyboard_.hide();
      titleField_.blur();
      timeField_.focus();
      keypad_.visible = true;
      invalidate();
    };
    snackbar_ = tinymd::Snackbar<RGB>(tinymd::Bounds(8, h - 56, w - 16, 48));

    tinymd::Widget<RGB>* content[] = {&prev_, &next_, &monthLabel_, &month_, &dayLabel_, &list_,
                                      &formDate_, &titleField_, &timeField_};
    for (tinymd::Widget<RGB>* widget : content) screen().addWidget(*widget);
    screen().addFixedWidget(bar_);
    screen().addFixedWidget(fab_);
    screen().addFixedWidget(keyboard_);
    screen().addFixedWidget(keypad_);
    screen().addFixedWidget(snackbar_);
    showForm(false);
    select(start);
    fill();
  }

  bool tick(uint32_t) override {
    if (!rebuild_) return false;
    rebuild_ = false;
    fill();
    return true;
  }

 private:
  static constexpr int32_t kMenuItemHeight = 44;

  Agenda agenda_;
  Date today_, selected_;
  tinymd::AppBar<RGB> bar_;
  tinymd::IconButton<RGB> menuButton_, cancelButton_, confirmButton_, prev_, next_;
  tinymd::Menu<RGB> menu_;
  tinymd::ListItem<RGB> newItem_, todayItem_, exitItem_;
  bool compact_ = false;  // short screen: no floating + (New event is in the menu)
  bool wide_ = false;     // the agenda right of the month
  int32_t agendaX_ = 0, agendaW_ = 0;
  int32_t rowH_ = AppStyle::kRowHeight;  // height of an event row
  tinymd::Label<RGB> monthLabel_, dayLabel_, emptyLabel_, formDate_;
  MonthWidget month_;
  tinymd::Container<RGB> list_;
  std::deque<tinymd::ListItem<RGB>> rows_;
  std::deque<std::string> rowTexts_;  // the texts of rows_
  std::vector<Agenda::Event> shown_;
  tinymd::FloatingActionButton<RGB> fab_;
  tinymd::TextField<RGB> titleField_;
  tinymd::TimeField<RGB> timeField_;  // digits only, with its keypad
  tinymd::TimeKeypad<RGB> keypad_;
  tinymd::Keyboard<RGB> keyboard_;
  tinymd::Snackbar<RGB> snackbar_;
  tinymd::Dialog<RGB> dialog_;
  tinymd::Button<RGB> dialogNo_, dialogYes_;
  std::string monthText_, dayText_, formText_, dialogText_;
  bool adding_ = false;
  bool rebuild_ = false;

  void buildMenu() {
    const int32_t menuW = 160;
    const int32_t itemH = AppStyle::menuItemHeight(height(), 3);
    menu_ = tinymd::Menu<RGB>(tinymd::Bounds(width() - menuW - 4, AppStyle::kBarHeight, menuW, 3 * itemH));
    menu_.onOutsideTap = [this]() { screen().dismissDialog(); };
    newItem_ = tinymd::ListItem<RGB>(menu_.itemRect(0, itemH), "New event", tinymd::drawPlus<RGB>);
    newItem_.onClick = [this]() {
      screen().dismissDialog();
      startAdding();
    };
    todayItem_ = tinymd::ListItem<RGB>(menu_.itemRect(1, itemH), "Today", icons::calendar);
    todayItem_.onClick = [this]() {
      screen().dismissDialog();
      select(today_);
    };
    exitItem_ = tinymd::ListItem<RGB>(menu_.itemRect(2, itemH), "Exit", tinymd::drawClose<RGB>);
    exitItem_.onClick = [this]() {
      screen().dismissDialog();
      context().finish();
    };
    menu_.addItem(newItem_);
    menu_.addItem(todayItem_);
    menu_.addItem(exitItem_);
  }

  /// The month header, the day and its events (only from tick() or build()).
  void fill() {
    monthText_ = std::string(Date::monthName(month_.month.month)) + " " + std::to_string(month_.month.year);
    monthLabel_.setText(monthText_.c_str());
    dayText_ = selected_.text();
    if (selected_ == today_) dayText_ += "  (today)";
    dayLabel_.setText(dayText_.c_str());

    list_.clearChildren();
    rows_.clear();
    shown_ = agenda_.on(selected_);
    int32_t y = list_.bounds.y;
    if (shown_.empty()) {
      emptyLabel_ = tinymd::Label<RGB>(tinymd::Bounds(agendaX_ + AppStyle::kMargin + 4, y + 8, agendaW_ - 32, 20),
                                       "No events: add one with +", tinymd::TypographyRole::kLabel);
      emptyLabel_.setVariantColor(true);
      list_.addChild(emptyLabel_);
    }
    rowTexts_.clear();
    for (const Agenda::Event& e : shown_) {
      tinymd::Bounds card = AppStyle::card(agendaW_, y, rowH_);
      card.x += agendaX_;
      // small rows: the time in front of the title instead of a second line
      const bool oneLine = rowH_ < AppStyle::kRowHeight;
      rowTexts_.push_back(oneLine ? (e.time.empty() ? "All day" : e.time) + "  " + e.title : e.title);
      rows_.emplace_back(card, rowTexts_.back().c_str(), icons::clock);
      AppStyle::styleCard(rows_.back(), theme());
      if (!oneLine) rows_.back().setSupportingText(e.time.empty() ? "All day" : e.time.c_str());
      list_.addChild(rows_.back());
      y += rowH_;
    }
    invalidate();
  }

  // ---- adding -------------------------------------------------------------------------

  void showForm(bool show) {
    formDate_.visible = titleField_.visible = timeField_.visible = show;
    prev_.visible = next_.visible = monthLabel_.visible = month_.visible = dayLabel_.visible = list_.visible = !show;
    fab_.visible = !show && !compact_;
    bar_.leading = show ? &cancelButton_ : nullptr;
    bar_.trailing = show ? &confirmButton_ : &menuButton_;
    bar_.setTitle(show ? "New event" : kName);
  }

  void startAdding() {
    adding_ = true;
    formText_ = selected_.text();
    formDate_.setText(formText_.c_str());
    titleField_.setText("");
    timeField_.clear();
    showForm(true);
    if (titleField_.onFocus) titleField_.onFocus();  // the keyboard for the title
    titleField_.focus();
    invalidate();
  }

  void endAdding() {
    adding_ = false;
    titleField_.blur();
    timeField_.blur();
    keyboard_.hide();
    keypad_.hide();
    showForm(false);
    invalidate();
  }

  void confirmAdd() {
    if (!timeField_.empty() && timeField_.normalized().empty()) {
      snackbar_.show("The time is not valid (e.g. 9:30)");
      return;
    }
    if (!add(titleField_.text(), timeField_.normalized())) {
      snackbar_.show("Enter a title");
      return;
    }
    endAdding();
  }

  // ---- deleting ---------------------------------------------------------------------

  bool onLongPress(int32_t x, int32_t y) {
    const int32_t index = (y + list_.scrollOffset() - list_.bounds.y) / rowH_;
    if (x < 0 || index < 0 || index >= static_cast<int32_t>(shown_.size())) return false;
    askToDelete(shown_[static_cast<size_t>(index)]);
    return true;
  }

  void askToDelete(const Agenda::Event& event) {
    const int32_t w = width() - 32, h = 150;
    const tinymd::Bounds card(16, (height() - h) / 2, w, h);
    dialogText_ = (event.time.empty() ? std::string() : event.time + "  ") + event.title;
    dialog_ = tinymd::Dialog<RGB>(card, "Delete event?", dialogText_.c_str());
    const int32_t by = card.bottom() - 48;
    dialogNo_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 200, by, 92, 36), "Cancel",
                                    tinymd::ButtonVariant::kText);
    dialogYes_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 100, by, 88, 36), "Delete");
    dialogNo_.onClick = [this]() { screen().dismissDialog(); };
    dialogYes_.onClick = [this, event]() {
      screen().dismissDialog();
      agenda_.remove(event);
      rebuild_ = true;
    };
    dialog_.addAction(dialogNo_);
    dialog_.addAction(dialogYes_);
    screen().presentDialog(dialog_);
  }
};

}  // namespace tinyos
