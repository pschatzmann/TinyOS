#pragma once
#include <stddef.h>
#include <stdint.h>

#include <memory>
#include <vector>

#include "TinyOS/Config.h"

namespace tinyos {

/**
 * @brief The panel with a mouse pointer on top: every write of the apps and
 * the bars goes through it.
 *
 * Without a pointer (setOverlay() not called) a write is passed on as it is.
 * With one, a copy of the panel's content is kept (one framebuffer of the
 * display size, on the ESP32 in PSRAM), the pointer is drawn over the
 * writes it covers, and when only the pointer moves update() writes two
 * small rectangles (the content at its old place, the pointer at the new
 * one): the apps never redraw for it, and no app sees the pointer in its
 * own image.
 */
class PointerDisplay : public tinygpu::DisplayDriver<RGB> {
 public:
  explicit PointerDisplay(tinygpu::DisplayDriver<RGB>& panel) : panel_(panel) {}

  /// The input whose overlay (the pointer) is drawn; nullptr: none.
  void setOverlay(tinymd::InputExtension<RGB>* overlay) {
    overlay_ = overlay;
    shown_ = false;
  }
  tinymd::InputExtension<RGB>* overlay() const { return overlay_; }

  /// The panel is started by the board.
  bool begin() override { return true; }
  void end() override {}
  void setRotation(tinygpu::DisplayRotation rotation) override { panel_.setRotation(rotation); }
  size_t width() const override { return panel_.width(); }
  size_t height() const override { return panel_.height(); }

  bool writeData(tinygpu::ISurface<RGB>& surface) override { return writeData(surface, 0, 0); }

  bool writeData(tinygpu::ISurface<RGB>& surface, size_t x, size_t y) override {
    if (overlay_ == nullptr || !ensureShadow()) return panel_.writeData(surface, x, y);
    // the copy of the panel
    const int32_t w = static_cast<int32_t>(surface.width()), h = static_cast<int32_t>(surface.height());
    const int32_t ox = static_cast<int32_t>(x), oy = static_cast<int32_t>(y);
    const int32_t sw = static_cast<int32_t>(shadow_->width()), sh = static_cast<int32_t>(shadow_->height());
    for (int32_t j = 0; j < h && oy + j < sh; ++j)
      for (int32_t i = 0; i < w && ox + i < sw; ++i) shadow_->setPixel(ox + i, oy + j, surface.getPixel(i, j));
    // the pointer over the part of the write it covers: drawn into the
    // surface for this write only (the pixels under it are put back)
    tinymd::Bounds area;
    const bool show = pointerArea(area);
    const tinymd::Bounds cut = intersect(area, tinymd::Bounds(ox, oy, w, h));
    if (!show || cut.w <= 0 || cut.h <= 0) return panel_.writeData(surface, x, y);
    under_.resize(static_cast<size_t>(cut.w) * static_cast<size_t>(cut.h));
    for (int32_t j = 0; j < cut.h; ++j)
      for (int32_t i = 0; i < cut.w; ++i)
        under_[static_cast<size_t>(j * cut.w + i)] = surface.getPixel(cut.x - ox + i, cut.y - oy + j);
    overlay_->drawOverlay(surface, ox, oy);
    const bool ok = panel_.writeData(surface, x, y);
    for (int32_t j = 0; j < cut.h; ++j)
      for (int32_t i = 0; i < cut.w; ++i)
        surface.setPixel(cut.x - ox + i, cut.y - oy + j, under_[static_cast<size_t>(j * cut.w + i)]);
    // where the pointer is shown is kept by update() alone: a pointer at an
    // old place (moved since) is cleared there
    return ok;
  }

  /// Call once per frame, after the apps and the bars have drawn: moves the
  /// pointer on the panel (or hides it) if it changed. True if it moved.
  bool update() {
    if (overlay_ == nullptr || !ensureShadow()) return false;
    tinymd::Bounds area;
    const bool show = pointerArea(area);
    const bool same = show && shown_ && area.x == shownAt_.x && area.y == shownAt_.y && area.w == shownAt_.w &&
                      area.h == shownAt_.h;
    if (same || (!show && !shown_)) return false;
    if (shown_) writeArea(shownAt_, false);
    if (show) writeArea(area, true);
    shown_ = show;
    shownAt_ = area;
    return true;
  }

  /// True if the copy of the panel could not be allocated (the pointer is
  /// then not drawn; clicks work).
  bool failed() const { return failed_; }

 protected:
  bool setAddressWindow(size_t, size_t, size_t, size_t) override { return true; }

 private:
  tinygpu::DisplayDriver<RGB>& panel_;
  tinymd::InputExtension<RGB>* overlay_ = nullptr;
  std::unique_ptr<tinygpu::Surface<RGB>> shadow_;  // what is on the panel (without the pointer)
  std::unique_ptr<tinygpu::Surface<RGB>> sprite_;  // the area of the pointer for writeArea()
  std::vector<RGB> under_;
  tinymd::Bounds shownAt_;
  bool shown_ = false;
  bool failed_ = false;

  bool ensureShadow() {
    if (failed_) return false;
    const size_t w = panel_.width(), h = panel_.height();
    if (shadow_ && shadow_->width() == w && shadow_->height() == h) return true;
    shadow_.reset(new tinygpu::Surface<RGB>(w, h, tinygpu::FontRGB565));
    if (!shadow_->begin()) {
      shadow_.reset();
      failed_ = true;
      return false;
    }
    shown_ = false;
    return true;
  }

  /// The overlay's area, if it lies on the panel.
  bool pointerArea(tinymd::Bounds& area) {
    if (!overlay_->overlayBounds(area)) return false;
    return area.w > 0 && area.h > 0 && area.x >= 0 && area.y >= 0 &&
           area.right() <= static_cast<int32_t>(shadow_->width()) &&
           area.bottom() <= static_cast<int32_t>(shadow_->height());
  }

  static tinymd::Bounds intersect(const tinymd::Bounds& a, const tinymd::Bounds& b) {
    const int32_t x0 = a.x > b.x ? a.x : b.x, y0 = a.y > b.y ? a.y : b.y;
    const int32_t x1 = a.right() < b.right() ? a.right() : b.right();
    const int32_t y1 = a.bottom() < b.bottom() ? a.bottom() : b.bottom();
    return tinymd::Bounds(x0, y0, x1 - x0, y1 - y0);
  }

  /// Writes an area of the copy to the panel, with the pointer if `pointer`.
  void writeArea(const tinymd::Bounds& area, bool pointer) {
    if (!sprite_ || sprite_->width() != static_cast<size_t>(area.w) ||
        sprite_->height() != static_cast<size_t>(area.h)) {
      sprite_.reset(new tinygpu::Surface<RGB>(static_cast<size_t>(area.w), static_cast<size_t>(area.h),
                                              tinygpu::FontRGB565));
      if (!sprite_->begin()) {
        sprite_.reset();
        return;
      }
    }
    for (int32_t j = 0; j < area.h; ++j)
      for (int32_t i = 0; i < area.w; ++i) sprite_->setPixel(i, j, shadow_->getPixel(area.x + i, area.y + j));
    if (pointer) overlay_->drawOverlay(*sprite_, area.x, area.y);
    panel_.writeData(*sprite_, static_cast<size_t>(area.x), static_cast<size_t>(area.y));
  }
};

}  // namespace tinyos
