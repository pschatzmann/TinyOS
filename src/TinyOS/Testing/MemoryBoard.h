#pragma once
/**
 * @file MemoryBoard.h
 * @brief A board without hardware for tests and screenshots: the display is a
 * frame buffer in memory and the touches are scripted.
 *
 *   tinyos::MemoryBoard board(320, 480);
 *   tinyos::TinyOS os(board);
 *   ...
 *   board.tap(os, 160, 300);           // press, release and let the OS react
 *   board.saveBMP("screen.bmp");       // what is on the display
 */
#include <stdio.h>

#include "TinyOS/Config.h"

namespace tinyos {

/// A display driver that keeps the pixels in memory.
class MemoryDisplay : public tinygpu::DisplayDriver<RGB> {
 public:
  MemoryDisplay(size_t w, size_t h) : fb_(w, h, tinygpu::FontRGB565) {}
  bool begin() override { return fb_.begin(); }
  bool writeData(tinygpu::ISurface<RGB>& s) override { return writeData(s, 0, 0); }
  bool writeData(tinygpu::ISurface<RGB>& s, size_t x, size_t y) override {
    ++writes;
    for (size_t j = 0; j < s.height(); ++j)
      for (size_t i = 0; i < s.width(); ++i)
        if (x + i < fb_.width() && y + j < fb_.height()) fb_.setPixel(x + i, y + j, s.getPixel(i, j));
    return true;
  }
  size_t width() const override { return fb_.width(); }
  size_t height() const override { return fb_.height(); }
  RGB pixel(size_t x, size_t y) const { return fb_.getPixel(x, y); }
  tinygpu::Surface<RGB>& frameBuffer() { return fb_; }
  /// Number of writeData() calls.
  int writes = 0;

 protected:
  bool setAddressWindow(size_t, size_t, size_t, size_t) override { return true; }

 private:
  tinygpu::Surface<RGB> fb_;
};

/// A touch controller that reports what the test sets.
class ScriptedTouch : public tinygpu::TouchDriver {
 public:
  bool begin() override { return true; }
  bool isTouched() override { return down_; }
  bool getPoint(tinygpu::Point& p) override {
    if (!down_) return false;
    p = point_;
    return true;
  }
  void press(int16_t x, int16_t y) {
    down_ = true;
    point_.x = x;
    point_.y = y;
  }
  void release() { down_ = false; }

 private:
  bool down_ = false;
  tinygpu::Point point_;
};

/// An LCDBoard with a MemoryDisplay and a ScriptedTouch.
class MemoryBoard : public tinygpu::LCDBoard {
 public:
  MemoryBoard(size_t w, size_t h) : display_(w, h) {}
  bool begin() override { return display_.begin(); }
  size_t width() const override { return display_.width(); }
  size_t height() const override { return display_.height(); }
  tinygpu::DisplayDriver<RGB>& display() override { return display_; }
  tinygpu::TouchDriver* touch() override { return &touch_; }
  const tinygpu::I2SPins& i2s() const override { return i2s_; }
  const tinygpu::LEDPins& led() const override { return led_; }

  MemoryDisplay& memory() { return display_; }
  ScriptedTouch& script() { return touch_; }

  /// Presses at (x, y), releases and runs os.update() so that the tap is
  /// recognized and the resulting navigation is done. OS: anything with update().
  template <class OS>
  void tap(OS& os, int16_t x, int16_t y, int frames = 4) {
    touch_.press(x, y);
    os.update();
    touch_.release();
    for (int i = 0; i < frames; ++i) os.update();
  }

  /// Two quick taps at (x, y): a double tap. A tap() just before it (within
  /// the double tap gap of the gesture detector, 350 ms) would pair with its
  /// first tap: wait or swipe in between.
  template <class OS>
  void doubleTap(OS& os, int16_t x, int16_t y, int frames = 4) {
    tap(os, x, y, 1);
    tap(os, x, y, frames);
  }

  /// Drags from (x0, y0) to (x1, y1) in steps (a swipe).
  template <class OS>
  void swipe(OS& os, int16_t x0, int16_t y0, int16_t x1, int16_t y1, int steps = 6, int frames = 4) {
    for (int i = 0; i <= steps; ++i) {
      touch_.press(static_cast<int16_t>(x0 + (x1 - x0) * i / steps), static_cast<int16_t>(y0 + (y1 - y0) * i / steps));
      os.update();
    }
    touch_.release();
    for (int i = 0; i < frames; ++i) os.update();
  }

  /// Writes the display as a 24 bit BMP file (desktop).
  bool saveBMP(const char* path) {
    FILE* f = fopen(path, "wb");
    if (f == nullptr) return false;
    const uint32_t w = static_cast<uint32_t>(width()), h = static_cast<uint32_t>(height());
    const uint32_t rowSize = (w * 3 + 3) & ~3u;
    const uint32_t dataSize = rowSize * h;
    uint8_t header[54] = {'B', 'M'};
    put32(header + 2, 54 + dataSize);
    put32(header + 10, 54);
    put32(header + 14, 40);
    put32(header + 18, w);
    put32(header + 22, h);
    header[26] = 1;
    header[28] = 24;
    put32(header + 34, dataSize);
    fwrite(header, 1, sizeof(header), f);
    uint8_t* row = new uint8_t[rowSize]();
    for (uint32_t y = 0; y < h; ++y) {
      for (uint32_t x = 0; x < w; ++x) {
        const RGB c = display_.pixel(x, h - 1 - y);
        row[x * 3] = c.getBlue();
        row[x * 3 + 1] = c.getGreen();
        row[x * 3 + 2] = c.getRed();
      }
      fwrite(row, 1, rowSize, f);
    }
    delete[] row;
    fclose(f);
    return true;
  }

 private:
  MemoryDisplay display_;
  ScriptedTouch touch_;
  tinygpu::I2SPins i2s_{};
  tinygpu::LEDPins led_{};

  static void put32(uint8_t* p, uint32_t v) {
    p[0] = v & 0xFF;
    p[1] = (v >> 8) & 0xFF;
    p[2] = (v >> 16) & 0xFF;
    p[3] = (v >> 24) & 0xFF;
  }
};

}  // namespace tinyos
