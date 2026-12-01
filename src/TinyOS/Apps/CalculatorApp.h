#pragma once
/**
 * @file CalculatorApp.h
 * @brief The calculator of TinyCalculator (CalculatorGui) as a TinyOS app.
 * Needs https://github.com/pschatzmann/TinyCalculator
 */
#include <memory>

#include "TinyCalculatorGui.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief Calculator with the basic keypad and the screens for trigonometry,
 * math, special functions, units and plotting (swipe left / right). Back
 * leaves the plot first.
 */
class CalculatorApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Calculator";
  using Gui = TinyCalc::CalculatorGui<RGB, float>;

  static AppInfo& install(TinyOS& os, const char* name = kName) {
    return os.registerApp<CalculatorApp>(name, icons::calculator).setColor(0x43A047);
  }

  bool onBack() override {
    if (gui_ && gui_->plotting()) {
      gui_->endPlot();
      invalidate();
      return true;
    }
    return false;
  }

  /// The calculator (valid after begin()).
  Gui* gui() { return gui_.get(); }

 protected:
  void build(const Intent&) override {
    gui_.reset(new Gui(tinymd::Bounds(0, 0, width(), height()), theme()));
    gui_->enable(TinyCalc::GuiScreen::Trig);
    gui_->enable(TinyCalc::GuiScreen::Math);
    gui_->enable(TinyCalc::GuiScreen::Special);
    gui_->enable(TinyCalc::GuiScreen::Units);
    gui_->enable(TinyCalc::GuiScreen::Plot);
    gui_->begin(screen());
  }

 private:
  // destroyed before the screen of the base class: its destructor detaches the widgets
  std::unique_ptr<Gui> gui_;
};

}  // namespace tinyos
