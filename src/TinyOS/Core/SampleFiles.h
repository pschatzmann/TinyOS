#pragma once
/**
 * @file SampleFiles.h
 * @brief The folders of the apps and a few sample documents (a text, a
 * picture and a sound) for an empty storage.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include <string>

#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

/**
 * @brief Creates /Documents, /Books, /Pictures, /Music and /Videos with a
 * welcome text, a to-do list, a picture and a sound, unless the storage has
 * /Documents already.
 */
class SampleFiles {
 public:
  /// Creates the folders and a few documents on an empty storage.
  static void create(FileSystem& fs) {
    if (fs.exists("/Documents")) return;
    fs.makeDirectory("/Documents");
    fs.makeDirectory("/Books");
    fs.makeDirectory("/Pictures");
    fs.makeDirectory("/Music");
    fs.makeDirectory("/Videos");
    fs.writeText("/Music/tone.wav", toneWAV(22050, 3.0f, 440.0f));
    fs.writeText("/Documents/welcome.txt",
                 "Welcome to TinyOS!\n\n"
                 "The buttons at the bottom work like on Android: back, home and the recent apps.\n\n"
                 "Tap a file in Files to open it with its app: text files in the Editor, "
                 "books (.mobi, .azw3) in the E-Book reader and pictures (.bmp, .jpg, .png, .gif) "
                 "in Images, music (.mp3, .aac, .wav) and videos (.avi, .mp4, .mpg, .ts) in Media. "
                 "Copy your books into the Books folder, music into Music and videos into Videos.\n");
    fs.writeText("/Documents/todo.md",
                 "# To do\n\n- Copy books to /Books\n- Set up the mail account\n- Write an app with "
                 "TinyOS::registerApp()\n");
    fs.writeText("/Pictures/gradient.bmp", gradientBMP(160, 120));
  }

  /// A 16 bit mono WAV file with a sine tone that fades out.
  static std::string toneWAV(uint32_t sampleRate, float seconds, float frequency) {
    const uint32_t samples = static_cast<uint32_t>(sampleRate * seconds);
    std::string wav(44 + samples * 2, '\0');
    auto put = [&wav](size_t pos, uint32_t v, int bytes) {
      for (int i = 0; i < bytes; ++i) wav[pos + i] = static_cast<char>((v >> (8 * i)) & 0xFF);
    };
    memcpy(&wav[0], "RIFF", 4);
    put(4, static_cast<uint32_t>(wav.size() - 8), 4);
    memcpy(&wav[8], "WAVEfmt ", 8);
    put(16, 16, 4);
    put(20, 1, 2);  // PCM
    put(22, 1, 2);  // mono
    put(24, sampleRate, 4);
    put(28, sampleRate * 2, 4);
    put(32, 2, 2);
    put(34, 16, 2);
    memcpy(&wav[36], "data", 4);
    put(40, samples * 2, 4);
    for (uint32_t i = 0; i < samples; ++i) {
      const float fade = 1.0f - static_cast<float>(i) / samples;
      const int16_t v = static_cast<int16_t>(8000.0f * fade * sinf(6.2831853f * frequency * i / sampleRate));
      put(44 + i * 2, static_cast<uint16_t>(v), 2);
    }
    return wav;
  }

  /// A 24 bit BMP with a color gradient.
  static std::string gradientBMP(uint32_t w, uint32_t h) {
    const uint32_t rowSize = (w * 3 + 3) & ~3u;
    std::string bmp(54 + rowSize * h, '\0');
    auto put32 = [&bmp](size_t pos, uint32_t v) {
      for (int i = 0; i < 4; ++i) bmp[pos + i] = static_cast<char>((v >> (8 * i)) & 0xFF);
    };
    bmp[0] = 'B';
    bmp[1] = 'M';
    put32(2, static_cast<uint32_t>(bmp.size()));
    put32(10, 54);
    put32(14, 40);
    put32(18, w);
    put32(22, h);
    bmp[26] = 1;
    bmp[28] = 24;
    put32(34, rowSize * h);
    for (uint32_t y = 0; y < h; ++y) {
      for (uint32_t x = 0; x < w; ++x) {
        const size_t p = 54 + y * rowSize + x * 3;
        const uint32_t dx = x * 255 / w, dy = y * 255 / h;
        bmp[p] = static_cast<char>(255 - dy);                       // blue
        bmp[p + 1] = static_cast<char>((dx + dy) / 2);              // green
        bmp[p + 2] = static_cast<char>(dx);                         // red
        // a white circle in the middle
        const int32_t cx = static_cast<int32_t>(x) - static_cast<int32_t>(w / 2);
        const int32_t cy = static_cast<int32_t>(y) - static_cast<int32_t>(h / 2);
        if (cx * cx + cy * cy < static_cast<int32_t>(h * h / 16)) bmp[p] = bmp[p + 1] = bmp[p + 2] = static_cast<char>(255);
      }
    }
    return bmp;
  }
};

}  // namespace tinyos
