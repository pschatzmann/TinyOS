#pragma once
#include <stddef.h>
#include <stdint.h>

#include "TinyOS/Config.h"

namespace tinyos {

/**
 * @brief A display driver that shows its content in a rectangle of another
 * display: every write is moved by the origin of the rectangle.
 */
class ViewportDisplay : public tinygpu::DisplayDriver<RGB> {
 public:
  explicit ViewportDisplay(tinygpu::DisplayDriver<RGB>& panel) : panel_(panel) {}

  void setArea(size_t x, size_t y, size_t w, size_t h) {
    x_ = x;
    y_ = y;
    w_ = w;
    h_ = h;
  }

  /// The panel is started by the OS.
  bool begin() override { return true; }
  bool writeData(tinygpu::ISurface<RGB>& surface) override { return panel_.writeData(surface, x_, y_); }
  bool writeData(tinygpu::ISurface<RGB>& surface, size_t x, size_t y) override {
    return panel_.writeData(surface, x_ + x, y_ + y);
  }
  size_t width() const override { return w_; }
  size_t height() const override { return h_; }
  size_t x() const { return x_; }
  size_t y() const { return y_; }

 protected:
  bool setAddressWindow(size_t, size_t, size_t, size_t) override { return true; }

 private:
  tinygpu::DisplayDriver<RGB>& panel_;
  size_t x_ = 0, y_ = 0, w_ = 0, h_ = 0;
};

/**
 * @brief The touch input of an app. The OS reads the real touch controller
 * once per loop() and forwards the touches that belong to the app (in the
 * coordinates of the app) with set().
 */
class ViewportTouch : public tinygpu::TouchDriver {
 public:
  bool begin() override { return true; }
  bool isTouched() override { return touched_; }
  bool getPoint(tinygpu::Point& out) override {
    if (!touched_) return false;
    out = point_;
    return true;
  }
  void set(bool touched, const tinygpu::Point& p) {
    touched_ = touched;
    point_ = p;
  }

 private:
  bool touched_ = false;
  tinygpu::Point point_;
};

/**
 * @brief The board of an app: a rectangle of the physical board (the area
 * between the status and the navigation bar) with its own touch input.
 * begin() does nothing: the physical board is started once by the OS.
 */
class ViewportBoard : public tinygpu::LCDBoard {
 public:
  explicit ViewportBoard(tinygpu::LCDBoard& board) : board_(board), display_(board.display()) {}
  /// The content goes to `display` (e.g. a PointerDisplay over the panel of the board).
  ViewportBoard(tinygpu::LCDBoard& board, tinygpu::DisplayDriver<RGB>& display) : board_(board), display_(display) {}

  void setArea(size_t x, size_t y, size_t w, size_t h) { display_.setArea(x, y, w, h); }

  bool begin() override { return true; }
  size_t width() const override { return display_.width(); }
  size_t height() const override { return display_.height(); }
  size_t x() const { return display_.x(); }
  size_t y() const { return display_.y(); }

  tinygpu::DisplayDriver<RGB>& display() override { return display_; }
  /// Always available (reports no touch if the board has no touch controller):
  /// tinymd::App polls it unconditionally.
  tinygpu::TouchDriver* touch() override { return &touch_; }
  ViewportTouch& viewportTouch() { return touch_; }
  const tinygpu::I2SPins& i2s() const override { return board_.i2s(); }
  const tinygpu::LEDPins& led() const override { return board_.led(); }
  int8_t backlightPin() const override { return board_.backlightPin(); }

  /// The physical board.
  tinygpu::LCDBoard& physical() { return board_; }

 private:
  tinygpu::LCDBoard& board_;
  ViewportDisplay display_;
  ViewportTouch touch_;
};

}  // namespace tinyos
