#pragma once
#include <memory>

#include "TinyMaterialDesign/Widgets/WifiLoginPage.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/UI/AppStyle.h"

namespace tinyos {

/**
 * @brief The WiFi page of the system (TinyOS::kWifi, opened from Settings):
 * the networks of a scan, the password and Connect / Disconnect
 * (TinyMaterialDesign's WifiLoginPage) for the WiFi of TinyOS::setWifi().
 * It closes itself after a new connection or Cancel.
 */
class WifiApp : public ScreenApplication {
 public:
  bool onBack() override {
    if (screen().isDialogPresented()) {
      screen().dismissDialog();
      return true;
    }
    if (keyboard_.visible) {
      keyboard_.hide();
      invalidate();
      return true;
    }
    return false;
  }

  void end() override {
    if (page_) page_->onHide();
  }

 protected:
  void build(const Intent&) override {
    const int32_t w = width(), h = height();
    bar_ = AppStyle::appBar(w, "WiFi", theme());
    screen().addFixedWidget(bar_);
    tinymd::WifiControl* wifi = context().wifi();
    if (wifi == nullptr) {
      message_ = tinymd::Label<RGB>(tinymd::Bounds(0, AppStyle::kBarHeight + 40, w, 24), "This device has no WiFi",
                                    tinymd::TypographyRole::kBody);
      message_.setAlign(tinymd::TextAlign::kCenter);
      screen().addWidget(message_);
      return;
    }
    int32_t kbH = h * 2 / 5;
    if (kbH < 140) kbH = 140;
    if (kbH > 220) kbH = 220;
    keyboard_ = tinymd::Keyboard<RGB>(tinymd::Bounds(0, h - kbH, w, kbH));
    page_.reset(new tinymd::WifiLoginPage<RGB>(keyboard_, screen(), "Networks"));
    page_->setWifi(wifi);
    page_->bounds = tinymd::Bounds(0, AppStyle::kBarHeight, w, h - AppStyle::kBarHeight);
    page_->onDone = [this]() { context().finish(); };
    screen().addWidget(*page_);
    page_->build();
    page_->onShow();
    screen().addFixedWidget(keyboard_);  // last: on top of the fields
  }

  bool tick(uint32_t nowMs) override { return page_ && page_->tick(nowMs); }

 private:
  tinymd::AppBar<RGB> bar_;
  tinymd::Label<RGB> message_;
  tinymd::Keyboard<RGB> keyboard_;
  std::unique_ptr<tinymd::WifiLoginPage<RGB>> page_;
};

}  // namespace tinyos
