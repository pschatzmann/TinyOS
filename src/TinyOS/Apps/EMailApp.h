#pragma once
/**
 * @file EMailApp.h
 * @brief The e-mail client of TinyEMail (TinyEMailGUI) as a TinyOS app.
 * Needs https://github.com/pschatzmann/TinyEMail with TinyFATFS, TinyJPEG and
 * TinyFonts.
 */
#include <functional>
#include <memory>

#include "TinyEMailGUI.h"
#include "TinyOS/Core/Application.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief E-mail: the list of the stored mails, reading, writing and fetching
 * mails over IMAP / SMTP with TLS. The mails are kept by TinyEMail itself (SD
 * card on the ESP32, a disk image file on the desktop).
 *
 *   tinyos::EMailApp::install(os, {"me@gmail.com", "app-password", SD_CS, "mails.img"});
 *
 * Note: "Exit" in the menu of TinyEMailGUI ends the program (desktop) or
 * restarts the board; use back or home to leave the app instead.
 */
class EMailApp : public Application {
 public:
  static constexpr const char* kName = "E-Mail";

  static AppInfo& install(TinyOS& os, const TinyEMailGUI::Config& config, const char* name = kName) {
    settings() = config;
    return os.registerApp<EMailApp>(name, icons::mail).setColor(0xE53935);
  }

  /// The account and storage settings given to install().
  static TinyEMailGUI::Config& settings() {
    static TinyEMailGUI::Config config{"", "", -1, "mails.img"};
    return config;
  }

  /// Called after the GUI was started, e.g. to add test mails to its store.
  static std::function<void(TinyEMailGUI& gui)>& onStarted() {
    static std::function<void(TinyEMailGUI&)> callback;
    return callback;
  }

  bool begin(AppContext& context, const Intent&) override {
    app_.reset(new tinymd::App<RGB>(context.board(), context.theme()));
    gui_.reset(new TinyEMailGUI(*app_, settings()));
    app_->begin();
    if (!gui_->begin()) {
      // no storage for the mails: the GUI still runs, but has no mails
      fprintf(stderr, "EMailApp: the mail storage could not be opened\n");
    }
    if (onStarted()) onStarted()(*gui_);
    return true;
  }

  void update() override {
    gui_->tick();
    app_->update();
  }

  TinyEMailGUI* gui() { return gui_.get(); }

 private:
  // declaration order = reverse destruction order: the GUI goes before its App
  std::unique_ptr<tinymd::App<RGB>> app_;
  std::unique_ptr<TinyEMailGUI> gui_;
};

}  // namespace tinyos
