#pragma once
#include <memory>

#include "TinyOS/Core/Application.h"
#include "TinyOS/UI/AppStyle.h"

namespace tinyos {

/**
 * @brief Base class for apps that are built from TinyMaterialDesign widgets.
 *
 * It creates a tinymd::App on the display area of the app with the system
 * theme. Derived classes add their widgets to screen() in build() and can
 * do periodic work in tick():
 *
 *   class HelloApp : public tinyos::ScreenApplication {
 *    protected:
 *     void build(const tinyos::Intent&) override {
 *       label_ = tinymd::Label<tinyos::RGB>(tinymd::Bounds(16, 16, width() - 32, 24), "Hello");
 *       screen().addWidget(label_);
 *     }
 *    private:
 *     tinymd::Label<tinyos::RGB> label_;
 *   };
 *
 * Changing widgets from a widget callback is fine, but adding or removing
 * widgets from a callback of a widget of the same container is not (the
 * container is iterating over its children): do that in tick().
 */
class ScreenApplication : public Application {
 public:
  bool begin(AppContext& context, const Intent& intent) override {
    context_ = &context;
    app_.reset(new tinymd::App<RGB>(context.board(), context.theme()));
    app_->begin();
    // the look of the e-mail app: grey behind the cards (see AppStyle)
    app_->screen().setBackgroundColor(AppStyle::screenColor(context.isDarkMode()));
    build(intent);
    app_->screen().invalidate();
    return true;
  }

  void update() override {
    if (tick(millisNow())) app_->screen().invalidate();
    app_->update();
  }

  tinymd::Screen<RGB>* inputScreen() override { return app_ ? &app_->screen() : nullptr; }

 protected:
  /// Adds the widgets to screen(). Called once by begin().
  virtual void build(const Intent& intent) = 0;
  /// Called from every update(): return true if the screen must be redrawn.
  virtual bool tick(uint32_t nowMs) {
    (void)nowMs;
    return false;
  }

  tinymd::Screen<RGB>& screen() { return app_->screen(); }
  tinymd::App<RGB>& app() { return *app_; }
  const Theme& theme() const { return app_->theme(); }
  AppContext& context() { return *context_; }
  FileSystem* fileSystem() { return context_->fileSystem(); }
  int32_t width() const { return static_cast<int32_t>(app_->width()); }
  int32_t height() const { return static_cast<int32_t>(app_->height()); }
  void invalidate() { app_->screen().invalidate(); }

 private:
  AppContext* context_ = nullptr;
  std::unique_ptr<tinymd::App<RGB>> app_;
};

}  // namespace tinyos
