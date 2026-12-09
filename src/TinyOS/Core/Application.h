#pragma once
#include <string>
#include <vector>

#include "TinyOS/Config.h"
#include "TinyOS/Core/AppRegistry.h"
#include "TinyOS/Core/Clock.h"
#include "TinyOS/Core/Settings.h"
#include "TinyOS/FS/FileSystem.h"
#include "TinyOS/Intent.h"
#include "TinyMaterialDesign/Wifi/WifiControl.h"

namespace tinyos {

/// Numbers of the running system (see the system information in Settings).
struct SystemStats {
  uint32_t uptimeMs = 0;
  float updatesPerSecond = 0;  ///< calls of TinyOS::update() (the main loop)
  size_t apps = 0;             ///< registered apps on the home screen
  size_t services = 0;         ///< background services
  size_t displayWidth = 0, displayHeight = 0;
};

/// An app in the list of recent apps: its name and its saved state.
struct RecentEntry {
  std::string app;
  Intent intent;
};

/**
 * @brief What the OS offers to the running app. Implemented by TinyOS.
 *
 * The navigation methods (launch(), open(), finish(), home(), ...) only
 * request the change: it is done by the OS at the start of the next
 * update(), after the calling app has returned. They are therefore safe to
 * call from any widget callback.
 */
class AppContext {
 public:
  virtual ~AppContext() = default;

  /// The display area of the app (between the status and the navigation bar,
  /// or the whole screen for full screen apps), with its own touch input.
  virtual tinygpu::LCDBoard& board() = 0;
  /// The storage, or nullptr if none was set (TinyOS::setFileSystem()).
  virtual FileSystem* fileSystem() = 0;
  virtual const AppRegistry& registry() const = 0;

  /// The system theme (colors and fonts) for the light or dark mode.
  virtual const Theme& theme() const = 0;
  virtual bool isDarkMode() const = 0;
  /// Switches the system theme. The running app is restarted with its saved state.
  virtual void setDarkMode(bool dark) = 0;

  /// Starts an app; the calling app is put on the back stack. False if there is
  /// no app with this name.
  virtual bool launch(const std::string& name, const Intent& intent = Intent()) = 0;
  /// Starts an app without a back stack (like switching apps in the recents).
  virtual bool switchTo(const std::string& name, const Intent& intent = Intent()) = 0;
  /// Opens a document with the app registered for its type. False if there is none.
  virtual bool open(const std::string& path) = 0;
  /// Closes the running app and returns to the previous one (or home).
  virtual void finish() = 0;
  /// Shows the home screen (the launcher).
  virtual void home() = 0;
  /// Shows the recent apps.
  virtual void showRecents() = 0;

  /// The recently used apps, the most recent first.
  virtual const std::vector<RecentEntry>& recents() const = 0;
  virtual void clearRecents() = 0;

  /// The WiFi of the device, or nullptr (see TinyOS::setWifi()).
  virtual tinymd::WifiControl* wifi() = 0;
  /// Numbers of the running system.
  virtual SystemStats stats() const = 0;

  /// The settings of the system and the apps (a JSON file of the storage).
  virtual Settings& settings() = 0;
  /// The name under which the running app is registered.
  virtual const std::string& appName() const = 0;

  /// The document the running app opened last ("" if none), e.g. to show it
  /// again when the app is started from the home screen.
  std::string lastDocument() { return settings().get(appName(), Settings::kLastDocument); }
  /// Stores the document the running app opened (see lastDocument()).
  void rememberDocument(const std::string& path) { settings().set(appName(), Settings::kLastDocument, path); }

  /// Shows the running app full screen (without the status and navigation
  /// bar), or with the bars again, e.g. for an immersive reading mode. Takes
  /// effect at the start of the next update() (see
  /// Application::onFullScreenChanged()); the app keeps it when it is shown
  /// again. Swipes from the left edge are not back then (only up from the
  /// bottom edge goes home), as the app uses its whole area.
  virtual void setFullScreen(bool fullScreen) = 0;
  /// True if the running app is shown full screen.
  virtual bool isFullScreen() const = 0;

  /// The selected time zone (IANA name, see TimeZones.h), "" for the default
  /// of the platform.
  virtual std::string timeZone() const = 0;
  /// Selects the time zone (stored in the settings). False if it is unknown.
  virtual bool setTimeZone(const std::string& name) = 0;

  /// Switches the screen off and lets the device sleep now (as after the
  /// idle time; a touch wakes it). Without power saving only the screen goes off.
  virtual void sleepNow() = 0;
  /// Shuts the system down (TinyOS::onShutdown; default: deep sleep without a
  /// wake-up source on the ESP32, the end of the program elsewhere).
  virtual void shutdown() = 0;

  /// True if the system has power saving (TinyOS::setSleep()).
  virtual bool hasPowerSaving() const = 0;
  /// The time without a touch until the screen goes off and the device
  /// sleeps, in ms (0 = never).
  virtual uint32_t sleepAfterMs() const = 0;
  /// Sets the time until the device sleeps (stored in the settings; 0 = never).
  virtual void setSleepAfterMs(uint32_t ms) = 0;

  /// The current time (see TinyOS::clock).
  virtual bool now(ClockTime& out) = 0;
  /// Redraws the status and the navigation bar.
  virtual void invalidateSystemBars() = 0;
};

/**
 * @brief Base class of all apps.
 *
 * Only the app on the screen exists: the OS creates it with the factory of
 * its AppInfo, calls begin(), then update() from every loop(), and deletes it
 * when another app is shown. Before that it calls saveState() and end().
 *
 * Most apps derive from ScreenApplication, which provides a TinyMaterialDesign
 * screen. Apps that bring their own tinymd::App (or that draw on their own)
 * derive from Application and use context.board() as their display.
 */
class Application {
 public:
  virtual ~Application() = default;

  /// Starts the app. intent tells why (see Intent). Return false if the app
  /// cannot run: the OS then returns to the previous app.
  virtual bool begin(AppContext& context, const Intent& intent) = 0;
  /// Called from every loop() while the app is on the screen.
  virtual void update() = 0;
  /// Called before the app is deleted.
  virtual void end() {}
  /// The back button: return true if the app handled it (e.g. went up a
  /// folder or closed a dialog), false to close the app.
  virtual bool onBack() { return false; }
  /// Stores what is needed to restore the app in intent (see Intent).
  virtual void saveState(Intent& intent) { (void)intent; }
  /// The app was switched to or from full screen while it runs (see
  /// AppContext::setFullScreen()): board() has the new size. Return true if
  /// the app adapted itself; false restarts it with its saved state.
  virtual bool onFullScreenChanged(bool fullScreen) {
    (void)fullScreen;
    return false;
  }
  /// True while the device must not go to sleep (e.g. a video is playing),
  /// see TinyOS::setSleep().
  virtual bool keepAwake() const { return false; }
  /// The screen that a keyboard and the mouse wheel go to (TinyOS::addInput()),
  /// nullptr if the app has none: then the keys go to the on-screen keyboard
  /// that is shown, and the wheel does nothing.
  virtual tinymd::Screen<RGB>* inputScreen() { return nullptr; }
};

}  // namespace tinyos
