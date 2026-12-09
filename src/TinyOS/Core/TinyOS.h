#pragma once
#include <stdio.h>
#include <stdlib.h>
#if defined(ESP32)
#include "esp_sleep.h"
#endif

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "TinyOS/Apps/LauncherApp.h"
#include "TinyOS/Apps/RecentsApp.h"
#include "TinyOS/Apps/WifiApp.h"
#include "TinyOS/Core/AppRegistry.h"
#include "TinyOS/Core/PointerDisplay.h"
#include "TinyOS/Core/Application.h"
#include "TinyOS/Core/TimeZones.h"
#include "TinyOS/Core/ViewportBoard.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/UI/SystemBars.h"
#include "TinyOS/UI/SystemTheme.h"

namespace tinyos {

/**
 * @brief A small Android like app system on a TinyGPU LCDBoard.
 *
 * The screen has a status bar (time, WiFi, battery) at the top and a
 * navigation bar (back, home, recent apps) at the bottom. In between runs
 * one app at a time. The first screen is the launcher ("Home"), which shows
 * an icon for every registered app.
 *
 *   tinygpu::LCDBoardDesktopSDL board(320, 480);
 *   tinyos::TinyOS os(board);
 *   tinyos::PosixFileSystem storage("/home/me/tinyos");
 *
 *   void setup() {
 *     os.setFileSystem(storage);
 *     os.registerApp<HelloApp>("Hello", tinyos::icons::file).setColor(0x43A047);
 *     os.begin();
 *   }
 *   void loop() { os.update(); }
 *
 * Apps are registered with a name, an icon and a factory (see AppInfo for
 * the options). Only the app on the screen exists: it is created when it is
 * shown and deleted when another app is shown. Its state is kept in an
 * Intent (see Application::saveState()) for the back stack and the list of
 * recent apps.
 *
 * Navigation:
 * - Back: Application::onBack(); if the app does not handle it, the app is
 *   closed and the previous app of the back stack (or home) is shown.
 * - Home: shows the launcher and clears the back stack.
 * - Recents: the list of recently used apps; pressed again, it switches to
 *   the last app.
 * Full screen apps (AppInfo::setFullScreen()) have no bars: a swipe from the
 * left edge to the right is back, a swipe up from the bottom edge is home.
 * An app that went full screen itself (setFullScreen(true), e.g. a book or a
 * video) leaves it again with a swipe down from the top edge.
 *
 * Documents are opened by type: open(path) starts the app that is registered
 * for the extension of the file (AppInfo::setFileTypes(), associate()).
 *
 * Background work (e.g. feeding audio to an engine) can be added with
 * addService(): services run in every update(), whichever app is shown.
 */
class TinyOS : public AppContext {
 public:
  /// Name of the built-in launcher.
  static constexpr const char* kHome = "Home";
  /// Name of the built-in list of recent apps.
  static constexpr const char* kRecents = "Recents";
  /// Name of the built-in WiFi page (launch it to choose a network).
  static constexpr const char* kWifi = "WiFi";

  /// board must be fully constructed and outlive the OS.
  explicit TinyOS(tinygpu::LCDBoard& board) : board_(board), pointer_(board.display()), viewport_(board, pointer_) {}

  ~TinyOS() override { closeCurrent(); }

  // ---- setup -----------------------------------------------------------------

  /// Registers an app (see AppInfo for the options that can be chained).
  AppInfo& registerApp(const char* name, IconPainter icon, AppFactory factory) {
    return registry_.add(name, icon, std::move(factory));
  }

  /// Registers an app class with a default constructor.
  template <class T>
  AppInfo& registerApp(const char* name, IconPainter icon) {
    return registry_.add<T>(name, icon);
  }

  /// Opens files with the extensions (e.g. ".log,.cfg") with the app.
  void associate(const char* extensions, const char* appName) { registry_.associate(extensions, appName); }

  /// The storage of the apps (the file browser, editor, ...) and of the
  /// settings (settingsPath). Must outlive the OS.
  void setFileSystem(FileSystem& fs, const char* settingsPath = "/.tinyos/settings.json") {
    fileSystem_ = &fs;
    settingsPath_ = settingsPath != nullptr ? settingsPath : "";
  }

  /// The WiFi of the device (optional): Settings shows it and opens the WiFi
  /// page, the status bar shows the connection (unless wifiLevel is set).
  void setWifi(tinymd::WifiControl& wifi) { wifi_ = &wifi; }

  /// Replaces the home app (default: the built-in launcher).
  void setHomeApp(const char* name) { homeApp_ = name; }

  /// Adds a background task that is called from every update().
  void addService(std::function<void()> service) { services_.push_back(std::move(service)); }

  // ---- power saving -------------------------------------------------------------

  /// Power saving: after idleMs without a touch (and without a wake lock) the
  /// screen is switched off (onScreen(false)) and sleep(maxMs) is called from
  /// every update() until a touch or an event wakes the device: the handler
  /// sleeps at most maxMs (e.g. light sleep with arduino-lowpower). maxMs is
  /// the time until the next event of the wake-up sources (alarm, timer),
  /// limited to maxSleepMs: without a touch interrupt the touch is checked
  /// between the sleeps, so keep maxSleepMs short then (e.g. 250).
  /// idleMs is the default: the time selected in Settings (stored in the
  /// settings, see setSleepAfterMs()) replaces it.
  void setSleep(std::function<void(uint32_t maxMs)> sleep, uint32_t idleMs = 60000, uint32_t maxSleepMs = 250) {
    sleep_ = std::move(sleep);
    idleMs_ = idleMs;
    maxSleepMs_ = maxSleepMs;
    loadSleepAfter();
  }
  /// Switches the screen on / off (e.g. the backlight) for the power saving.
  std::function<void(bool on)> onScreen;
  /// Shuts the system down (Settings > Shutdown, AppContext::shutdown()).
  /// Default: deep sleep without a wake-up source on the ESP32 (the reset
  /// button starts it again), exit() elsewhere.
  std::function<void()> onShutdown;
  /// While a wake lock returns true the device does not go to sleep (e.g.
  /// music is playing).
  void addWakeLock(std::function<bool()> lock) { wakeLocks_.push_back(std::move(lock)); }

  /// Adds a mouse and keyboard, e.g. tinymd::TinyHIDInput (TinyHID: USB,
  /// BLE, ...). The pointer moves over the whole display (the bars too): a
  /// click is a tap, a drag with the button held a swipe; the wheel scrolls
  /// the app under the pointer, the keys type into the text field being
  /// edited. The pointer is drawn on top of everything (this needs a copy of
  /// the display in RAM: with the first input). A mouse that moves wakes the
  /// screen. `input` must outlive the OS; at most one pointer is drawn (the
  /// last input added).
  void addInput(tinymd::InputExtension<RGB>& input) {
    inputs_.push_back(&input);
    pointer_.setOverlay(&input);
  }
  /// False if the copy of the display for the pointer could not be allocated
  /// (the pointer is then not drawn; clicks work).
  bool canDrawPointer() const { return !pointer_.failed(); }
  /// A wake-up source returns the milliseconds until it needs the device
  /// again (e.g. the next alarm); the sleeps end in time for it. 0: the device
  /// is needed now and does not sleep (the screen still goes off).
  void addWakeupSource(std::function<uint32_t()> msUntil) { wakeupSources_.push_back(std::move(msUntil)); }
  /// Switches the screen on again (e.g. when an alarm rings).
  void wakeUp() {
    lastActivityMs_ = millisNow();
    if (!screenOff_) return;
    screenOff_ = false;
    statusDirty_ = navDirty_ = true;
    if (onScreen) onScreen(true);
  }
  /// False while the device sleeps with the screen off.
  bool isScreenOn() const { return !screenOff_; }
  /// The time the device may sleep now (see setSleep()).
  uint32_t sleepBudgetMs() {
    uint32_t ms = maxSleepMs_;
    for (auto& source : wakeupSources_) ms = std::min(ms, source());
    return ms;
  }

  /// Optional: battery level in percent for the status bar (-1: not shown).
  std::function<int()> batteryLevel;
  /// Optional: WiFi signal 0..4 for the status bar (-1: not shown).
  std::function<int()> wifiLevel;
  /// The clock of the status bar and the launcher (default: systemClock()).
  std::function<bool(ClockTime&)> clock = systemClock;
  /// Called when the user switched the dark mode (e.g. to store the setting).
  std::function<void(bool dark)> onDarkModeChanged;
  /// Called when the time zone was selected (and from begin() with the stored
  /// one), e.g. to give it to other clocks.
  std::function<void(const std::string& name)> onTimeZoneChanged;

  /// Starts the board and shows the home screen. Returns false if the board
  /// reported an error (the system runs anyway). darkMode is used unless the
  /// settings have stored one.
  bool begin(bool darkMode = false) {
    dark_ = darkMode;
    if (fileSystem_ != nullptr && !settingsPath_.empty()) {
      settings_.begin(fileSystem_, settingsPath_);
      if (settings_.hasDarkMode()) dark_ = settings_.darkMode();
      const std::string zone = settings_.get(kSystem, kTimeZoneKey);
      if (applyTimeZone(zone)) {
        timeZone_ = zone;
        if (onTimeZoneChanged) onTimeZoneChanged(zone);
      }
      loadSleepAfter();
    }
    theme_ = systemTheme(dark_);
    if (registry_.find(kHome) == nullptr) {
      registry_.add<LauncherApp>(kHome, icons::navHome).setHidden();
    }
    if (registry_.find(kRecents) == nullptr) {
      registry_.add<RecentsApp>(kRecents, icons::recents).setHidden();
    }
    if (registry_.find(kWifi) == nullptr) {
      registry_.add<WifiApp>(kWifi, icons::settings).setHidden();
    }
    // like tinymd::App: a part that fails (e.g. the touch controller) does not stop the system
    const bool ok = board_.begin();
    if (!ok) log("TinyOS: the board reported an error in begin()");
    bars_.begin(board_, pointer_, TINYOS_STATUS_BAR_HEIGHT, TINYOS_NAV_BAR_HEIGHT);
    bars_.setTheme(theme_);
    began_ = true;
    lastActivityMs_ = millisNow();
    request(Command::kHome);
    return ok;
  }

  /// Call from loop(): runs the pending navigation, the touch input, the
  /// services and the app on the screen, and redraws the bars.
  void update() {
    if (!began_) return;
    runPending();
    if (!current_) startApp(homeApp_, Intent());
    const uint32_t now = millisNow();
    pollInputs(now);
    pollTouch();
    if (wasTouched_) {
      if (screenOff_) {
        // the touch that wakes the device is not given to the app
        wakeUp();
        swallowTouch();
      }
      lastActivityMs_ = now;
    }
    countUpdate();
    for (auto& service : services_) service();
    if (screenOff_) {
      // a wake-up source that needs the device now (0, e.g. a phone that must hear its calls): the screen
      // stays off, but the device does not sleep
      const uint32_t budget = sleep_ ? sleepBudgetMs() : 0;
      if (budget > 0) sleep_(budget);
      return;
    }
    if (current_) current_->update();
    drawBars();
    // the mouse pointer moved: two small writes (and the device stays awake)
    if (pointer_.update()) lastActivityMs_ = now;
    // sleepNow(): once the finger is lifted (the touch would wake it again)
    if (sleepRequested_ && !wasTouched_) {
      sleepRequested_ = false;
      screenOff_ = true;
      if (onScreen) onScreen(false);
      return;
    }
    // a fresh time: a service or the app may have called wakeUp() after `now` was taken
    if (sleep_ && idleMs_ > 0 && millisNow() - lastActivityMs_ >= idleMs_ && !awake()) {
      screenOff_ = true;
      if (onScreen) onScreen(false);
    }
  }

  // ---- AppContext -------------------------------------------------------------

  tinygpu::LCDBoard& board() override { return viewport_; }
  FileSystem* fileSystem() override { return fileSystem_; }
  const AppRegistry& registry() const override { return registry_; }
  AppRegistry& registry() { return registry_; }
  const Theme& theme() const override { return theme_; }
  bool isDarkMode() const override { return dark_; }

  void setDarkMode(bool dark) override {
    if (dark == dark_) return;
    dark_ = dark;
    theme_ = systemTheme(dark_);
    bars_.setTheme(theme_);
    settings_.setDarkMode(dark_);
    statusDirty_ = navDirty_ = true;
    if (onDarkModeChanged) onDarkModeChanged(dark_);
    if (current_) request(Command::kRestart);
  }

  void setFullScreen(bool fullScreen) override { pendingFullScreen_ = fullScreen ? 1 : 0; }
  bool isFullScreen() const override { return fullScreen_; }

  std::string timeZone() const override { return timeZone_; }

  bool setTimeZone(const std::string& name) override {
    if (!applyTimeZone(name)) return false;
    timeZone_ = name;
    settings_.set(kSystem, kTimeZoneKey, name);
    statusDirty_ = true;  // the clock of the status bar
    if (onTimeZoneChanged) onTimeZoneChanged(name);
    return true;
  }

  void sleepNow() override { sleepRequested_ = true; }

  void shutdown() override {
    if (current_) {  // the state of the app (e.g. its document) is kept
      Intent state = currentIntent_;
      current_->saveState(state);
    }
    if (onShutdown) {
      onShutdown();
      return;
    }
    if (onScreen) onScreen(false);
#if defined(ESP32)
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_deep_sleep_start();
#else
    exit(0);
#endif
  }

  bool hasPowerSaving() const override { return static_cast<bool>(sleep_); }
  uint32_t sleepAfterMs() const override { return idleMs_; }
  void setSleepAfterMs(uint32_t ms) override {
    idleMs_ = ms;
    lastActivityMs_ = millisNow();  // counts from now
    settings_.set(kSystem, kSleepAfterKey, std::to_string(ms / 1000));
  }

  bool launch(const std::string& name, const Intent& intent = Intent()) override {
    if (registry_.find(name) == nullptr) return false;
    request(Command::kLaunch, name, intent);
    return true;
  }

  bool switchTo(const std::string& name, const Intent& intent = Intent()) override {
    if (registry_.find(name) == nullptr) return false;
    request(Command::kSwitch, name, intent);
    return true;
  }

  bool open(const std::string& path) override {
    const AppInfo* info = registry_.findForFile(path);
    if (info == nullptr) return false;
    return launch(info->name, Intent::view(path));
  }

  void finish() override { request(Command::kFinish); }
  void home() override { request(Command::kHome); }
  void showRecents() override {
    if (currentName_ == kRecents) {
      // pressed twice: back to the last app
      if (!recents_.empty()) request(Command::kSwitch, recents_.front().app, recents_.front().intent);
      return;
    }
    request(Command::kLaunch, kRecents, Intent());
  }

  /// The back button: the app handles it, or it is closed.
  void back() {
    if (current_ && current_->onBack()) return;
    request(Command::kFinish);
  }

  const std::vector<RecentEntry>& recents() const override { return recents_; }
  void clearRecents() override { recents_.clear(); }
  void invalidateSystemBars() override { statusDirty_ = navDirty_ = true; }
  Settings& settings() override { return settings_; }
  tinymd::WifiControl* wifi() override { return wifi_; }
  SystemStats stats() const override {
    SystemStats s;
    s.uptimeMs = millisNow();
    s.updatesPerSecond = updatesPerSecond_;
    s.apps = registry_.launcherApps().size();
    s.services = services_.size();
    s.displayWidth = board_.width();
    s.displayHeight = board_.height();
    return s;
  }
  const std::string& appName() const override { return currentName_; }
  bool now(ClockTime& out) override { return clock ? clock(out) : systemClock(out); }

  // ---- state -----------------------------------------------------------------------

  /// The app on the screen (nullptr before the first update()).
  Application* currentApp() { return current_.get(); }
  /// The name of the app on the screen.
  const std::string& currentAppName() const { return currentName_; }
  /// Number of apps on the back stack.
  size_t backStackSize() const { return backStack_.size(); }
  /// The display area of the apps.
  ViewportBoard& viewport() { return viewport_; }

 private:
  enum class Command { kNone, kLaunch, kSwitch, kFinish, kHome, kRestart };
  enum class TouchOwner { kNone, kApp, kStatusBar, kNavBar, kEdgeLeft, kEdgeBottom, kEdgeTop };

  struct Pending {
    Command command = Command::kNone;
    std::string app;
    Intent intent;
  };

  tinygpu::LCDBoard& board_;
  PointerDisplay pointer_;  // every write to the panel: draws the mouse pointer of addInput()
  ViewportBoard viewport_;
  std::vector<tinymd::InputExtension<RGB>*> inputs_;  // addInput(): mice and keyboards
  tinymd::Screen<RGB> noScreen_;  // the screen of the inputs if the app has none
  tinymd::Bounds lastPointer_;     // where the pointer was (pollInputs())
  AppRegistry registry_;
  FileSystem* fileSystem_ = nullptr;
  std::string settingsPath_;
  Settings settings_;
  tinymd::WifiControl* wifi_ = nullptr;
  // power saving
  std::function<void(uint32_t)> sleep_;
  uint32_t idleMs_ = 60000, maxSleepMs_ = 250, lastActivityMs_ = 0;
  bool screenOff_ = false;
  bool sleepRequested_ = false;  // see sleepNow()
  std::vector<std::function<bool()>> wakeLocks_;
  std::vector<std::function<uint32_t()>> wakeupSources_;
  uint32_t updates_ = 0, updatesStartMs_ = 0;
  float updatesPerSecond_ = 0;
  SystemBars bars_;
  Theme theme_ = systemTheme(false);
  bool dark_ = false;
  bool began_ = false;
  std::string homeApp_ = kHome;
  std::string timeZone_;  // "" = the default of the platform
  static constexpr const char* kSystem = "system";  // the settings of the system
  static constexpr const char* kTimeZoneKey = "timeZone";
  static constexpr const char* kSleepAfterKey = "sleepAfter";  // seconds, 0 = never

  /// The sleep time of the settings (if one was stored) replaces the default.
  void loadSleepAfter() {
    const std::string s = settings_.get(kSystem, kSleepAfterKey);
    if (!s.empty()) idleMs_ = static_cast<uint32_t>(strtoul(s.c_str(), nullptr, 10)) * 1000;
  }
  Intent homeState_;  // the saved state of the home screen (e.g. its scroll position)

  std::unique_ptr<Application> current_;
  std::string currentName_;
  Intent currentIntent_;
  bool fullScreen_ = false;
  bool immersive_ = false;      // the running app asked for full screen (setFullScreen())
  int pendingFullScreen_ = -1;  // setFullScreen() for the next update: -1 none, 0 or 1
  std::vector<std::string> immersiveApps_;  // the apps that are full screen by setFullScreen()
  std::vector<std::string> startedApps_;    // the apps that were started (see AppInfo::immersive)
  std::vector<RecentEntry> backStack_;
  std::vector<RecentEntry> recents_;
  std::vector<std::function<void()>> services_;
  Pending pending_;

  // touch
  TouchOwner owner_ = TouchOwner::kNone;
  bool wasTouched_ = false;
  int missedPolls_ = 0;  // polls without a touch while touched (see pollTouch())
  tinygpu::Point start_, last_;
  int navPressed_ = SystemBars::kNone;

  // bars
  bool statusDirty_ = true;
  bool navDirty_ = true;
  int lastMinute_ = -1;
  int lastDate_ = -2;  // the date shown: -1 none, -2 not drawn yet
  int lastBattery_ = -2;
  int lastWifi_ = -2;

  static void log(const char* msg) {
#if defined(ARDUINO)
    Serial.println(msg);
#else
    fprintf(stderr, "%s\n", msg);
#endif
  }

  /// True if something keeps the device awake.
  bool awake() {
    if (current_ && current_->keepAwake()) return true;
    for (auto& lock : wakeLocks_)
      if (lock()) return true;
    return false;
  }

  /// The running touch is not given to anybody (it woke the device).
  void swallowTouch() {
    owner_ = TouchOwner::kNone;
    navPressed_ = SystemBars::kNone;
    viewport_.viewportTouch().set(false, tinygpu::Point());
  }

  /// Measures the calls of update() per second.
  void countUpdate() {
    ++updates_;
    const uint32_t now = millisNow();
    if (updatesStartMs_ == 0) updatesStartMs_ = now;
    if (now - updatesStartMs_ >= 1000) {
      updatesPerSecond_ = updates_ * 1000.0f / (now - updatesStartMs_);
      updates_ = 0;
      updatesStartMs_ = now;
    }
  }

  /// The status bar: WiFi bars from the WiFi of the device, -1 without one.
  int wifiStatusLevel() {
    if (wifiLevel) return wifiLevel();
    if (wifi_ == nullptr) return -1;
    switch (wifi_->state()) {
      case tinymd::WifiControl::State::kConnected:
        return 4;
      case tinymd::WifiControl::State::kConnecting:
        return 2;
      default:
        return 0;
    }
  }

  // ---- navigation ------------------------------------------------------------------

  /// Navigation is done at the start of the next update(), when no app code is
  /// on the call stack. The last request of a frame wins.
  void request(Command command, const std::string& app = "", const Intent& intent = Intent()) {
    pending_.command = command;
    pending_.app = app;
    pending_.intent = intent;
  }

  void runPending() {
    if (pendingFullScreen_ >= 0) {
      const bool full = pendingFullScreen_ == 1;
      pendingFullScreen_ = -1;
      applyImmersive(full);
    }
    const Pending p = pending_;
    pending_ = Pending();
    switch (p.command) {
      case Command::kNone:
        break;
      case Command::kLaunch:
        // the home screen is never stacked: back from an app started there goes home anyway
        if (current_ && currentName_ != homeApp_ && currentName_ != kRecents) {
          RecentEntry entry{currentName_, currentIntent_};
          current_->saveState(entry.intent);
          backStack_.push_back(entry);
          if (backStack_.size() > TINYOS_MAX_BACK_STACK) backStack_.erase(backStack_.begin());
        }
        startApp(p.app, p.intent);
        break;
      case Command::kSwitch:
        backStack_.clear();
        startApp(p.app, p.intent);
        break;
      case Command::kFinish:
        if (!backStack_.empty()) {
          const RecentEntry entry = backStack_.back();
          backStack_.pop_back();
          startApp(entry.app, entry.intent);
        } else if (currentName_ != homeApp_) {
          startApp(homeApp_, Intent());
        }
        break;
      case Command::kHome:
        backStack_.clear();
        startApp(homeApp_, Intent());
        break;
      case Command::kRestart: {
        Intent state = currentIntent_;
        if (current_) current_->saveState(state);
        startApp(currentName_, state, false);
        break;
      }
    }
  }

  /// Closes the current app and starts the app with the intent.
  bool startApp(const std::string name, Intent intent, bool remember = true) {  // copies: the arguments may be members
    // the home screen comes back as it was left
    if (name == homeApp_ && intent.isMain() && intent.path.empty() && intent.data.empty()) intent = homeState_;
    const AppInfo* info = registry_.find(name);
    if (info == nullptr || !info->factory) {
      log("TinyOS: unknown app");
      if (name != homeApp_ && registry_.find(homeApp_) != nullptr) return startApp(homeApp_, Intent());
      return false;
    }
    closeCurrent(remember);
    lastActivityMs_ = millisNow();  // a new app counts as activity
    // only one tinymd::App may exist: the old app is deleted before the new one is created
    // AppInfo::immersive: full screen at the first start, then as the app set it
    bool started = false;
    for (const std::string& n : startedApps_) started = started || n == name;
    if (!started) {
      startedApps_.push_back(name);
      if (info->immersive && !isImmersive(name)) immersiveApps_.push_back(name);
    }
    immersive_ = isImmersive(name);
    fullScreen_ = info->fullScreen || immersive_;
    applyViewport();
    viewport_.viewportTouch().set(false, tinygpu::Point());
    owner_ = wasTouched_ ? TouchOwner::kNone : owner_;  // a running touch is not given to the new app
    current_.reset(info->factory());
    currentName_ = name;
    currentIntent_ = intent;
    statusDirty_ = navDirty_ = true;
    if (!current_ || !current_->begin(*this, intent)) {
      log("TinyOS: the app could not be started");
      current_.reset();
      currentName_.clear();
      // back to the previous app (the back stack gets shorter, so this ends at home)
      if (!backStack_.empty()) {
        const RecentEntry previous = backStack_.back();
        backStack_.pop_back();
        return startApp(previous.app, previous.intent, false);
      }
      if (name != homeApp_) return startApp(homeApp_, Intent(), false);
      return false;
    }
    return true;
  }

  /// The app area: the whole display or between the bars.
  void applyViewport() {
    const int32_t top = fullScreen_ ? 0 : TINYOS_STATUS_BAR_HEIGHT;
    const int32_t bottom = fullScreen_ ? 0 : TINYOS_NAV_BAR_HEIGHT;
    viewport_.setArea(0, static_cast<size_t>(top), board_.width(),
                      board_.height() - static_cast<size_t>(top) - static_cast<size_t>(bottom));
  }

  bool isImmersive(const std::string& name) const {
    for (const std::string& n : immersiveApps_)
      if (n == name) return true;
    return false;
  }

  /// setFullScreen() of the running app.
  void applyImmersive(bool full) {
    if (!current_) return;
    const AppInfo* info = registry_.find(currentName_);
    std::vector<std::string> kept;
    for (const std::string& n : immersiveApps_)
      if (n != currentName_) kept.push_back(n);
    if (full) kept.push_back(currentName_);
    immersiveApps_.swap(kept);
    immersive_ = full;
    const bool fullScreen = (info != nullptr && info->fullScreen) || full;
    if (fullScreen == fullScreen_) return;
    fullScreen_ = fullScreen;
    applyViewport();
    viewport_.viewportTouch().set(false, tinygpu::Point());
    owner_ = wasTouched_ ? TouchOwner::kNone : owner_;  // a running touch is not given to the app
    statusDirty_ = navDirty_ = true;
    if (!current_->onFullScreenChanged(fullScreen_)) {
      Intent state = currentIntent_;
      current_->saveState(state);
      startApp(currentName_, state, false);
    }
  }

  void closeCurrent(bool remember = true) {
    if (!current_) return;
    Intent state = currentIntent_;
    current_->saveState(state);
    if (currentName_ == homeApp_) homeState_ = state;
    current_->end();
    current_.reset();
    if (remember) addRecent(currentName_, state);
    currentName_.clear();
  }

  void addRecent(const std::string& name, const Intent& state) {
    if (name.empty() || name == homeApp_ || name == kRecents) return;
    const AppInfo* info = registry_.find(name);
    if (info == nullptr || info->hidden) return;
    for (auto it = recents_.begin(); it != recents_.end(); ++it) {
      if (it->app == name) {
        recents_.erase(it);
        break;
      }
    }
    recents_.insert(recents_.begin(), RecentEntry{name, state});
    if (recents_.size() > TINYOS_MAX_RECENTS) recents_.pop_back();
  }

  // ---- touch -------------------------------------------------------------------

  /// The inputs of addInput() apply what they received (keys, the wheel); a
  /// pointer that moved counts as activity and wakes the screen.
  void pollInputs(uint32_t now) {
    if (inputs_.empty()) return;
    tinymd::Screen<RGB>* screen = current_ ? current_->inputScreen() : nullptr;
    if (screen == nullptr) screen = &noScreen_;
    const int32_t w = static_cast<int32_t>(board_.width()), h = static_cast<int32_t>(board_.height());
    for (tinymd::InputExtension<RGB>* input : inputs_) {
      input->setScreenOrigin(static_cast<int32_t>(viewport_.x()), static_cast<int32_t>(viewport_.y()));
      if (input->update(now, *screen, w, h)) {
        screen->invalidate();
        lastActivityMs_ = now;
      }
    }
    tinymd::InputExtension<RGB>* overlay = pointer_.overlay();
    tinymd::Bounds at;
    if (overlay != nullptr && overlay->overlayBounds(at) && (at.x != lastPointer_.x || at.y != lastPointer_.y)) {
      lastPointer_ = at;
      lastActivityMs_ = now;
      if (screenOff_) wakeUp();
    }
  }

  /// Reads the touch controller once per frame. A touch belongs to whatever it
  /// started on: the app gets the touches that started in its area (in its own
  /// coordinates), the bars and edge swipes are handled here.
  void pollTouch() {
    tinygpu::TouchDriver* touch = board_.touch();
    // a mouse: its button is the finger at the pointer, the touch screen keeps working
    for (tinymd::InputExtension<RGB>* input : inputs_) touch = input->touch(touch);
    tinygpu::Point p;
    bool touched = touch != nullptr && touch->isTouched() && touch->getPoint(p);
    // a reading without a touch during a touch: released only if it repeats
    if (touched) {
      missedPolls_ = 0;
    } else if (wasTouched_ && isMoving() && ++missedPolls_ < TINYOS_TOUCH_RELEASE_POLLS) {
      touched = true;
      p = last_;
    }
    if (touched && !wasTouched_) {
      start_ = p;
      owner_ = ownerAt(p);
      if (owner_ == TouchOwner::kNavBar) {
        navPressed_ = bars_.buttonAt(p.x);
        navDirty_ = true;
      }
    }
    if (touched) last_ = p;

    if (owner_ == TouchOwner::kApp && touched) {
      tinygpu::Point q = p;
      q.x = clamp(p.x - static_cast<int32_t>(viewport_.x()), static_cast<int32_t>(viewport_.width()));
      q.y = clamp(p.y - static_cast<int32_t>(viewport_.y()), static_cast<int32_t>(viewport_.height()));
      viewport_.viewportTouch().set(true, q);
    } else {
      viewport_.viewportTouch().set(false, tinygpu::Point());
    }

    if (!touched && wasTouched_) {
      released();
      owner_ = TouchOwner::kNone;
    }
    wasTouched_ = touched;
  }

  /// True if the touch moved away from where it started (a swipe or drag).
  bool isMoving() const {
    const int32_t dx = last_.x - start_.x, dy = last_.y - start_.y;
    return dx > TINYOS_TOUCH_MOVE_PX || dx < -TINYOS_TOUCH_MOVE_PX || dy > TINYOS_TOUCH_MOVE_PX ||
           dy < -TINYOS_TOUCH_MOVE_PX;
  }

  static int16_t clamp(int32_t v, int32_t size) {
    if (v < 0) return 0;
    if (v >= size) return static_cast<int16_t>(size > 0 ? size - 1 : 0);
    return static_cast<int16_t>(v);
  }

  TouchOwner ownerAt(const tinygpu::Point& p) const {
    const int32_t h = static_cast<int32_t>(board_.height());
    if (fullScreen_) {
      // full screen by setFullScreen(): the app has its left edge (e.g. swipes)
      if (p.x < TINYOS_EDGE_ZONE && !immersive_) return TouchOwner::kEdgeLeft;
      if (p.y >= h - TINYOS_EDGE_ZONE) return TouchOwner::kEdgeBottom;
      // immersive (setFullScreen()): a swipe down from the top edge shows the bars
      if (p.y < TINYOS_EDGE_ZONE && immersive_) return TouchOwner::kEdgeTop;
      return TouchOwner::kApp;
    }
    if (p.y < TINYOS_STATUS_BAR_HEIGHT) return TouchOwner::kStatusBar;
    if (p.y >= h - TINYOS_NAV_BAR_HEIGHT) return TouchOwner::kNavBar;
    return TouchOwner::kApp;
  }

  void released() {
    switch (owner_) {
      case TouchOwner::kNavBar: {
        const int pressed = navPressed_;
        navPressed_ = SystemBars::kNone;
        navDirty_ = true;
        // a press counts if it is released over the same button
        const bool inBar = last_.y >= static_cast<int32_t>(board_.height()) - TINYOS_NAV_BAR_HEIGHT;
        if (!inBar || bars_.buttonAt(last_.x) != pressed) break;
        if (pressed == SystemBars::kBack) back();
        if (pressed == SystemBars::kHome) home();
        if (pressed == SystemBars::kRecents) showRecents();
        break;
      }
      case TouchOwner::kEdgeLeft:
        if (last_.x - start_.x >= TINYOS_EDGE_SWIPE_DISTANCE) back();
        break;
      case TouchOwner::kEdgeBottom:
        if (start_.y - last_.y >= TINYOS_EDGE_SWIPE_DISTANCE) home();
        break;
      case TouchOwner::kEdgeTop:
        if (last_.y - start_.y >= TINYOS_EDGE_SWIPE_DISTANCE) setFullScreen(false);
        break;
      default:
        break;
    }
  }

  // ---- bars -------------------------------------------------------------------------

  void drawBars() {
    if (fullScreen_) return;
    ClockTime time;
    now(time);
    const int battery = batteryLevel ? batteryLevel() : -1;
    const int wifi = wifiStatusLevel();
    // the date too: e.g. NTP gives the date in the middle of a minute
    const int date = time.hasDate ? time.year * 400 + time.month * 32 + time.day : -1;
    if (time.minute != lastMinute_ || date != lastDate_ || battery != lastBattery_ || wifi != lastWifi_) statusDirty_ = true;
    if (statusDirty_) {
      bars_.drawStatus(time, battery, wifi);
      lastMinute_ = time.minute;
      lastDate_ = date;
      lastBattery_ = battery;
      lastWifi_ = wifi;
      statusDirty_ = false;
    }
    if (navDirty_) {
      bars_.drawNav(navPressed_);
      navDirty_ = false;
    }
  }
};

}  // namespace tinyos
