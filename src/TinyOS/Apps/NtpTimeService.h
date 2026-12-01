#pragma once
/**
 * @file NtpTimeService.h
 * @brief The time of the system from NTP (Arduino-TimeServices, TinyNTP):
 * the NTP sources, the NTP server, the Time app and the clock of TinyOS.
 * Needs https://github.com/pschatzmann/Arduino-TimeServices and
 * https://github.com/pschatzmann/TinyNTP.
 */
#include <WiFi.h>
#include <stdlib.h>
#include <time.h>

#include <atomic>
#include <string>
#if !defined(ESP32)
#include <thread>
#endif

#include "TinyOS/Apps/TimeApp.h"
#include "WiFiUdp.h"

namespace tinyos {

/**
 * @brief Keeps the time of the system with NTP while the WiFi is connected.
 *
 * install() starts the time engine (a TinyOS service, whichever app is
 * shown), the NTP server, the Time app and a background task for the NTP
 * queries (they block: a FreeRTOS task with a larger stack on the ESP32, a
 * thread on the desktop). The clock of TinyOS (status bar, launcher,
 * calendar, alarms) follows the NTP time once it is synchronized, else the
 * system clock; time() / gettimeofday() are set as well. The time zone of
 * Settings and the one of the Time app are kept the same.
 *
 * @code
 *   static tinyos::NtpTimeService ntpTime;  // lives as long as the system
 *   ntpTime.install(os);
 *   // after a sleep: ntpTime.checkTime();
 * @endcode
 *
 * Define TINYOS_NO_NTP_QUERIES for a system without network (e.g. tests).
 * The environment variable TS_NTP_PORT selects another port for the server.
 */
class NtpTimeService {
 public:
  /// A system time before 2024-01-01 was never set.
  static constexpr time_t kValidTime = 1704067200;

  NtpTimeService() : sources_(engine_), publisher_(engine_) {}
  NtpTimeService(const NtpTimeService&) = delete;
  NtpTimeService& operator=(const NtpTimeService&) = delete;
  ~NtpTimeService() { stop(); }

  /// Starts the engine, the NTP server on serverPort (ports below 1024 need
  /// privileges on the desktop), the Time app and the NTP queries.
  void install(TinyOS& os, uint16_t serverPort = 123) {
    os_ = &os;
    time_services::SystemConfig cfg = time_services::defaultConfig();
    cfg.ntpServer.enabled = true;
    cfg.ntpServer.listenPort = serverPort;
    const char* port = getenv("TS_NTP_PORT");
    if (port != nullptr && atoi(port) > 0 && atoi(port) < 65536) cfg.ntpServer.listenPort = static_cast<uint16_t>(atoi(port));
    // time() / gettimeofday() of the device follow the NTP time as well
    cfg.stepSystemClock = true;
    engine_.begin(cfg);
    engine_.setBluetoothAvailable(false);

    // the time of the engine once NTP is synchronized (WiFi connected), the
    // system clock until then; both in the time zone of Settings
    os.clock = [this](ClockTime& out) {
      if (!engine_.status().synced) return systemClock(out);
      clockFromUtc(static_cast<time_t>(engine_.nowMs() / 1000.0), out);
      return true;
    };
    // one time zone: Settings > Time zone and the settings of the Time app.
    // engineZone_ is the zone of the engine as last synchronized: only a zone
    // that was changed in the Time app is given to the system (not e.g. its
    // default "UTC" when another setting of the Time app is changed)
    engineZone_ = cfg.timeZone;
    os.onTimeZoneChanged = [this](const std::string& name) {
      time_services::SystemConfig config = engine_.config();
      if (name == config.timeZone) return;
      snprintf(config.timeZone, sizeof(config.timeZone), "%s", name.c_str());
      engineZone_ = config.timeZone;
      engine_.setConfig(config);
    };
    TimeApp::onSettingsChanged() = [this](const time_services::SystemConfig& config, bool) {
      if (engineZone_ == config.timeZone) return;
      engineZone_ = config.timeZone;
      // zones that Settings does not list stay in the Time app only
      if (os_->timeZone() != config.timeZone) os_->setTimeZone(config.timeZone);
    };

    TimeApp::install(os, engine_);  // the WiFi of the system
    os.addService([this]() { publisher_.process(); });

    engine_.setNetworkAvailable(false);  // until the NTP task saw the WiFi
    start();
  }

  /// Has NTP set the time again at once if it is invalid (not set or not
  /// synchronized), e.g. after the device slept.
  void checkTime() {
    if (time(nullptr) < kValidTime || !engine_.status().synced) resync_ = true;
  }

  time_services::TimeEngine& engine() { return engine_; }

 private:
  time_services::TimeEngine engine_;
  time_services::NtpSources<WiFiUDP> sources_;
  time_services::NtpPublisher<WiFiUDP> publisher_;
  TinyOS* os_ = nullptr;
  std::string engineZone_;
  std::atomic<bool> resync_{false};  // see checkTime()
#if !defined(ESP32)
  std::atomic<bool> running_{false};
  std::thread thread_;
#endif

  /// One round of the NTP queries (they block): with the network of the WiFi.
  void update() {
    // a network that comes back (false -> true) makes the engine poll every server at once
    if (resync_.exchange(false)) engine_.setNetworkAvailable(false);
    engine_.setNetworkAvailable(WiFi.status() == WL_CONNECTED);
    sources_.update();
    delay(100);
  }

  /// Runs the NTP queries in the background.
  void start() {
#if defined(TINYOS_NO_NTP_QUERIES)
    engine_.setNetworkAvailable(false);
#elif defined(ESP32)
    xTaskCreatePinnedToCore(
        [](void* self) {
          for (;;) static_cast<NtpTimeService*>(self)->update();
        },
        "ntp", 6144, this, 1, nullptr, 0);
#else
    running_ = true;
    thread_ = std::thread([this]() {
      while (running_) update();
    });
#endif
  }

  void stop() {
#if !defined(ESP32)
    running_ = false;
    if (thread_.joinable()) thread_.join();
#endif
  }
};

}  // namespace tinyos
