#pragma once
/**
 * @file DefaultWifi.h
 * @brief The WiFi of the platform for TinyOS (Settings > WiFi, the status
 * bar, the time services).
 */
#include "TinyOS/Config.h"
#if defined(ESP32)
#include "TinyMaterialDesign/Wifi/WifiEsp32.h"
#endif

namespace tinyos {

/**
 * @brief The WiFi of the device: on the ESP32 the real one (scan, login,
 * stored credentials); elsewhere (the Arduino-Emulator has no scan) simulated
 * networks (password "demo"), connected as "Desktop" (the network of the
 * computer).
 *
 * @code
 *   static tinyos::DefaultWifi wifi;
 *   wifi.begin();
 *   os.setWifi(wifi.control());
 *   // after a sleep: wifi.reconnect();
 * @endcode
 */
class DefaultWifi {
 public:
  /// Connects with the stored credentials (ESP32, if any) / as "Desktop".
  void begin() {
#if defined(ESP32)
    wifi_.begin();
#else
    wifi_.setConnected("Desktop");
#endif
  }

  /// Connects again if the connection was lost (e.g. while the device slept)
  /// and credentials are stored.
  void reconnect() {
    using State = tinymd::WifiControl::State;
    const State state = wifi_.state();
    if ((state == State::kDisconnected || state == State::kFailed) && wifi_.hasCredentials()) begin();
  }

  /// The WiFi for TinyOS::setWifi().
  tinymd::WifiControl& control() { return wifi_; }

 private:
#if defined(ESP32)
  tinymd::Esp32Wifi wifi_;
#else
  tinymd::SimulatedWifi wifi_;
#endif
};

}  // namespace tinyos
