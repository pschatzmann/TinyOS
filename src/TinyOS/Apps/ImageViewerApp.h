#pragma once
/**
 * @file ImageViewerApp.h
 * @brief Image viewer for BMP, JPEG, PNG and GIF files.
 * Needs https://github.com/pschatzmann/TinyJPEG for JPEG.
 */
#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include "TinyGPU/IO/BMPParser.h"
#include "TinyGPU/IO/GIFParser.h"
#include "TinyGPU/IO/PNGParser.h"
#include "TinyJPEGDecoder.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/FileMenu.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/// Image decoding into a TinyGPU surface (the format is detected from the data).
struct ImageDecoder {
  enum class Format { kUnknown, kBmp, kJpeg, kPng, kGif };

  static Format detect(const uint8_t* d, size_t n) {
    if (n >= 3 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF) return Format::kJpeg;
    if (n >= 8 && memcmp(d, "\x89PNG\r\n\x1a\n", 8) == 0) return Format::kPng;
    if (n >= 6 && (memcmp(d, "GIF87a", 6) == 0 || memcmp(d, "GIF89a", 6) == 0)) return Format::kGif;
    if (n >= 2 && d[0] == 'B' && d[1] == 'M') return Format::kBmp;
    return Format::kUnknown;
  }

  /// Decodes the image into out (resized to the image). False if it is not supported.
  static bool decode(const uint8_t* d, size_t n, tinygpu::Surface<RGB>& out) {
    switch (detect(d, n)) {
      case Format::kJpeg:
        return decodeJpeg(d, n, out);
      case Format::kPng: {
        tinygpu::PNGParser<RGB> parser(out);
        return parser.decode(d, n);
      }
      case Format::kGif: {
        tinygpu::GIFParser<RGB> parser(out);
        return parser.decode(d, n);
      }
      case Format::kBmp: {
        if (!out.begin()) return false;
        tinygpu::BMPParser<RGB> parser(out);
        parser.write(d, n);
        return parser.isComplete();
      }
      default:
        return false;
    }
  }

  /// Scales src to fit into maxW x maxH (nearest neighbor; never enlarges).
  static void fit(tinygpu::Surface<RGB>& src, size_t maxW, size_t maxH, tinygpu::Surface<RGB>& out) {
    const size_t sw = src.width(), sh = src.height();
    size_t tw = sw, th = sh;
    if (sw > maxW || sh > maxH) {
      if (sw * maxH <= sh * maxW) {
        tw = sw * maxH / sh;
        th = maxH;
      } else {
        th = sh * maxW / sw;
        tw = maxW;
      }
    }
    if (tw == 0) tw = 1;
    if (th == 0) th = 1;
    out.resize(tw, th);
    out.begin();
    for (size_t y = 0; y < th; ++y)
      for (size_t x = 0; x < tw; ++x) out.setPixel(x, y, src.getPixel(x * sw / tw, y * sh / th));
  }

 private:
  static bool writeBlock(tinyjpeg::TinyJPEGDecoder& decoder, int16_t x, int16_t y, uint16_t w, uint16_t h,
                         uint16_t* data) {
    tinygpu::Surface<RGB>* dst = static_cast<tinygpu::Surface<RGB>*>(decoder.getUserData());
    if (dst == nullptr) return false;
    for (uint16_t j = 0; j < h; ++j) {
      for (uint16_t i = 0; i < w; ++i) {
        const int32_t px = x + i, py = y + j;
        if (px < 0 || py < 0 || px >= static_cast<int32_t>(dst->width()) || py >= static_cast<int32_t>(dst->height()))
          continue;
        const uint16_t raw = data[j * w + i];
        dst->setPixel(static_cast<size_t>(px), static_cast<size_t>(py),
                      RGB(static_cast<uint8_t>(((raw >> 11) & 0x1F) << 3), static_cast<uint8_t>(((raw >> 5) & 0x3F) << 2),
                          static_cast<uint8_t>((raw & 0x1F) << 3)));
      }
    }
    return true;
  }

  static bool decodeJpeg(const uint8_t* d, size_t n, tinygpu::Surface<RGB>& out) {
    tinyjpeg::TinyJPEGDecoder decoder;
    uint16_t w = 0, h = 0;
    if (decoder.getJpgSize(&w, &h, d, n) != JDR_OK || w == 0 || h == 0) return false;
    if (!out.resize(w, h) || !out.begin()) return false;
    decoder.setJpgScale(1);
    decoder.setUserData(&out);
    decoder.setCallback(&writeBlock);
    return decoder.drawJpg(0, 0, d, n) == JDR_OK;
  }
};

/// Shows a picture centered on the background; reports taps and swipes
/// (onTap, onSwipe of the GestureArea) and takes every other gesture.
class PictureWidget : public tinymd::GestureArea<RGB> {
 public:
  PictureWidget() { consumeAll = true; }
  RGB background = rgb(0xE0E0E0);  ///< around the picture (see AppStyle::screenColor())
  RGB textColor = rgb(0x000000);   ///< of the messages

  tinygpu::Surface<RGB>& picture() { return picture_; }
  void setHasPicture(bool has) { has_ = has; }
  void setMessage(const char* message) { message_ = message != nullptr ? message : ""; }

  void draw(tinygpu::ISurface<RGB>& target) override {
    target.fillRect(tinymd::toPx(bounds.x), tinymd::toPx(bounds.y), tinymd::toPx(bounds.w), tinymd::toPx(bounds.h),
                    background);
    if (has_) {
      const int32_t x = bounds.x + (bounds.w - static_cast<int32_t>(picture_.width())) / 2;
      const int32_t y = bounds.y + (bounds.h - static_cast<int32_t>(picture_.height())) / 2;
      // drawSprite leaves out the pixels of the background color: they look the same
      target.drawSprite(tinymd::toPx(x), tinymd::toPx(y), picture_, background);
    } else if (!message_.empty()) {
      tinygpu::IFont<RGB>& font = SystemFonts::body();
      font.drawText(target, static_cast<int16_t>(bounds.centerX() - textWidth(font, message_.c_str()) / 2),
                    static_cast<int16_t>(bounds.centerY()), message_.c_str(), textColor, background, false);
    }
  }

 private:
  tinygpu::Surface<RGB> picture_{1, 1, tinygpu::FontRGB565};
  bool has_ = false;
  std::string message_;
};

/**
 * @brief Shows an image file scaled to the screen. Swipe left / right for the
 * next / previous image of the folder; a tap shows or hides the title bar.
 */
class ImageViewerApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Images";
  static constexpr const char* kExtensions = ".bmp,.jpg,.jpeg,.png,.gif";

  static AppInfo& install(TinyOS& os, const char* name = kName) {
    return os.registerApp<ImageViewerApp>(name, icons::image).setColor(0x00897B).setFileTypes(kExtensions);
  }

  bool onBack() override { return menu_.onBack(); }

  void saveState(Intent& intent) override {
    intent = path_.empty() ? Intent() : Intent::view(path_);
  }

  const std::string& path() const { return path_; }
  /// True if the image was decoded.
  bool hasImage() const { return loaded_; }

 protected:
  void build(const Intent& intent) override {
    picture_.bounds = tinymd::Bounds(0, 0, width(), height());
    picture_.background = AppStyle::screenColor(context().isDarkMode());
    picture_.textColor = theme().colors.onBackground;
    picture_.onTap = [this]() { bar_.visible = !bar_.visible; };
    picture_.onSwipe = [this](bool next) { step_ = next ? 1 : -1; };
    bar_ = AppStyle::appBar(width(), "", theme());
    menu_.begin(context(), screen(), theme(), width(), height(), kExtensions);
    menu_.setFolder(intent.path.empty() ? "/" : path::parent(intent.path));
    menu_.onOpen = [this](const std::string& file) { load(file); };
    bar_.trailing = &menu_.button(bar_);
    screen().addWidget(picture_);
    screen().addFixedWidget(bar_);
    const std::string last = context().lastDocument();
    if (intent.isView()) {
      load(intent.path);
    } else if (!last.empty() && fileSystem() != nullptr && fileSystem()->exists(last)) {
      load(last);  // the image that was shown last
    } else {
      picture_.setMessage("Open an image in the file browser");
      bar_.setTitle(kName);
    }
  }

  bool tick(uint32_t) override {
    if (menu_.poll()) return true;
    if (step_ == 0) return false;
    const int step = step_;
    step_ = 0;
    const std::string next = neighbor(step);
    if (next.empty()) return false;
    load(next);
    return true;
  }

 private:
  PictureWidget picture_;
  tinymd::AppBar<RGB> bar_;
  FileMenu menu_;
  std::string path_;
  bool loaded_ = false;
  int step_ = 0;

  void load(const std::string& p) {
    path_ = p;
    bar_.setTitle(path::fileName(p).c_str());
    loaded_ = false;
    FileSystem* fs = fileSystem();
    std::vector<uint8_t> data;
    if (fs == nullptr || !fs->readBytes(p, data, TINYOS_IMAGE_MAX_BYTES)) {
      picture_.setMessage("The file cannot be read");
    } else {
      tinygpu::Surface<RGB> full(1, 1, tinygpu::FontRGB565);
      if (ImageDecoder::decode(data.data(), data.size(), full) && full.width() > 0 && full.height() > 0) {
        data.clear();
        data.shrink_to_fit();
        ImageDecoder::fit(full, static_cast<size_t>(width()), static_cast<size_t>(height()), picture_.picture());
        loaded_ = true;
        context().rememberDocument(p);
      } else {
        picture_.setMessage("Unsupported image");
      }
    }
    picture_.setHasPicture(loaded_);
    invalidate();
  }

  /// The image before / after the current one in its folder ("" if none).
  std::string neighbor(int step) {
    FileSystem* fs = fileSystem();
    if (fs == nullptr || path_.empty()) return "";
    const std::string dir = path::parent(path_);
    std::vector<std::string> images;
    for (const FileInfo& e : fs->listSorted(dir)) {
      if (!e.isDirectory && path::matchesExtension(e.name, kExtensions)) images.push_back(path::join(dir, e.name));
    }
    for (size_t i = 0; i < images.size(); ++i) {
      if (images[i] == path_) {
        const int j = static_cast<int>(i) + step;
        if (j < 0 || j >= static_cast<int>(images.size())) return "";
        return images[static_cast<size_t>(j)];
      }
    }
    return "";
  }
};

}  // namespace tinyos
