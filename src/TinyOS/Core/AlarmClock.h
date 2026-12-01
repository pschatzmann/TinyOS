#pragma once
/**
 * @file AlarmClock.h
 * @brief Alarms, a timer and a stopwatch that run in the background (a
 * TinyOS service calls check()), whichever app is shown. The alarms are kept
 * in a JSON file (TinyJSON):
 *
 *   {"alarms": [{"hour": 7, "minute": 30, "days": 31, "enabled": true, "label": "Wake up"}]}
 */
#include <stdio.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "TinyOS/Core/JsonText.h"
#include "TinyOS/Core/Clock.h"
#include "TinyOS/Core/Settings.h"
#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

/// An alarm: a time of day and the days it rings on.
struct Alarm {
  int hour = 7;
  int minute = 0;
  uint8_t days = 0;  ///< bit 0 = Monday .. bit 6 = Sunday; 0 = once (then switched off)
  bool enabled = true;
  std::string label;

  static constexpr uint8_t kOnce = 0;
  static constexpr uint8_t kDaily = 0x7F;
  static constexpr uint8_t kWeekdays = 0x1F;
  static constexpr uint8_t kWeekend = 0x60;

  /// "07:30"
  std::string time() const {
    char buf[8];
    snprintf(buf, sizeof(buf), "%02d:%02d", hour % 24, minute % 60);
    return buf;
  }

  /// "Once", "Daily", "Weekdays", "Weekend" or the days ("Mon Wed Fri").
  std::string repeatText() const {
    switch (days) {
      case kOnce:
        return "Once";
      case kDaily:
        return "Daily";
      case kWeekdays:
        return "Weekdays";
      case kWeekend:
        return "Weekend";
      default: {
        static const char* names[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
        std::string s;
        for (int i = 0; i < 7; ++i) {
          if ((days & (1 << i)) == 0) continue;
          if (!s.empty()) s += " ";
          s += names[i];
        }
        return s;
      }
    }
  }

  /// True if the alarm rings on the weekday (0 = Monday).
  bool ringsOn(int mondayBasedWeekday) const { return days == kOnce || (days & (1 << mondayBasedWeekday)) != 0; }
};

/**
 * @brief The alarm clock of the system: alarms, a count down timer and a
 * stopwatch. There is one instance (instance()); ClockApp::install() adds the
 * service that calls check() and shows the ringing screen.
 *
 * Times of the timer and the stopwatch are milliseconds of millis(); the
 * alarms use the clock of the system (TinyOS::clock).
 */
class AlarmClock {
 public:
  enum class Ring { kNone, kAlarm, kTimer };

  /// The sound: called with true when it starts ringing, false when it stops.
  std::function<void(bool ringing)> onRing;
  /// Called when it starts ringing (TinyOS shows the ringing screen).
  std::function<void()> onRingStarted;

  static AlarmClock& instance() {
    static AlarmClock clock;
    return clock;
  }

  static constexpr size_t kMaxBytes = 16 * 1024;

  // ---- alarms ------------------------------------------------------------------------

  /// Uses the file at path of the storage and loads the alarms.
  bool begin(FileSystem* fs, const std::string& path = "/.tinyos/alarms.json") {
    fs_ = fs;
    path_ = path;
    return load();
  }

  bool load() {
    alarms_.clear();
    std::string json;
    if (fs_ == nullptr || !fs_->readText(path_, json, kMaxBytes)) return false;
    return parse(json);
  }

  /// Reads the alarms (the fields of an alarm: hour, minute, days, enabled, label).
  bool parse(const std::string& json) {
    alarms_.clear();
    Alarm current;
    auto onHour = [&current](const TinyJSON::Value& v) {
      current = Alarm();
      int h = 0;
      if (v.as(h)) current.hour = h;
      return true;
    };
    auto onMinute = [&current](const TinyJSON::Value& v) {
      int m = 0;
      if (v.as(m)) current.minute = m;
      return true;
    };
    auto onDays = [&current](const TinyJSON::Value& v) {
      int d = 0;
      if (v.as(d)) current.days = static_cast<uint8_t>(d & 0x7F);
      return true;
    };
    auto onEnabled = [&current](const TinyJSON::Value& v) {
      bool e = true;
      if (v.as(e)) current.enabled = e;
      return true;
    };
    auto onLabel = jsonText([this, &current](const std::string& s) {  // any length
      current.label = s;
      if (current.hour >= 0 && current.hour < 24 && current.minute >= 0 && current.minute < 60) {
        alarms_.push_back(current);
      }
      return true;
    });
    TinyJSON::Reader reader;
    reader.on("alarms[].hour", onHour);
    reader.on("alarms[].minute", onMinute);
    reader.on("alarms[].days", onDays);
    reader.on("alarms[].enabled", onEnabled);
    reader.onString("alarms[].label", onLabel);
    return reader.parse(json.data(), json.size()).error == TinyJSON::Error::None;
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
    writer.beginArray("alarms");
    for (const Alarm& a : alarms_) {
      writer.beginObject();
      writer.write("hour", a.hour);
      writer.write("minute", a.minute);
      writer.write("days", static_cast<int>(a.days));
      writer.write("enabled", a.enabled);
      writer.write("label", a.label.c_str());
      writer.endObject();
    }
    writer.endArray();
    writer.endObject();
    return sink.text;
  }

  const std::vector<Alarm>& alarms() const { return alarms_; }
  void add(const Alarm& alarm) {
    alarms_.push_back(alarm);
    save();
  }
  void set(size_t index, const Alarm& alarm) {
    if (index >= alarms_.size()) return;
    alarms_[index] = alarm;
    save();
  }
  void remove(size_t index) {
    if (index >= alarms_.size()) return;
    alarms_.erase(alarms_.begin() + static_cast<long>(index));
    save();
  }
  void setEnabled(size_t index, bool enabled) {
    if (index >= alarms_.size()) return;
    alarms_[index].enabled = enabled;
    save();
  }

  // ---- timer -------------------------------------------------------------------------

  /// The duration of the timer (when it is not running).
  void setTimer(uint32_t durationMs) {
    if (timerRunning_) return;
    timerDuration_ = timerRemaining_ = durationMs;
  }
  void startTimer(uint32_t nowMs) {
    if (timerRunning_ || timerRemaining_ == 0) return;
    timerRunning_ = true;
    timerStart_ = nowMs;
  }
  void pauseTimer(uint32_t nowMs) {
    if (!timerRunning_) return;
    timerRemaining_ = timerRemainingMs(nowMs);
    timerRunning_ = false;
  }
  void resetTimer() {
    timerRunning_ = false;
    timerRemaining_ = timerDuration_;
  }
  uint32_t timerRemainingMs(uint32_t nowMs) const {
    if (!timerRunning_) return timerRemaining_;
    const uint32_t elapsed = nowMs - timerStart_;
    return elapsed >= timerRemaining_ ? 0 : timerRemaining_ - elapsed;
  }
  uint32_t timerDurationMs() const { return timerDuration_; }
  bool isTimerRunning() const { return timerRunning_; }

  // ---- stopwatch ---------------------------------------------------------------------

  void startStopwatch(uint32_t nowMs) {
    if (stopwatchRunning_) return;
    stopwatchRunning_ = true;
    stopwatchStart_ = nowMs;
  }
  void stopStopwatch(uint32_t nowMs) {
    if (!stopwatchRunning_) return;
    stopwatchElapsed_ += nowMs - stopwatchStart_;
    stopwatchRunning_ = false;
  }
  void resetStopwatch() {
    stopwatchRunning_ = false;
    stopwatchElapsed_ = 0;
    laps_.clear();
  }
  /// Records a lap (the total time at the moment).
  void lap(uint32_t nowMs) {
    if (stopwatchRunning_) laps_.push_back(stopwatchMs(nowMs));
  }
  uint32_t stopwatchMs(uint32_t nowMs) const {
    return stopwatchElapsed_ + (stopwatchRunning_ ? nowMs - stopwatchStart_ : 0);
  }
  bool isStopwatchRunning() const { return stopwatchRunning_; }
  /// The total times of the laps, the first one first.
  const std::vector<uint32_t>& laps() const { return laps_; }

  // ---- ringing -----------------------------------------------------------------------

  Ring ringing() const { return ring_; }
  /// "07:30  Wake up" / "Timer"
  const std::string& ringText() const { return ringText_; }

  /// Stops the ringing.
  void stop() {
    if (ring_ == Ring::kNone) return;
    ring_ = Ring::kNone;
    if (onRing) onRing(false);
  }

  /// Stops the ringing of an alarm; it rings again in `minutes`.
  void snooze(uint32_t nowMs, uint32_t minutes = 10) {
    if (ring_ != Ring::kAlarm) return;
    snoozeAt_ = nowMs + minutes * 60000u;
    snoozing_ = true;
    snoozeText_ = ringText_;
    stop();
  }
  bool isSnoozing() const { return snoozing_; }

  /// Checks the alarms, the snooze and the timer: called regularly with the
  /// time of day and millis().
  void check(const ClockTime& now, uint32_t nowMs) {
    // the timer
    if (timerRunning_ && timerRemainingMs(nowMs) == 0) {
      timerRunning_ = false;
      timerRemaining_ = timerDuration_;
      startRinging(Ring::kTimer, "Timer");
    }
    // the snoozed alarm
    if (snoozing_ && static_cast<int32_t>(nowMs - snoozeAt_) >= 0) {
      snoozing_ = false;
      startRinging(Ring::kAlarm, snoozeText_);
    }
    // the alarms: once per minute
    const int key = (now.hasDate ? now.day * 24 * 60 : 0) + now.hour * 60 + now.minute;
    if (lastMinuteKey_ < 0) {
      lastMinuteKey_ = key;  // not the minute in which the system started
      return;
    }
    if (key == lastMinuteKey_) return;
    lastMinuteKey_ = key;
    const int weekday = (now.weekday + 6) % 7;  // Monday based
    bool changed = false;
    for (Alarm& a : alarms_) {
      if (!a.enabled || a.hour != now.hour || a.minute != now.minute || !a.ringsOn(weekday)) continue;
      startRinging(Ring::kAlarm, a.label.empty() ? a.time() : a.time() + "  " + a.label);
      if (a.days == Alarm::kOnce) {
        a.enabled = false;
        changed = true;
      }
    }
    if (changed) save();
  }

  /// Milliseconds until the next event (timer, snooze or alarm), UINT32_MAX if
  /// there is none: how long a device may sleep (see TinyOS::setSleep()).
  uint32_t msUntilNextEvent(const ClockTime& now, uint32_t nowMs) const {
    uint32_t best = UINT32_MAX;
    if (timerRunning_) best = std::min(best, timerRemainingMs(nowMs));
    if (snoozing_) best = std::min(best, static_cast<int32_t>(snoozeAt_ - nowMs) > 0 ? snoozeAt_ - nowMs : 0u);
    const int weekday = (now.weekday + 6) % 7;
    const int minuteOfDay = now.hour * 60 + now.minute;
    for (const Alarm& a : alarms_) {
      if (!a.enabled) continue;
      for (int d = 0; d < 8; ++d) {
        const int at = a.hour * 60 + a.minute;
        if ((d == 0 && at <= minuteOfDay) || !a.ringsOn((weekday + d) % 7)) continue;
        const int64_t ms = (static_cast<int64_t>(d) * 24 * 60 + at - minuteOfDay) * 60000 - now.second * 1000;
        if (ms >= 0 && ms < best) best = static_cast<uint32_t>(ms);
        break;
      }
    }
    return best;
  }

  /// The next enabled alarm as text ("Tue 07:30"), or "" if there is none.
  std::string nextAlarmText(const ClockTime& now) const {
    static const char* names[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
    const int weekday = (now.weekday + 6) % 7;
    const int minuteOfDay = now.hour * 60 + now.minute;
    int best = -1;
    std::string text;
    for (const Alarm& a : alarms_) {
      if (!a.enabled) continue;
      for (int d = 0; d < 8; ++d) {
        const int day = (weekday + d) % 7;
        const int at = a.hour * 60 + a.minute;
        if (d == 0 && at <= minuteOfDay) continue;
        if (!a.ringsOn(day)) continue;
        const int distance = d * 24 * 60 + at - minuteOfDay;
        if (best < 0 || distance < best) {
          best = distance;
          text = (d == 0 ? std::string("Today") : d == 1 ? std::string("Tomorrow") : std::string(names[day])) + " " +
                 a.time();
        }
        break;
      }
    }
    return text;
  }

  /// Reads a time of day ("7:30", "07:30", "7.30"). False if it is not one.
  static bool parseTime(const std::string& input, int& hour, int& minute) {
    std::string text;
    for (char ch : input)
      if (ch != ' ') text += ch;
    int h = -1, m = -1;
    char extra = 0;
    if (sscanf(text.c_str(), "%d:%d%c", &h, &m, &extra) != 2 && sscanf(text.c_str(), "%d.%d%c", &h, &m, &extra) != 2) {
      return false;
    }
    if (h < 0 || h > 23 || m < 0 || m > 59) return false;
    hour = h;
    minute = m;
    return true;
  }

  /// "05:00", "1:05:00"
  static std::string formatTimer(uint32_t ms) {
    const uint32_t s = (ms + 999) / 1000;  // a started second counts
    char buf[16];
    if (s >= 3600) {
      snprintf(buf, sizeof(buf), "%u:%02u:%02u", static_cast<unsigned>(s / 3600), static_cast<unsigned>(s / 60 % 60),
               static_cast<unsigned>(s % 60));
    } else {
      snprintf(buf, sizeof(buf), "%02u:%02u", static_cast<unsigned>(s / 60), static_cast<unsigned>(s % 60));
    }
    return buf;
  }

  /// "01:02.34"
  static std::string formatStopwatch(uint32_t ms) {
    char buf[20];
    const uint32_t cs = ms / 10;
    if (ms >= 3600000u) {
      snprintf(buf, sizeof(buf), "%u:%02u:%02u.%02u", static_cast<unsigned>(cs / 360000),
               static_cast<unsigned>(cs / 6000 % 60), static_cast<unsigned>(cs / 100 % 60),
               static_cast<unsigned>(cs % 100));
    } else {
      snprintf(buf, sizeof(buf), "%02u:%02u.%02u", static_cast<unsigned>(cs / 6000), static_cast<unsigned>(cs / 100 % 60),
               static_cast<unsigned>(cs % 100));
    }
    return buf;
  }

 private:
  FileSystem* fs_ = nullptr;
  std::string path_ = "/.tinyos/alarms.json";
  std::vector<Alarm> alarms_;
  int lastMinuteKey_ = -1;
  // timer
  uint32_t timerDuration_ = 5 * 60000u, timerRemaining_ = 5 * 60000u, timerStart_ = 0;
  bool timerRunning_ = false;
  // stopwatch
  uint32_t stopwatchElapsed_ = 0, stopwatchStart_ = 0;
  bool stopwatchRunning_ = false;
  std::vector<uint32_t> laps_;
  // ringing
  Ring ring_ = Ring::kNone;
  std::string ringText_, snoozeText_;
  uint32_t snoozeAt_ = 0;
  bool snoozing_ = false;

  void startRinging(Ring ring, const std::string& text) {
    const bool wasRinging = ring_ != Ring::kNone;
    ring_ = ring;
    ringText_ = text;
    if (!wasRinging && onRing) onRing(true);
    if (onRingStarted) onRingStarted();
  }
};

}  // namespace tinyos
