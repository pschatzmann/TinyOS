#pragma once
#include <stdio.h>

#include <string>

#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Apps/AboutApp.h"
#include "TinyOS/Apps/SleepTimeApp.h"
#include "TinyOS/Apps/TimeZoneApp.h"
#include "TinyOS/Core/TimeZones.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief System settings: dark mode, WiFi (opens the WiFi page), the time
 * zone (opens the list of the zones), the time until the device sleeps
 * (opens the list of the times; with power saving only) and the recent
 * apps. The menu of the app bar has Sleep (the screen off and the device
 * asleep now), Shutdown and About (TinyOS and the system information).
 */
class SettingsApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Settings";

  static AppInfo& install(TinyOS& os, const char* name = kName) {
    os.registerApp<TimeZoneApp>(TimeZoneApp::kName, icons::clock).setHidden();
    os.registerApp<SleepTimeApp>(SleepTimeApp::kName, icons::clock).setHidden();
    os.registerApp<AboutApp>(AboutApp::kName, icons::settings).setHidden();
    return os.registerApp<SettingsApp>(name, icons::settings).setColor(0x546E7A);
  }

  /// The text below "WiFi".
  const std::string& wifiText() const { return wifiText_; }
  /// The text below "Time zone".
  const std::string& timeZoneText() const { return zoneText_; }
  /// The text below "Sleep".
  const std::string& sleepText() const { return sleepText_; }

 protected:
  void build(const Intent&) override {
    const int32_t w = width();
    bar_ = AppStyle::appBar(w, "Settings", theme());
    buildMenu(w);
    screen().addFixedWidget(bar_);

    // the settings: cards like the rows of the mail list, the controls on the right
    int32_t y = AppStyle::kBarHeight + AppStyle::kGap;
    const tinymd::Bounds darkCard = AppStyle::card(w, y);
    darkRow_ = tinymd::ListItem<RGB>(darkCard, "Dark mode", icons::settings);
    AppStyle::styleCard(darkRow_, theme());
    darkRow_.setSupportingText("Light or dark colors");
    darkRow_.enabled = false;
    darkSwitch_ = tinymd::Switch<RGB>(tinymd::Bounds(darkCard.right() - 64, darkCard.centerY() - 16, 52, 32),
                                      context().isDarkMode());
    // switching restarts this app with the new theme
    darkSwitch_.onChange = [this](bool on) { context().setDarkMode(on); };
    screen().addWidget(darkRow_);
    screen().addWidget(darkSwitch_);
    y += AppStyle::kRowHeight;

    wifiRow_ = tinymd::ListItem<RGB>(AppStyle::card(w, y), "WiFi", wifiIcon);
    AppStyle::styleCard(wifiRow_, theme());
    wifiRow_.setTrailingIcon(tinymd::drawChevronRight<RGB>);
    wifiRow_.onClick = [this]() {
      if (context().wifi() != nullptr) context().launch(TinyOS::kWifi);
    };
    screen().addWidget(wifiRow_);
    y += AppStyle::kRowHeight;

    zoneRow_ = tinymd::ListItem<RGB>(AppStyle::card(w, y), "Time zone", icons::clock);
    AppStyle::styleCard(zoneRow_, theme());
    zoneRow_.setTrailingIcon(tinymd::drawChevronRight<RGB>);
    zoneRow_.onClick = [this]() { context().launch(TimeZoneApp::kName); };
    screen().addWidget(zoneRow_);
    y += AppStyle::kRowHeight;

    // power saving: the screen goes off and the device sleeps after this time
    sleepRow_ = tinymd::ListItem<RGB>(AppStyle::card(w, y), "Sleep", icons::hourglass);
    AppStyle::styleCard(sleepRow_, theme());
    sleepRow_.setTrailingIcon(tinymd::drawChevronRight<RGB>);
    sleepRow_.onClick = [this]() {
      if (context().hasPowerSaving()) context().launch(SleepTimeApp::kName);
    };
    screen().addWidget(sleepRow_);
    y += AppStyle::kRowHeight;

    const tinymd::Bounds recentsCard = AppStyle::card(w, y);
    recentsRow_ = tinymd::ListItem<RGB>(recentsCard, "Recent apps", icons::recents);
    AppStyle::styleCard(recentsRow_, theme());
    recentsRow_.setSupportingText("The list of the recents button");
    recentsRow_.enabled = false;
    clearButton_ = tinymd::Button<RGB>(tinymd::Bounds(recentsCard.right() - 88, recentsCard.centerY() - 18, 80, 36),
                                       "Clear", tinymd::ButtonVariant::kTonal);
    clearButton_.onClick = [this]() { context().clearRecents(); };
    screen().addWidget(recentsRow_);
    screen().addWidget(clearButton_);
    refresh();
  }

  bool tick(uint32_t nowMs) override {
    if (nowMs - lastMs_ < 1000) return false;
    lastMs_ = nowMs;
    refresh();
    return true;
  }

 public:
  /// Shows the menu (Sleep, Shutdown, About).
  void showMenu() { screen().presentDialog(menu_); }

  bool onBack() override {
    if (!screen().isDialogPresented()) return false;
    screen().dismissDialog();
    return true;
  }

 private:
  static constexpr int32_t kMenuItemHeight = 44;

  /// The menu of the app bar: Sleep (now) and Shutdown (asks first).
  void buildMenu(int32_t w) {
    menuButton_ = tinymd::IconButton<RGB>(bar_.trailingRect(), tinymd::drawMenu<RGB>);
    menuButton_.onClick = [this]() { showMenu(); };
    bar_.trailing = &menuButton_;
    const int32_t menuW = 160;
    menu_ = tinymd::Menu<RGB>(tinymd::Bounds(w - menuW - 4, AppStyle::kBarHeight, menuW, 3 * kMenuItemHeight));
    menu_.onOutsideTap = [this]() { screen().dismissDialog(); };
    sleepItem_ = tinymd::ListItem<RGB>(menu_.itemRect(0, kMenuItemHeight), "Sleep", icons::hourglass);
    sleepItem_.onClick = [this]() {
      screen().dismissDialog();
      context().sleepNow();
    };
    shutdownItem_ = tinymd::ListItem<RGB>(menu_.itemRect(1, kMenuItemHeight), "Shutdown", tinymd::drawClose<RGB>);
    shutdownItem_.onClick = [this]() {
      screen().dismissDialog();
      askShutdown();
    };
    aboutItem_ = tinymd::ListItem<RGB>(menu_.itemRect(2, kMenuItemHeight), "About", icons::info);
    aboutItem_.onClick = [this]() {
      screen().dismissDialog();
      context().launch(AboutApp::kName);
    };
    menu_.addItem(sleepItem_);
    menu_.addItem(shutdownItem_);
    menu_.addItem(aboutItem_);
  }

  void askShutdown() {
    const int32_t w = width(), h = 170;
    shutdownDialog_ = tinymd::Dialog<RGB>(tinymd::Bounds(16, (height() - h) / 2, w - 32, h), "Shutdown",
                                          "Switch the device off? The reset button starts it again.");
    shutdownCancel_ = tinymd::Button<RGB>(shutdownDialog_.actionRect(0, 2), "Cancel", tinymd::ButtonVariant::kText);
    shutdownCancel_.onClick = [this]() { screen().dismissDialog(); };
    shutdownOk_ = tinymd::Button<RGB>(shutdownDialog_.actionRect(1, 2), "Shutdown");
    shutdownOk_.onClick = [this]() {
      screen().dismissDialog();
      context().shutdown();
    };
    shutdownDialog_.addAction(shutdownCancel_);
    shutdownDialog_.addAction(shutdownOk_);
    screen().presentDialog(shutdownDialog_);
  }

  tinymd::IconButton<RGB> menuButton_;
  tinymd::Menu<RGB> menu_;
  tinymd::ListItem<RGB> sleepItem_, shutdownItem_, aboutItem_;
  tinymd::Dialog<RGB> shutdownDialog_;
  tinymd::Button<RGB> shutdownCancel_, shutdownOk_;

  static void wifiIcon(tinygpu::ISurface<RGB>& t, const tinymd::Bounds& r, RGB c, uint8_t th) {
    tinymd::drawWifi<RGB>(t, icons::square(r, 100), c, th);
  }

  tinymd::AppBar<RGB> bar_;
  tinymd::ListItem<RGB> darkRow_, wifiRow_, zoneRow_, sleepRow_, recentsRow_;
  tinymd::Switch<RGB> darkSwitch_;
  tinymd::Button<RGB> clearButton_;
  std::string wifiText_, zoneText_, sleepText_;
  uint32_t lastMs_ = 0;

  void refresh() {
    // WiFi
    tinymd::WifiControl* wifi = context().wifi();
    if (wifi == nullptr) {
      wifiText_ = "Not available";
    } else {
      switch (wifi->state()) {
        case tinymd::WifiControl::State::kConnected:
          wifiText_ = "Connected to " + wifi->ssid();
          if (!wifi->ip().empty()) wifiText_ += " (" + wifi->ip() + ")";
          break;
        case tinymd::WifiControl::State::kConnecting:
          wifiText_ = "Connecting to " + wifi->ssid();
          break;
        case tinymd::WifiControl::State::kFailed:
          wifiText_ = "Could not connect";
          break;
        default:
          wifiText_ = "Not connected";
      }
    }
    wifiRow_.setSupportingText(wifiText_.c_str());
    wifiRow_.enabled = wifi != nullptr;
    // time zone: its name and the offset now
    const TimeZone* zone = findTimeZone(context().timeZone());
    zoneText_ = (zone != nullptr ? std::string(zone->label) : std::string("Default")) + " (" + utcOffsetText() + ")";
    zoneRow_.setSupportingText(zoneText_.c_str());
    // sleep
    sleepText_ = context().hasPowerSaving() ? SleepTimeApp::text(context().sleepAfterMs()) : "Not available";
    sleepRow_.setSupportingText(sleepText_.c_str());
    sleepRow_.enabled = context().hasPowerSaving();
  }
};

}  // namespace tinyos
