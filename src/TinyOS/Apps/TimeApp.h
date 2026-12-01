#pragma once
/**
 * @file TimeApp.h
 * @brief The time server of Arduino-TimeServices (TimeServicesApp) as a TinyOS app.
 * Needs https://github.com/pschatzmann/Arduino-TimeServices and TinyNTP
 * (TinyCTS and NimBLE-Arduino for Bluetooth on the ESP32).
 */
#include <functional>
#include <memory>

// TimeServices.h first: the Arduino library discovery finds a library by its top level header
#include "TimeServices.h"
#include "TinyOS/Core/Application.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/UI/SystemTheme.h"

namespace tinyos {

/**
 * @brief Time: gathers the time from NTP servers, a GNSS receiver and
 * Bluetooth LE peers, combines it into one clock estimate and serves it over
 * NTP and Bluetooth LE. The GUI has the tabs Clock, Sources, Publish, Metrics
 * and Settings.
 *
 * The TimeEngine and its sources and publishers live in the sketch, so the
 * clock keeps running and serving while other apps are shown; only the GUI is
 * created when the app is opened. install() adds a service that ticks the
 * engine; the sketch adds its sources and publishers:
 *
 *   time_services::TimeEngine engine;
 *   time_services::NtpSources<WiFiUDP> ntpSources(engine);
 *   time_services::NtpPublisher<WiFiUDP> ntpPublisher(engine);
 *
 *   engine.begin(time_services::defaultConfig());
 *   tinyos::TimeApp::install(os, engine);
 *   os.addService([] { ntpPublisher.process(); });
 *   // ntpSources.update() blocks while it queries: run it in its own task/thread
 */
class TimeApp : public Application {
 public:
  static constexpr const char* kName = "Time";
  using Engine = time_services::TimeEngine;
  using Gui = time_services::TimeServicesApp<RGB>;

  /// Registers the app and the service that ticks the engine. wifi
  /// (optional): adds the WiFi page to the menu of the app.
  static AppInfo& install(TinyOS& os, Engine& engine, tinymd::WifiControl* wifi = nullptr,
                          const char* name = kName) {
    engineRef() = &engine;
    wifiRef() = wifi;
    // call install() once per TinyOS: the service ticks the engine
    os.addService([]() {
      if (engineRef() != nullptr) engineRef()->tick();
    });
    return os.registerApp<TimeApp>(name, icons::clock).setColor(0x3949AB);
  }

  /// Called (debounced by the GUI) when the user changed a setting, e.g. to store it.
  static std::function<void(const time_services::SystemConfig& config, bool dark)>& onSettingsChanged() {
    static std::function<void(const time_services::SystemConfig&, bool)> callback;
    return callback;
  }

  bool begin(AppContext& context, const Intent&) override {
    if (engineRef() == nullptr) return false;
    context_ = &context;
    gui_.reset(new Gui(context.board(), *engineRef()));
    // the system sets the theme (Settings) and the services keep running: no
    // "Dark theme" and no "Shut down" in the menu
    gui_->themeInMenu = false;
    gui_->onSettingsChanged = [](const time_services::SystemConfig& config, bool dark) {
      if (onSettingsChanged()) onSettingsChanged()(config, dark);
    };
    // the WiFi given to install(), else the WiFi of the system
    tinymd::WifiControl* wifi = wifiRef() != nullptr ? wifiRef() : context.wifi();
    if (wifi != nullptr) gui_->setWifi(*wifi);
    gui_->begin(context.isDarkMode());
    applyFonts();
    return true;
  }

  void update() override {
    applyFonts();  // again after the app switched its own light / dark theme
    gui_->update();
  }

  /// The TinyFonts typography of the app (default: compactTypography(), as the
  /// app is laid out for TinyGPU's small bitmap fonts).
  static tinymd::Typography<RGB>& typography() {
    static tinymd::Typography<RGB> fonts = compactTypography();
    return fonts;
  }

  Gui* gui() { return gui_.get(); }

 private:
  AppContext* context_ = nullptr;
  std::unique_ptr<Gui> gui_;

  /// TimeServicesApp builds its themes with TinyGPU's bitmap fonts: its screen
  /// gets the TinyFonts typography instead (the colors of the app are kept).
  void applyFonts() {
    tinymd::Screen<RGB>& screen = gui_->app().screen();
    if (screen.theme().typography.body == typography().body && screen.theme().typography.title == typography().title)
      return;
    Theme theme = screen.theme();
    theme.typography = typography();
    screen.setTheme(theme);
  }

  static Engine*& engineRef() {
    static Engine* engine = nullptr;
    return engine;
  }
  static tinymd::WifiControl*& wifiRef() {
    static tinymd::WifiControl* wifi = nullptr;
    return wifi;
  }
};

}  // namespace tinyos
