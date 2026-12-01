#pragma once
#include <stdio.h>
#include <time.h>

#include <string>

#include "TinyOS/Config.h"

namespace tinyos {

/// Time of day and date for the status bar.
struct ClockTime {
  int hour = 0;
  int minute = 0;
  int second = 0;
  int weekday = 0;  ///< 0 = Sunday
  int day = 1;      ///< 1..31
  int month = 0;    ///< 0 = January
  int year = 1970;
  bool hasDate = false;  ///< false: only the time is known
};

inline void fromTm(const struct tm& tmv, ClockTime& out) {
  out.hour = tmv.tm_hour;
  out.minute = tmv.tm_min;
  out.second = tmv.tm_sec;
  out.weekday = tmv.tm_wday;
  out.day = tmv.tm_mday;
  out.month = tmv.tm_mon;
  out.year = tmv.tm_year + 1900;
  out.hasDate = true;
}

/// The local time (TZ, see applyTimeZone()) of seconds since 1970 in UTC.
inline void clockFromUtc(time_t utc, ClockTime& out) {
  struct tm tmv;
#if defined(_WIN32)
  localtime_s(&tmv, &utc);
#else
  localtime_r(&utc, &tmv);
#endif
  fromTm(tmv, out);
}

/// The default clock: the local time if the system time is set (e.g. by NTP
/// or on the desktop), otherwise the time since start.
inline bool systemClock(ClockTime& out) {
  const time_t now = time(nullptr);
  if (now > 1600000000) {
    struct tm tmv;
#if defined(_WIN32)
    localtime_s(&tmv, &now);
#else
    localtime_r(&now, &tmv);
#endif
    fromTm(tmv, out);
    return true;
  }
  const uint32_t minutes = millisNow() / 60000;
  out.second = static_cast<int>(millisNow() / 1000 % 60);
  out.hour = static_cast<int>((minutes / 60) % 24);
  out.minute = static_cast<int>(minutes % 60);
  out.hasDate = false;
  return true;
}

/// "Mon, 30 Nov", or "" without a date.
inline std::string formatDate(const ClockTime& t) {
  static const char* days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  if (!t.hasDate) return "";
  char buf[32];
  snprintf(buf, sizeof(buf), "%s, %d %s", days[t.weekday % 7], t.day, months[t.month % 12]);
  return buf;
}

/// "30 Nov", or "" without a date.
inline std::string formatShortDate(const ClockTime& t) {
  static const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  if (!t.hasDate) return "";
  char buf[16];
  snprintf(buf, sizeof(buf), "%d %s", t.day, months[t.month % 12]);
  return buf;
}

/// "09:41"
inline std::string formatTime(const ClockTime& t) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%02d:%02d", t.hour % 24, t.minute % 60);
  return buf;
}

}  // namespace tinyos
