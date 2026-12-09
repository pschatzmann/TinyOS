#pragma once
/**
 * @file SystemInfo.h
 * @brief The system information of the Settings app: uptime, memory,
 * storage, CPU, display, loop rate and apps, as label / value lines.
 */
#include <stdio.h>

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "TinyOS/Core/Application.h"
#include "TinyOS/Core/Clock.h"
#if !defined(ARDUINO_ARCH_ESP32) && !defined(ESP32) && __has_include(<unistd.h>)
#include <unistd.h>
#define TINYOS_HAS_SYSCONF 1
#endif

namespace tinyos {

struct SystemInfo {
  using Line = std::pair<std::string, std::string>;

  /// Adds a line to the system information (About), e.g. the state of a
  /// service: `value` is called whenever the lines are shown (every second).
  static void addLine(const std::string& name, std::function<std::string()> value) {
    extra().push_back(std::make_pair(name, std::move(value)));
  }

  /// "1.5 MB", "320 KB", ...
  static std::string bytes(uint64_t n) {
    char buf[32];
    if (n >= 1024ull * 1024 * 1024) {
      snprintf(buf, sizeof(buf), "%.1f GB", n / (1024.0 * 1024 * 1024));
    } else if (n >= 1024ull * 1024) {
      snprintf(buf, sizeof(buf), "%.1f MB", n / (1024.0 * 1024));
    } else {
      snprintf(buf, sizeof(buf), "%u KB", static_cast<unsigned>(n / 1024));
    }
    return buf;
  }

  /// "2 d 3:04:05" / "3:04:05"
  static std::string duration(uint32_t ms) {
    const uint32_t s = ms / 1000;
    char buf[32];
    if (s >= 86400) {
      snprintf(buf, sizeof(buf), "%u d %u:%02u:%02u", static_cast<unsigned>(s / 86400),
               static_cast<unsigned>(s / 3600 % 24), static_cast<unsigned>(s / 60 % 60), static_cast<unsigned>(s % 60));
    } else {
      snprintf(buf, sizeof(buf), "%u:%02u:%02u", static_cast<unsigned>(s / 3600), static_cast<unsigned>(s / 60 % 60),
               static_cast<unsigned>(s % 60));
    }
    return buf;
  }

  /// "free of total"
  static std::string freeOf(uint64_t freeBytes, uint64_t total) { return bytes(freeBytes) + " free of " + bytes(total); }

  /// The lines of the system information.
  static std::vector<Line> lines(AppContext& context) {
    std::vector<Line> out;
    const SystemStats s = context.stats();
    out.push_back(Line("TinyOS", TINYOS_VERSION));
    out.push_back(Line("Uptime", duration(s.uptimeMs)));
    memory(out);
    uint64_t total = 0, used = 0;
    FileSystem* fs = context.fileSystem();
    if (fs == nullptr) {
      out.push_back(Line("Storage", "none"));
    } else if (fs->usage(total, used)) {
      out.push_back(Line("Storage", freeOf(total - used, total)));
    } else {
      out.push_back(Line("Storage", "available"));
    }
    cpu(out);
    char buf[48];
    tinygpu::LCDBoard& app = context.board();
    snprintf(buf, sizeof(buf), "%u x %u (apps %u x %u)", static_cast<unsigned>(s.displayWidth),
             static_cast<unsigned>(s.displayHeight), static_cast<unsigned>(app.width()), static_cast<unsigned>(app.height()));
    out.push_back(Line("Display", buf));
    snprintf(buf, sizeof(buf), "%.0f per second", s.updatesPerSecond);
    out.push_back(Line("Updates", buf));
    snprintf(buf, sizeof(buf), "%u apps, %u services", static_cast<unsigned>(s.apps), static_cast<unsigned>(s.services));
    out.push_back(Line("Installed", buf));
    for (auto& e : extra()) out.push_back(Line(e.first, e.second()));
    return out;
  }

 private:
  static std::vector<std::pair<std::string, std::function<std::string()>>>& extra() {
    static std::vector<std::pair<std::string, std::function<std::string()>>> lines;
    return lines;
  }

  static void memory(std::vector<Line>& out) {
#if defined(ESP32)
    out.push_back(Line("Heap", freeOf(ESP.getFreeHeap(), ESP.getHeapSize())));
    if (ESP.getPsramSize() > 0) out.push_back(Line("PSRAM", freeOf(ESP.getFreePsram(), ESP.getPsramSize())));
#elif defined(TINYOS_HAS_SYSCONF)
    const long page = sysconf(_SC_PAGESIZE);
    // the memory of this program (resident pages of /proc/self/statm)
    FILE* f = fopen("/proc/self/statm", "r");
    if (f != nullptr) {
      unsigned long size = 0, resident = 0;
      if (fscanf(f, "%lu %lu", &size, &resident) == 2) {
        out.push_back(Line("Memory", bytes(static_cast<uint64_t>(resident) * page) + " used by TinyOS"));
      }
      fclose(f);
    }
#if defined(_SC_AVPHYS_PAGES)
    const long phys = sysconf(_SC_PHYS_PAGES), avail = sysconf(_SC_AVPHYS_PAGES);
    if (phys > 0 && avail >= 0) {
      out.push_back(Line("RAM", freeOf(static_cast<uint64_t>(avail) * page, static_cast<uint64_t>(phys) * page)));
    }
#endif
#endif
  }

  static void cpu(std::vector<Line>& out) {
    char buf[64];
#if defined(ESP32)
    snprintf(buf, sizeof(buf), "%s, %u cores, %u MHz", ESP.getChipModel(), static_cast<unsigned>(ESP.getChipCores()),
             static_cast<unsigned>(ESP.getCpuFreqMHz()));
    out.push_back(Line("CPU", buf));
#elif defined(TINYOS_HAS_SYSCONF) && defined(_SC_NPROCESSORS_ONLN)
    snprintf(buf, sizeof(buf), "Desktop, %ld cores", sysconf(_SC_NPROCESSORS_ONLN));
    out.push_back(Line("CPU", buf));
#else
    (void)buf;
#endif
  }
};

}  // namespace tinyos
