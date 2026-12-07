#pragma once
#include <algorithm>
#include <deque>
#include <string>
#include <vector>

#include "TinyOS/Core/AlarmClock.h"
#include "TinyOS/Core/Interruption.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/UI/MediaControls.h"

namespace tinyos {

/**
 * @brief The screen shown while an alarm or the timer rings (full screen):
 * the time, what rings, Stop and (for alarms) Snooze 10 min. Back stops too.
 * It closes itself when the ringing was stopped; the previous app is shown
 * again.
 */
class RingingApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Ringing";

  bool keepAwake() const override { return true; }

  bool onBack() override {
    AlarmClock::instance().stop();
    return false;
  }

 protected:
  void build(const Intent&) override {
    const int32_t w = width(), h = height();
    AlarmClock& clock = AlarmClock::instance();
    const bool timer = clock.ringing() == AlarmClock::Ring::kTimer;
    // from the bottom: Snooze (alarms), Stop; above them the icon, the time and the text
    const int32_t snoozeY = h - 16 - 44;
    const int32_t stopY = timer ? h - 16 - 48 : snoozeY - 12 - 48;
    const int32_t textH = 44 + 28;  // time and text
    int32_t size = std::min(w / 2, stopY - 16 - textH - 16 - 16);
    if (size < 40) size = 0;
    const int32_t top = std::max<int32_t>(8, (stopY - 16 - (size + 16 + textH)) / 2);
    icon_.icon = timer ? icons::hourglass : icons::alarm;
    icon_.bounds = tinymd::Bounds((w - size) / 2, top, size, size);
    icon_.visible = size > 0;
    int32_t y = top + size + (size > 0 ? 16 : 0);
    time_ = tinymd::Label<RGB>(tinymd::Bounds(0, y, w, 40), "", tinymd::TypographyRole::kHeadline);
    time_.setAlign(tinymd::TextAlign::kCenter);
    y += 44;
    text_ = tinymd::Label<RGB>(tinymd::Bounds(16, y, w - 32, 24), clock.ringText().c_str(),
                               tinymd::TypographyRole::kTitle);
    text_.setAlign(tinymd::TextAlign::kCenter);
    stop_ = tinymd::Button<RGB>(tinymd::Bounds(w / 2 - 80, stopY, 160, 48), "Stop");
    stop_.onClick = [this]() {
      AlarmClock::instance().stop();
      context().finish();
    };
    snooze_ = tinymd::Button<RGB>(tinymd::Bounds(w / 2 - 80, snoozeY, 160, 44), "Snooze 10 min",
                                  tinymd::ButtonVariant::kTonal);
    snooze_.onClick = [this]() {
      AlarmClock::instance().snooze(millisNow());
      context().finish();
    };
    snooze_.visible = !timer;
    tinymd::Widget<RGB>* widgets[] = {&icon_, &time_, &text_, &stop_, &snooze_};
    for (tinymd::Widget<RGB>* widget : widgets) screen().addWidget(*widget);
    updateTime();
  }

  bool tick(uint32_t nowMs) override {
    // stopped elsewhere (e.g. a second alarm screen): close
    if (AlarmClock::instance().ringing() == AlarmClock::Ring::kNone) {
      context().finish();
      return false;
    }
    if (nowMs - lastMs_ < 1000) return false;
    lastMs_ = nowMs;
    updateTime();
    return true;
  }

 private:
  CoverWidget icon_;
  tinymd::Label<RGB> time_, text_;
  tinymd::Button<RGB> stop_, snooze_;
  std::string timeText_;
  uint32_t lastMs_ = 0;

  void updateTime() {
    ClockTime t;
    context().now(t);
    timeText_ = formatTime(t);
    time_.setText(timeText_.c_str());
  }
};

/**
 * @brief Clock: alarms, a timer and a stopwatch (tabs in the navigation bar
 * at the bottom). All three keep running when the app is left
 * (AlarmClock, a TinyOS service); a ringing alarm or timer shows RingingApp.
 *
 * - Alarms: + adds one (time, label, repeat: once / daily / weekdays /
 *   weekend), a tap edits it (with Delete), the switch turns it on or off, a
 *   long press deletes it too. The next alarm is shown above the list.
 * - Timer: choose a duration, Start / Pause and Reset; the ring shows the
 *   remaining time.
 * - Stopwatch: Start / Stop, Lap (while running) / Reset, and the laps.
 *
 * The alarms are kept in /.tinyos/alarms.json. The sound comes from
 * AlarmClock::onRing (see AlarmSound: a beep on the audio output).
 */
class ClockApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Clock";
  enum Tab { kAlarms = 0, kTimer = 1, kStopwatch = 2 };

  /// Registers the app, the ringing screen and the service that checks the
  /// alarms and the timer (call it once per TinyOS). Call after
  /// TinyOS::setFileSystem() (the alarms are loaded from there).
  static AppInfo& install(TinyOS& os, const char* name = kName) {
    AlarmClock& clock = AlarmClock::instance();
    clock.begin(os.fileSystem());
    // the ringing screen; during a phone call (Interruption) it waits for the
    // end of the call
    static bool ringScreenPending = false;
    auto showRinging = [&os]() {
      ringScreenPending = Interruption::active();
      if (ringScreenPending) return;
      os.wakeUp();
      if (os.currentAppName() != RingingApp::kName) os.launch(RingingApp::kName);
    };
    uint32_t last = 0;
    os.addService([&os, last, showRinging]() mutable {
      const uint32_t now = millisNow();
      if (now - last < 200) return;
      last = now;
      ClockTime t;
      os.now(t);
      AlarmClock& clock = AlarmClock::instance();
      clock.check(t, now);
      // the call is over (the app before it is back): an alarm that still rings shows its screen
      if (ringScreenPending && !Interruption::active()) {
        ringScreenPending = false;
        if (clock.ringing() != AlarmClock::Ring::kNone) showRinging();
      }
    });
    clock.onRingStarted = showRinging;
    // a sleeping device wakes up in time for the next alarm or the timer
    os.addWakeupSource([&os]() {
      ClockTime t;
      os.now(t);
      return AlarmClock::instance().msUntilNextEvent(t, millisNow());
    });
    os.registerApp<RingingApp>(RingingApp::kName, icons::alarm).setHidden().setFullScreen();
    return os.registerApp<ClockApp>(name, icons::alarm).setColor(0x5C6BC0);
  }

  bool onBack() override {
    if (screen().isDialogPresented()) {
      screen().dismissDialog();
      return true;
    }
    if (editing_) {
      endEditing();
      return true;
    }
    return false;
  }

  void saveState(Intent& intent) override { intent = Intent(kActionMain, "", std::to_string(tab_)); }

  /// Shows a tab.
  void showTab(int tab) {
    tab_ = tab;
    nav_.setSelectedIndex(tab);
    alarmsPage_.visible = tab == kAlarms;
    timerPage_.visible = tab == kTimer;
    stopwatchPage_.visible = tab == kStopwatch;
    bar_.trailing = editing_ ? &confirmButton_ : (tab == kAlarms ? &addButton_ : nullptr);
    rebuildAlarms_ = tab == kAlarms;
    updateTimer();
    updateStopwatch();
    invalidate();
  }
  int tab() const { return tab_; }
  bool isEditing() const { return editing_; }

  /// Opens the form for the duration of the timer (hours:minutes, up to 23:59).
  void editTimer() {
    timerForm_ = true;
    editIndex_ = -1;
    const uint32_t minutes = AlarmClock::instance().timerDurationMs() / 60000u;
    if (minutes > 0 && minutes < 24 * 60) {
      timeField_.setTime(static_cast<int>(minutes / 60), static_cast<int>(minutes % 60));
    } else {
      timeField_.clear();
    }
    timeField_.setLabel("Duration (h:mm)");
    editing_ = true;
    showForm(true);
    timeField_.onFocus();  // the keypad
    invalidate();
  }

 protected:
  void build(const Intent& intent) override {
    const int32_t w = width(), h = height();
    bar_ = AppStyle::appBar(w, kName, theme());
    cancelButton_ = tinymd::IconButton<RGB>(bar_.leadingRect(), tinymd::drawClose<RGB>);
    cancelButton_.onClick = [this]() { endEditing(); };
    confirmButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawCheckmark<RGB>);
    confirmButton_.onClick = [this]() { confirmAlarm(); };

    nav_ = tinymd::NavigationBar<RGB>(tinymd::Bounds(0, h - kNavHeight, w, kNavHeight));
    nav_.addDestination(icons::alarm, "Alarms");
    nav_.addDestination(icons::hourglass, "Timer");
    nav_.addDestination(icons::stopwatch, "Stopwatch");
    nav_.onChange = [this](int index) { showTab(index); };
    const tinymd::Bounds page(0, AppStyle::kBarHeight, w, h - AppStyle::kBarHeight - kNavHeight);

    buildAlarms(page);
    buildTimer(page);
    buildStopwatch(page);
    buildForm();
    // + in the app bar (a floating button would cover alarms on short screens)
    addButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawPlus<RGB>);
    addButton_.onClick = [this]() { editAlarm(-1); };
    snackbar_ = tinymd::Snackbar<RGB>(tinymd::Bounds(8, h - kNavHeight - 56, w - 16, 48));

    screen().addWidget(alarmsPage_);
    screen().addWidget(timerPage_);
    screen().addWidget(stopwatchPage_);
    tinymd::Widget<RGB>* form[] = {&timeField_, &deleteButton_, &labelField_, &repeatLabel_, &repeat_};
    for (tinymd::Widget<RGB>* widget : form) screen().addWidget(*widget);
    screen().addFixedWidget(bar_);
    screen().addFixedWidget(nav_);
    screen().addFixedWidget(keyboard_);
    screen().addFixedWidget(keypad_);
    screen().addFixedWidget(snackbar_);
    showForm(false);
    const int tab = intent.data.empty() ? kAlarms : atoi(intent.data.c_str());
    showTab(tab >= 0 && tab <= 2 ? tab : kAlarms);
  }

  bool tick(uint32_t nowMs) override {
    bool redraw = false;
    if (rebuildAlarms_) {
      rebuildAlarms_ = false;
      fillAlarms();
      redraw = true;
    }
    AlarmClock& clock = AlarmClock::instance();
    if (tab_ == kTimer && (clock.isTimerRunning() || timerShownMs_ != clock.timerRemainingMs(nowMs)) &&
        nowMs - lastUiMs_ >= 200) {
      lastUiMs_ = nowMs;
      updateTimer();
      redraw = true;
    }
    // the laps are rebuilt here: the buttons are in the same container
    if (tab_ == kStopwatch && lapsShown_ != clock.laps().size()) {
      fillLaps();
      redraw = true;
    }
    if (tab_ == kStopwatch && clock.isStopwatchRunning() && nowMs - lastUiMs_ >= 100) {
      lastUiMs_ = nowMs;
      updateStopwatch();
      redraw = true;
    }
    return redraw;
  }

 private:
  static constexpr int32_t kNavHeight = 56;

  int tab_ = kAlarms;
  tinymd::AppBar<RGB> bar_;
  tinymd::IconButton<RGB> cancelButton_, confirmButton_;
  tinymd::NavigationBar<RGB> nav_;
  tinymd::IconButton<RGB> addButton_;
  tinymd::Snackbar<RGB> snackbar_;
  tinymd::Keyboard<RGB> keyboard_;
  tinymd::Dialog<RGB> dialog_;
  tinymd::Button<RGB> dialogNo_, dialogYes_;
  std::string dialogText_;

  // alarms
  tinymd::Container<RGB> alarmsPage_;
  tinymd::Label<RGB> nextAlarm_, noAlarms_;
  std::deque<tinymd::ListItem<RGB>> alarmRows_;
  std::deque<tinymd::Switch<RGB>> alarmSwitches_;
  std::deque<std::string> alarmTexts_;
  std::string nextText_;
  bool rebuildAlarms_ = false;
  // the alarm form
  bool editing_ = false;
  int editIndex_ = -1;
  bool compactForm_ = false;  // short screen: time, repeat, label (see buildForm())
  tinymd::TimeField<RGB> timeField_;  // digits only, with its keypad
  tinymd::TimeKeypad<RGB> keypad_;
  tinymd::TextField<RGB> labelField_;
  tinymd::Button<RGB> deleteButton_;  // in the form of an existing alarm
  tinymd::Label<RGB> repeatLabel_;
  tinymd::SegmentedButton<RGB> repeat_;

  // timer
  tinymd::Container<RGB> timerPage_;
  tinymd::Button<RGB> timerSet_;  // the duration with the keypad (the form, see editTimer())
  bool timerForm_ = false;        // the form sets the timer, not an alarm
  tinymd::CircularProgressIndicator<RGB> timerRing_;
  tinymd::Label<RGB> timerLabel_;
  tinymd::Button<RGB> presets_[6];
  int presetCount_ = 6;
  tinymd::Button<RGB> timerStart_, timerReset_;
  std::string timerText_;
  uint32_t timerShownMs_ = UINT32_MAX;

  // stopwatch
  tinymd::Container<RGB> stopwatchPage_;
  tinymd::Label<RGB> stopwatchLabel_;
  tinymd::Button<RGB> stopwatchStart_, stopwatchLap_;
  std::deque<tinymd::ListItem<RGB>> lapRows_;
  std::deque<std::string> lapTexts_;
  std::string stopwatchText_;
  size_t lapsShown_ = SIZE_MAX;
  int32_t lapsTop_ = 0;
  uint32_t lastUiMs_ = 0;

  // ---- alarms ----------------------------------------------------------------------

  void buildAlarms(const tinymd::Bounds& page) {
    alarmsPage_ = tinymd::Container<RGB>(page);
    alarmsPage_.onLongPress = [this](int32_t x, int32_t y) { return onAlarmLongPress(x, y); };
  }

  int32_t alarmsTop() const { return alarmsPage_.bounds.y + 32; }

  void fillAlarms() {
    alarmsPage_.clearChildren();
    alarmRows_.clear();
    alarmSwitches_.clear();
    alarmTexts_.clear();
    AlarmClock& clock = AlarmClock::instance();
    ClockTime now;
    context().now(now);
    const std::string next = clock.nextAlarmText(now);
    nextText_ = next.empty() ? "No alarm is set: add one with +" : "Next alarm: " + next;
    if (clock.isSnoozing()) nextText_ += "  (snoozing)";
    nextAlarm_ = tinymd::Label<RGB>(tinymd::Bounds(AppStyle::kMargin + 4, alarmsPage_.bounds.y + 8, width() - 32, 20),
                                    nextText_.c_str(), tinymd::TypographyRole::kLabel);
    nextAlarm_.setVariantColor(true);
    alarmsPage_.addChild(nextAlarm_);
    int32_t y = alarmsTop();
    const std::vector<Alarm>& alarms = clock.alarms();
    if (alarms.empty()) {
      noAlarms_ = tinymd::Label<RGB>(tinymd::Bounds(0, y + 30, width(), 24), "No alarms",
                                     tinymd::TypographyRole::kBody);
      noAlarms_.setAlign(tinymd::TextAlign::kCenter);
      alarmsPage_.addChild(noAlarms_);
    }
    for (size_t i = 0; i < alarms.size(); ++i) {
      const Alarm& a = alarms[i];
      const tinymd::Bounds card = AppStyle::card(width(), y, kAlarmRowHeight);
      alarmRows_.emplace_back(card, a.time().c_str(), icons::alarm);
      tinymd::ListItem<RGB>& row = alarmRows_.back();
      AppStyle::styleCard(row, theme());
      row.setTitleFont(SystemFonts::title());
      alarmTexts_.push_back(a.label.empty() ? a.repeatText() : a.repeatText() + "  -  " + a.label);
      row.setSupportingText(alarmTexts_.back().c_str());
      if (!a.enabled) row.setTitleColor(theme().colors.outline);
      row.onClick = [this, i]() { editAlarm(static_cast<int>(i)); };
      alarmsPage_.addChild(row);
      alarmSwitches_.emplace_back(tinymd::Bounds(card.right() - 64, card.centerY() - 16, 52, 32), a.enabled);
      alarmSwitches_.back().onChange = [this, i](bool on) {
        AlarmClock::instance().setEnabled(i, on);
        rebuildAlarms_ = true;  // the next alarm and the colors
      };
      alarmsPage_.addChild(alarmSwitches_.back());
      y += kAlarmRowHeight;
    }

  }

  static constexpr int32_t kAlarmRowHeight = 64;

  bool onAlarmLongPress(int32_t x, int32_t y) {
    const int32_t index = (y + alarmsPage_.scrollOffset() - alarmsTop()) / kAlarmRowHeight;
    const std::vector<Alarm>& alarms = AlarmClock::instance().alarms();
    if (x < 0 || y < alarmsTop() || index < 0 || index >= static_cast<int32_t>(alarms.size())) return false;
    const size_t i = static_cast<size_t>(index);
    dialogText_ = alarms[i].time() + "  " + alarms[i].repeatText();
    ask("Delete alarm?", dialogText_.c_str(), [this, i]() {
      AlarmClock::instance().remove(i);
      rebuildAlarms_ = true;
    });
    return true;
  }

  void ask(const char* title, const char* message, std::function<void()> onYes) {
    const int32_t w = width() - 32, h = 150;
    const tinymd::Bounds card(16, (height() - h) / 2, w, h);
    dialog_ = tinymd::Dialog<RGB>(card, title, message);
    const int32_t by = card.bottom() - 48;
    dialogNo_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 200, by, 92, 36), "Cancel",
                                    tinymd::ButtonVariant::kText);
    dialogYes_ = tinymd::Button<RGB>(tinymd::Bounds(card.right() - 100, by, 88, 36), "Delete");
    dialogNo_.onClick = [this]() { screen().dismissDialog(); };
    dialogYes_.onClick = [this, onYes]() {
      screen().dismissDialog();
      onYes();
    };
    dialog_.addAction(dialogNo_);
    dialog_.addAction(dialogYes_);
    screen().presentDialog(dialog_);
  }

  // ---- the alarm form ---------------------------------------------------------------

  void buildForm() {
    const int32_t w = width(), h = height(), m = AppStyle::kMargin;
    int32_t y = AppStyle::kBarHeight + 12;
    // the time and Delete side by side: the time gets what Delete leaves (narrow screens)
    const int32_t deleteW = 90, gap = 8;
    const int32_t timeW = std::min<int32_t>(140, w - 2 * m - deleteW - gap);
    timeField_ = tinymd::TimeField<RGB>(tinymd::Bounds(m, y, timeW, 44), "Time", "e.g. 7:30");
    deleteButton_ = tinymd::Button<RGB>(tinymd::Bounds(w - m - deleteW, y + 10, deleteW, 34), "Delete",
                                        tinymd::ButtonVariant::kOutlined);
    deleteButton_.onClick = [this]() { askToDeleteEdited(); };
    y += 52;
    // the keypad of the time (no Done: the check mark of the app bar saves);
    // the keyboard of the label
    int32_t kbH = h * 2 / 5;
    if (kbH < 140) kbH = 140;
    if (kbH > 220) kbH = 220;
    int32_t padH = kbH * 4 / 5;  // 4 rows instead of 5
    // short screens: the repeat right below the time (without its title) and
    // the label last, so that the keypad below them leaves both visible
    const int32_t regularBottom = y + 52 + 20 + 36;  // label, title and buttons of the repeat
    compactForm_ = h - padH < regularBottom + 8;
    if (compactForm_) {
      repeat_ = tinymd::SegmentedButton<RGB>(tinymd::Bounds(m, y, w - 2 * m, 36));
      y += 44;
      padH = h - y;
      labelField_ = tinymd::TextField<RGB>(tinymd::Bounds(m, y, w - 2 * m, 44), "Label", "optional");
    } else {
      labelField_ = tinymd::TextField<RGB>(tinymd::Bounds(m, y, w - 2 * m, 44), "Label", "optional");
      y += 52;
      repeat_ = tinymd::SegmentedButton<RGB>(tinymd::Bounds(m, y + 20, w - 2 * m, 36));
    }
    repeatLabel_ = tinymd::Label<RGB>(tinymd::Bounds(m, y, w - 2 * m, 18), "Repeat", tinymd::TypographyRole::kLabel);
    repeatLabel_.setVariantColor(true);
    repeat_.addSegment("Once");
    repeat_.addSegment("Daily");
    // narrow screens (segments below about 70 pixels): the short names
    const bool narrow = (w - 2 * m) / 4 < 70;
    repeat_.addSegment(narrow ? "Mo-Fr" : "Weekdays");
    repeat_.addSegment(narrow ? "Sa-Su" : "Weekend");
    AppStyle::styleField(timeField_, theme());
    AppStyle::styleField(labelField_, theme());
    timeField_.onSubmit = [this]() { confirmAlarm(); };
    labelField_.onSubmit = [this]() { confirmAlarm(); };
    keyboard_ = tinymd::Keyboard<RGB>(tinymd::Bounds(0, h - kbH, w, kbH));
    // the time: the keypad with the valid digits; the label: the keyboard
    keypad_ = tinymd::TimeKeypad<RGB>(tinymd::Bounds(0, h - padH, w, padH));
    keypad_.setDoneVisible(false);
    keypad_.setTarget(timeField_);
    timeField_.onFocus = [this]() {
      keyboard_.hide();
      labelField_.blur();
      timeField_.focus();
      keypad_.visible = true;
      invalidate();
    };
    keyboard_.manage(labelField_);
    auto showKeyboard = labelField_.onFocus;
    labelField_.onFocus = [this, showKeyboard]() {
      keypad_.hide();
      timeField_.blur();
      if (showKeyboard) showKeyboard();
    };
  }

  void showForm(bool show) {
    const bool alarm = show && !timerForm_;  // the timer form: only the duration
    timeField_.visible = show;
    labelField_.visible = repeat_.visible = alarm;
    repeatLabel_.visible = alarm && !compactForm_;  // short screens: the buttons speak for themselves
    deleteButton_.visible = alarm && editIndex_ >= 0;
    alarmsPage_.visible = !show && tab_ == kAlarms;
    timerPage_.visible = !show && tab_ == kTimer;
    stopwatchPage_.visible = !show && tab_ == kStopwatch;
    nav_.visible = !show;
    bar_.leading = show ? &cancelButton_ : nullptr;
    bar_.trailing = show ? &confirmButton_ : (tab_ == kAlarms ? &addButton_ : nullptr);
    bar_.setTitle(show ? (timerForm_ ? "Set timer" : editIndex_ < 0 ? "New alarm" : "Edit alarm") : kName);
  }

  static int repeatIndex(uint8_t days) {
    switch (days) {
      case Alarm::kDaily:
        return 1;
      case Alarm::kWeekdays:
        return 2;
      case Alarm::kWeekend:
        return 3;
      default:
        return 0;
    }
  }

  /// Opens the form for an alarm (-1: a new one).
  void editAlarm(int index) {
    editIndex_ = index;
    Alarm a;
    const std::vector<Alarm>& alarms = AlarmClock::instance().alarms();
    if (index >= 0 && index < static_cast<int>(alarms.size())) a = alarms[static_cast<size_t>(index)];
    if (index >= 0) {
      timeField_.setTime(a.hour, a.minute);
    } else {
      timeField_.clear();
    }
    labelField_.setText(a.label.c_str());
    for (int i = 0; i < 4; ++i) repeat_.setSelected(i, i == repeatIndex(a.days));
    editing_ = true;
    showForm(true);
    timeField_.onFocus();  // the keypad for the time
    invalidate();
  }

  /// Delete in the form: asks, then deletes the alarm and closes the form.
  void askToDeleteEdited() {
    const std::vector<Alarm>& alarms = AlarmClock::instance().alarms();
    if (editIndex_ < 0 || editIndex_ >= static_cast<int>(alarms.size())) return;
    keyboard_.hide();
    keypad_.hide();
    const size_t i = static_cast<size_t>(editIndex_);
    dialogText_ = alarms[i].time() + "  " + alarms[i].repeatText();
    ask("Delete alarm?", dialogText_.c_str(), [this, i]() {
      AlarmClock::instance().remove(i);
      endEditing();
    });
  }

  /// Deletes the alarm (without asking).
  void deleteAlarm(size_t index) {
    AlarmClock::instance().remove(index);
    rebuildAlarms_ = true;
  }

  void endEditing() {
    editing_ = false;
    if (timerForm_) {
      timerForm_ = false;
      timeField_.setLabel("Time");
    }
    timeField_.blur();
    labelField_.blur();
    keyboard_.hide();
    keypad_.hide();
    showForm(false);
    rebuildAlarms_ = true;
    invalidate();
  }

  void confirmAlarm() {
    if (timerForm_) {
      int h = 0, m = 0;
      if (!timeField_.time(h, m) || h * 60 + m == 0) {
        snackbar_.show("Enter a duration, e.g. 0:45");
        return;
      }
      AlarmClock::instance().setTimer(static_cast<uint32_t>(h * 60 + m) * 60000u);
      endEditing();
      updateTimer();
      return;
    }
    Alarm a;
    if (!timeField_.time(a.hour, a.minute)) {
      snackbar_.show("Enter a time, e.g. 7:30");
      return;
    }
    a.label = labelField_.text();
    static const uint8_t days[] = {Alarm::kOnce, Alarm::kDaily, Alarm::kWeekdays, Alarm::kWeekend};
    for (int i = 0; i < 4; ++i)
      if (repeat_.isSelected(i)) a.days = days[i];
    a.enabled = true;
    AlarmClock& clock = AlarmClock::instance();
    if (editIndex_ >= 0) {
      clock.set(static_cast<size_t>(editIndex_), a);
    } else {
      clock.add(a);
    }
    endEditing();
  }

  // ---- timer -------------------------------------------------------------------------

  void buildTimer(const tinymd::Bounds& page) {
    timerPage_ = tinymd::Container<RGB>(page);
    const int32_t w = page.w, m = AppStyle::kMargin;
    // landscape: the ring left and the controls right (needs room for both)
    const bool landscape = page.w >= page.h * 3 / 2 && page.w >= 360;
    // the presets: 2 rows of 3, or one row (1, 5, 10 min) when the page is short
    const bool oneRow = !landscape && page.h < 320;
    static const uint32_t allMinutes[] = {1, 3, 5, 10, 15, 30};
    static const uint32_t shortMinutes[] = {1, 5, 10};
    const uint32_t* minutes = oneRow ? shortMinutes : allMinutes;
    presetCount_ = oneRow ? 3 : 6;
    const int32_t presetRows = presetCount_ / 3;
    const int32_t controlsH = presetRows * 42 + 6 + 44;  // presets and Start / Reset
    // the ring with the time: left half (landscape) or above (portrait); none without room
    tinymd::Bounds column(0, page.y, w, page.h);
    int32_t size = 0;
    if (landscape) {
      size = std::min(page.h - 24, w / 2 - 24);
      column = tinymd::Bounds(w / 2, page.y + (page.h - controlsH) / 2, w / 2, controlsH);
    } else {
      size = std::min(w - 120, page.h - 12 - 12 - controlsH - 8);
      if (size < 56) size = 0;
    }
    const int32_t ringX = landscape ? (w / 2 - size) / 2 : (w - size) / 2;
    const int32_t ringY = landscape ? page.y + (page.h - size) / 2 : page.y + 12;
    timerRing_ = tinymd::CircularProgressIndicator<RGB>(tinymd::Bounds(ringX, ringY, size, size));
    timerRing_.setThickness(6);
    timerRing_.visible = size > 0;
    // without a ring the time is a line above the presets (short pages)
    const int32_t labelCenter = size > 0 ? ringY + size / 2 : page.y + 6 + 20;
    const int32_t labelX = landscape ? 0 : 0, labelW = landscape ? w / 2 : w;
    timerLabel_ = tinymd::Label<RGB>(tinymd::Bounds(labelX, labelCenter - 18, labelW, 40), "",
                                     tinymd::TypographyRole::kHeadline);
    timerLabel_.setAlign(tinymd::TextAlign::kCenter);
    timerPage_.addChild(timerRing_);
    timerPage_.addChild(timerLabel_);
    int32_t y = landscape ? column.y : (size > 0 ? ringY + size + 12 : page.y + 6 + 40 + 4);
    const int32_t colX = column.x + m, colW = column.w - 2 * m;
    const int32_t bw = (colW - 16) / 3;
    for (int i = 0; i < presetCount_; ++i) {
      char label[16];
      snprintf(label, sizeof(label), "%u min", static_cast<unsigned>(minutes[i]));
      presets_[i] = tinymd::Button<RGB>(tinymd::Bounds(colX + (i % 3) * (bw + 8), y + (i / 3) * 42, bw, 36), label,
                                        tinymd::ButtonVariant::kOutlined);
      const uint32_t ms = minutes[i] * 60000u;
      presets_[i].onClick = [this, ms]() {
        AlarmClock::instance().setTimer(ms);
        updateTimer();
      };
      timerPage_.addChild(presets_[i]);
    }
    y += presetRows * 42 + 6;
    const int32_t cx = column.x + column.w / 2;
    // Start, Reset and Set (any duration with the keypad)
    const int32_t buttonW = std::min<int32_t>(110, (colW - 16) / 3);
    timerStart_ = tinymd::Button<RGB>(tinymd::Bounds(cx - buttonW / 2 - 8 - buttonW, y, buttonW, 44), "Start");
    timerStart_.onClick = [this]() {
      AlarmClock& clock = AlarmClock::instance();
      if (clock.isTimerRunning()) {
        clock.pauseTimer(millisNow());
      } else {
        clock.startTimer(millisNow());
      }
      updateTimer();
    };
    timerReset_ = tinymd::Button<RGB>(tinymd::Bounds(cx - buttonW / 2, y, buttonW, 44), "Reset",
                                      tinymd::ButtonVariant::kTonal);
    timerReset_.onClick = [this]() {
      AlarmClock::instance().resetTimer();
      updateTimer();
    };
    timerSet_ = tinymd::Button<RGB>(tinymd::Bounds(cx + buttonW / 2 + 8, y, buttonW, 44), "Set",
                                    tinymd::ButtonVariant::kTonal);
    timerSet_.onClick = [this]() { editTimer(); };
    timerPage_.addChild(timerStart_);
    timerPage_.addChild(timerReset_);
    timerPage_.addChild(timerSet_);
  }

  void updateTimer() {
    AlarmClock& clock = AlarmClock::instance();
    const uint32_t remaining = clock.timerRemainingMs(millisNow());
    timerShownMs_ = remaining;
    timerText_ = AlarmClock::formatTimer(remaining);
    timerLabel_.setText(timerText_.c_str());
    const uint32_t duration = clock.timerDurationMs();
    timerRing_.setValue(duration > 0 ? static_cast<float>(remaining) / duration : 0.0f);
    const bool running = clock.isTimerRunning();
    const bool paused = !running && remaining > 0 && remaining < duration;
    timerStart_.setLabel(running ? "Pause" : paused ? "Resume" : "Start");
    for (int i = 0; i < presetCount_; ++i) presets_[i].enabled = !running && !paused;
  }

  // ---- stopwatch ----------------------------------------------------------------------

  void buildStopwatch(const tinymd::Bounds& page) {
    stopwatchPage_ = tinymd::Container<RGB>(page);
    const int32_t w = page.w;
    const bool shortPage = page.h < 220;  // keep room for the laps
    int32_t y = page.y + (shortPage ? 8 : 24);
    stopwatchLabel_ = tinymd::Label<RGB>(tinymd::Bounds(0, y, w, 40), "", tinymd::TypographyRole::kHeadline);
    stopwatchLabel_.setAlign(tinymd::TextAlign::kCenter);
    stopwatchPage_.addChild(stopwatchLabel_);
    y += shortPage ? 48 : 60;
    const int32_t buttonW = std::min<int32_t>(120, (w - 2 * AppStyle::kMargin - 8) / 2);
    stopwatchStart_ = tinymd::Button<RGB>(tinymd::Bounds(w / 2 - 4 - buttonW, y, buttonW, 44), "Start");
    stopwatchStart_.onClick = [this]() {
      AlarmClock& clock = AlarmClock::instance();
      if (clock.isStopwatchRunning()) {
        clock.stopStopwatch(millisNow());
      } else {
        clock.startStopwatch(millisNow());
      }
      updateStopwatch();
    };
    stopwatchLap_ = tinymd::Button<RGB>(tinymd::Bounds(w / 2 + 4, y, buttonW, 44), "Lap", tinymd::ButtonVariant::kTonal);
    stopwatchLap_.onClick = [this]() {
      AlarmClock& clock = AlarmClock::instance();
      if (clock.isStopwatchRunning()) {
        clock.lap(millisNow());
      } else {
        clock.resetStopwatch();
      }
      updateStopwatch();
    };
    stopwatchPage_.addChild(stopwatchStart_);
    stopwatchPage_.addChild(stopwatchLap_);
    lapsTop_ = y + (shortPage ? 52 : 56);
  }

  void updateStopwatch() {
    AlarmClock& clock = AlarmClock::instance();
    stopwatchText_ = AlarmClock::formatStopwatch(clock.stopwatchMs(millisNow()));
    stopwatchLabel_.setText(stopwatchText_.c_str());
    const bool running = clock.isStopwatchRunning();
    stopwatchStart_.setLabel(running ? "Stop" : clock.stopwatchMs(millisNow()) > 0 ? "Resume" : "Start");
    stopwatchLap_.setLabel(running ? "Lap" : "Reset");
  }

  /// The laps, the newest first.
  void fillLaps() {
    const std::vector<uint32_t>& laps = AlarmClock::instance().laps();
    lapsShown_ = laps.size();
    // the label and the buttons stay; the rows are replaced
    stopwatchPage_.clearChildren();
    stopwatchPage_.addChild(stopwatchLabel_);
    stopwatchPage_.addChild(stopwatchStart_);
    stopwatchPage_.addChild(stopwatchLap_);
    lapRows_.clear();
    lapTexts_.clear();
    int32_t y = lapsTop_;
    for (size_t k = laps.size(); k-- > 0;) {
      const uint32_t lap = laps[k] - (k > 0 ? laps[k - 1] : 0);
      const std::string title = "Lap " + std::to_string(k + 1) + "   " + AlarmClock::formatStopwatch(lap);
      lapTexts_.push_back("Total " + AlarmClock::formatStopwatch(laps[k]));
      lapRows_.emplace_back(AppStyle::card(width(), y, 48), title.c_str(), icons::stopwatch);
      AppStyle::styleCard(lapRows_.back(), theme());
      lapRows_.back().setSupportingText(lapTexts_.back().c_str());
      lapRows_.back().enabled = false;
      stopwatchPage_.addChild(lapRows_.back());
      y += 48;
    }
  }
};

}  // namespace tinyos
