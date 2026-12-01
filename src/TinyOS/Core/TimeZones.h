#pragma once
/**
 * @file TimeZones.h
 * @brief The time zones that can be selected in the Settings app: the IANA
 * name, a label and the POSIX TZ rule that the C library uses (localtime()).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>

namespace tinyos {

struct TimeZone {
  const char* name;   ///< IANA name, e.g. "Europe/Zurich"
  const char* label;  ///< shown in the list, e.g. "Zurich"
  const char* posix;  ///< POSIX TZ rule, e.g. "CET-1CEST,M3.5.0,M10.5.0/3"
};

/// The selectable time zones, from west to east.
inline const TimeZone* timeZones(size_t& count) {
  static const TimeZone zones[] = {
      {"Pacific/Honolulu", "Honolulu", "HST10"},
      {"America/Anchorage", "Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"},
      {"America/Los_Angeles", "Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
      {"America/Phoenix", "Phoenix", "MST7"},
      {"America/Denver", "Denver", "MST7MDT,M3.2.0,M11.1.0"},
      {"America/Chicago", "Chicago", "CST6CDT,M3.2.0,M11.1.0"},
      {"America/Mexico_City", "Mexico City", "CST6"},
      {"America/New_York", "New York", "EST5EDT,M3.2.0,M11.1.0"},
      {"America/Toronto", "Toronto", "EST5EDT,M3.2.0,M11.1.0"},
      {"America/Bogota", "Bogota", "<-05>5"},
      {"America/Sao_Paulo", "Sao Paulo", "<-03>3"},
      {"America/Argentina/Buenos_Aires", "Buenos Aires", "<-03>3"},
      {"UTC", "UTC", "UTC0"},
      {"Europe/London", "London", "GMT0BST,M3.5.0/1,M10.5.0"},
      {"Europe/Lisbon", "Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"},
      {"Africa/Lagos", "Lagos", "WAT-1"},
      {"Europe/Amsterdam", "Amsterdam", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Berlin", "Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Madrid", "Madrid", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Paris", "Paris", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Rome", "Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Stockholm", "Stockholm", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Vienna", "Vienna", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Warsaw", "Warsaw", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Europe/Zurich", "Zurich", "CET-1CEST,M3.5.0,M10.5.0/3"},
      {"Africa/Johannesburg", "Johannesburg", "SAST-2"},
      {"Europe/Athens", "Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
      {"Europe/Helsinki", "Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
      {"Europe/Kyiv", "Kyiv", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
      {"Africa/Nairobi", "Nairobi", "EAT-3"},
      {"Europe/Istanbul", "Istanbul", "<+03>-3"},
      {"Europe/Moscow", "Moscow", "MSK-3"},
      {"Asia/Dubai", "Dubai", "<+04>-4"},
      {"Asia/Karachi", "Karachi", "PKT-5"},
      {"Asia/Kolkata", "Kolkata", "IST-5:30"},
      {"Asia/Dhaka", "Dhaka", "<+06>-6"},
      {"Asia/Bangkok", "Bangkok", "<+07>-7"},
      {"Australia/Perth", "Perth", "AWST-8"},
      {"Asia/Shanghai", "Shanghai", "CST-8"},
      {"Asia/Singapore", "Singapore", "<+08>-8"},
      {"Asia/Seoul", "Seoul", "KST-9"},
      {"Asia/Tokyo", "Tokyo", "JST-9"},
      {"Australia/Adelaide", "Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3"},
      {"Australia/Brisbane", "Brisbane", "AEST-10"},
      {"Australia/Sydney", "Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
      {"Pacific/Auckland", "Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
  };
  count = sizeof(zones) / sizeof(zones[0]);
  return zones;
}

/// The zone with the IANA name, or nullptr.
inline const TimeZone* findTimeZone(const std::string& name) {
  size_t count = 0;
  const TimeZone* zones = timeZones(count);
  for (size_t i = 0; i < count; ++i) {
    if (name == zones[i].name) return &zones[i];
  }
  return nullptr;
}

/// Sets the time zone of the C library (TZ), so that localtime() and the
/// system clock show the local time. False for an unknown zone.
inline bool applyTimeZone(const std::string& name) {
  const TimeZone* zone = findTimeZone(name);
  if (zone == nullptr) return false;
#if defined(_WIN32)
  _putenv_s("TZ", zone->posix);
  _tzset();
#else
  setenv("TZ", zone->posix, 1);
  tzset();
#endif
  return true;
}

/// "UTC+01:00" for the offset of the zone now (local time - UTC).
inline std::string utcOffsetText(time_t now = time(nullptr)) {
  struct tm local, utc;
#if defined(_WIN32)
  localtime_s(&local, &now);
  gmtime_s(&utc, &now);
#else
  localtime_r(&now, &local);
  gmtime_r(&now, &utc);
#endif
  // the difference of the two broken down times (they differ by less than a day)
  int minutes = (local.tm_hour - utc.tm_hour) * 60 + (local.tm_min - utc.tm_min);
  const int dayDiff = (local.tm_year - utc.tm_year) * 400 + local.tm_yday - utc.tm_yday;
  if (dayDiff > 0) minutes += 24 * 60;
  if (dayDiff < 0) minutes -= 24 * 60;
  char buf[16];
  const int a = minutes < 0 ? -minutes : minutes;
  snprintf(buf, sizeof(buf), "UTC%c%02d:%02d", minutes < 0 ? '-' : '+', a / 60, a % 60);
  return buf;
}

}  // namespace tinyos
