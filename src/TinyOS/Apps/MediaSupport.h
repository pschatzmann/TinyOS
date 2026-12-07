#pragma once
/**
 * @file MediaSupport.h
 * @brief What the audio and the video player share: the audio output, a
 * Stream on a TinyOS file, and the rule that only one player uses the audio
 * output at a time. Needs https://github.com/pschatzmann/arduino-audio-tools
 */
#include <functional>
#include <memory>
#include <string>

#include "AudioTools.h"
#include "AudioTools/CoreAudio/AudioMetaData/MimeResolver.h"
#include "TinyOS/Core/Interruption.h"
#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

/**
 * @brief An Arduino Stream that reads a TinyOS file (for audio-tools classes
 * that read from a Stream, e.g. VideoPlayer). Read only.
 */
class FileHandleStream : public Stream {
 public:
  FileHandleStream() = default;
  explicit FileHandleStream(std::unique_ptr<FileHandle> file) : file_(std::move(file)) {}

  void setFile(std::unique_ptr<FileHandle> file) {
    file_ = std::move(file);
    peeked_ = -1;
  }
  FileHandle* file() { return file_.get(); }
  void close() { file_.reset(); }
  explicit operator bool() const { return static_cast<bool>(file_); }

  int available() override {
    if (!file_) return 0;
    return file_->available() + (peeked_ >= 0 ? 1 : 0);
  }
  int read() override {
    if (peeked_ >= 0) {
      const int c = peeked_;
      peeked_ = -1;
      return c;
    }
    uint8_t c;
    return file_ && file_->read(&c, 1) == 1 ? c : -1;
  }
  int peek() override {
    if (peeked_ < 0) peeked_ = read();
    return peeked_;
  }
  /// Reads a block at once (Stream::readBytes() would read byte by byte).
  size_t readBytes(uint8_t* buffer, size_t length) {
    if (!file_ || length == 0) return 0;
    size_t n = 0;
    if (peeked_ >= 0) {
      buffer[n++] = static_cast<uint8_t>(peeked_);
      peeked_ = -1;
    }
    return n + file_->read(buffer + n, length - n);
  }
  size_t readBytes(char* buffer, size_t length) { return readBytes(reinterpret_cast<uint8_t*>(buffer), length); }
  size_t write(uint8_t) override { return 0; }
  size_t write(const uint8_t*, size_t) override { return 0; }

 private:
  std::unique_ptr<FileHandle> file_;
  int peeked_ = -1;
};

/**
 * @brief The audio output of the system (set by the sketch: I2S, an audio
 * board, MiniAudio on the desktop, ...) and who uses it.
 *
 * Only one player plays at a time: claim() stops the previous user, e.g. the
 * music when a video starts.
 *
 * An interruption (a phone call: beginInterruption()) is different: the
 * players do not stop but wait (Interruption::active()) and do not touch the
 * output; at the end the output gets the format of before back and they go
 * on. While it lasts, format() and setFormat() are about the format of before.
 */
class MediaOutput {
 public:
  /// The audio output used by the players (nullptr: no sound).
  static audio_tools::AudioStream*& audio() {
    static audio_tools::AudioStream* out = nullptr;
    return out;
  }

  /// Takes the audio output: the previous owner is stopped with its callback.
  /// Returns an id for release().
  static int claim(std::function<void()> stop) {
    State& s = state();
    if (s.stop) {
      auto previous = std::move(s.stop);
      s.stop = nullptr;
      previous();
    }
    s.stop = std::move(stop);
    return ++s.owner;
  }

  /// Gives the audio output back (only if id is still the owner).
  static void release(int id) {
    State& s = state();
    if (s.owner == id) s.stop = nullptr;
  }

  /// A phone call (or the like) takes the output for a while: the music, the
  /// videos and the alarms wait (see the class).
  static void beginInterruption() {
    if (!Interruption::active() && audio() != nullptr) state().saved = audio()->audioInfo();
    Interruption::begin();
  }
  /// The interruption is over: the format of before, and the players go on.
  static void endInterruption() {
    if (!Interruption::active()) return;
    Interruption::end();
    State& s = state();
    if (!Interruption::active() && audio() != nullptr && s.saved.sample_rate > 0) audio()->setAudioInfo(s.saved);
  }
  static bool isInterrupted() { return Interruption::active(); }

  /// The format of the output (during an interruption: the one of before).
  static audio_tools::AudioInfo format() {
    if (Interruption::active()) return state().saved;
    return audio() != nullptr ? audio()->audioInfo() : audio_tools::AudioInfo();
  }
  /// Sets the format of the output (during an interruption: at its end).
  static void setFormat(audio_tools::AudioInfo info) {
    if (Interruption::active()) {
      state().saved = info;
    } else if (audio() != nullptr) {
      audio()->setAudioInfo(info);
    }
  }

  /// The MIME type of a file from its extension (audio-tools MimeResolver),
  /// or nullptr if the extension is unknown.
  static const char* mimeOf(const std::string& p) {
    static audio_tools::MimeResolver resolver;
    return resolver.fromFilename(p.c_str());
  }

 private:
  struct State {
    std::function<void()> stop;
    int owner = 0;
    audio_tools::AudioInfo saved;  // the format before the interruption
  };
  static State& state() {
    static State s;
    return s;
  }
};

/// "m:ss"
inline std::string formatDuration(uint32_t ms) {
  char buf[16];
  const uint32_t s = ms / 1000;
  snprintf(buf, sizeof(buf), "%u:%02u", static_cast<unsigned>(s / 60), static_cast<unsigned>(s % 60));
  return buf;
}

}  // namespace tinyos
