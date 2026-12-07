#pragma once
/**
 * @file AudioPlayback.h
 * @brief Plays WAV, MP3 and AAC files in the background (a TinyOS service)
 * with arduino-audio-tools and the helix codecs. Used by MediaPlayerApp.
 * Needs https://github.com/pschatzmann/arduino-audio-tools and
 * https://github.com/pschatzmann/codec-helix (libhelix).
 */
#include <memory>
#include <string>
#include <vector>

// MediaSupport.h (AudioTools.h) first: the Arduino library discovery finds a library by its top level header
#include "TinyOS/Apps/MediaSupport.h"
#include "AudioTools/AudioCodecs/CodecHelix.h"
#include "TinyOS/Config.h"
#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

/**
 * @brief Plays audio files: the decoder is chosen from the MIME type that
 * audio-tools' MimeResolver derives from the file extension ("audio/mpeg",
 * "audio/aac", "audio/vnd.wave"), and DecoderHelix (a MultiDecoder with the
 * helix MP3 and AAC decoders and the WAV decoder) decodes to the audio output
 * of MediaOutput.
 *
 * There is one instance (instance()). It runs as a TinyOS service, so the
 * music goes on while other apps are shown. The other files of the folder
 * form the playlist: at the end of a file the next one is played.
 */
class AudioPlayback {
 public:
  enum class State { kStopped, kPlaying, kPaused };

  /// The extensions that are played.
  static constexpr const char* kExtensions = ".wav,.mp3,.aac";
  /// Encoded bytes per read.
  static constexpr size_t kChunk = 512;
  /// Time spent decoding per update() (the output paces by blocking when its buffer is full).
  static constexpr uint32_t kBudgetMs = 8;

  /// Called when a file starts playing (e.g. to remember it).
  std::function<void(const std::string& path)> onPlay;

  static AudioPlayback& instance() {
    static AudioPlayback playback;
    return playback;
  }

  /// Starts playing the file (the previous one is stopped). False if the type
  /// is not supported, the file cannot be opened or there is no audio output.
  bool play(FileSystem& fs, const std::string path) {  // a copy: it may be an entry of the playlist
    stop();
    fs_ = &fs;
    path_ = path;
    error_.clear();
    buildPlaylist();
    mime_ = MediaOutput::mimeOf(path);
    if (mime_ == nullptr || !path::matchesExtension(path, kExtensions)) return fail("Unsupported audio file");
    audio_tools::AudioStream* out = MediaOutput::audio();
    if (out == nullptr) return fail("No audio output");
    file_ = fs.open(path);
    if (!file_) return fail("The file cannot be opened");
    owner_ = MediaOutput::claim([this]() { stopPlayback(); });
    mimeSource_.current = mime_;
    decoded_.setStream(*out);
    decoded_.begin();
    state_ = State::kPlaying;
    elapsedMs_ = 0;
    lastMs_ = millisNow();
    bytes_ = 0;
    ++revision_;
    if (onPlay) onPlay(path_);
    return true;
  }

  /// Stops and forgets the current file (e.g. a test of a restart).
  void unload() {
    stop();
    path_.clear();
    error_.clear();
    mime_ = nullptr;
    playlist_.clear();
    ++revision_;
  }

  /// Makes the file the current one without playing it (play / pause starts it).
  void select(FileSystem& fs, const std::string path) {
    stop();
    fs_ = &fs;
    path_ = path;
    error_.clear();
    mime_ = MediaOutput::mimeOf(path);
    buildPlaylist();
    ++revision_;
  }

  void pause() {
    if (state_ != State::kPlaying) return;
    state_ = State::kPaused;
    ++revision_;
  }
  void resume() {
    if (state_ != State::kPaused) return;
    state_ = State::kPlaying;
    lastMs_ = millisNow();
    ++revision_;
  }
  void toggle() { state_ == State::kPlaying ? pause() : resume(); }

  void stop() {
    if (state_ == State::kStopped && !file_) return;
    stopPlayback();
    MediaOutput::release(owner_);
  }

  /// The next / previous file of the playlist.
  bool next() { return step(1); }
  bool previous() { return step(-1); }

  /// Decodes the next part of the file: called by the TinyOS service.
  void update() {
    if (state_ != State::kPlaying || !file_) return;
    if (MediaOutput::isInterrupted()) {  // a phone call: wait (the time stands still)
      lastMs_ = millisNow();
      return;
    }
    const uint32_t start = millisNow();
    uint8_t buffer[kChunk];
    while (millisNow() - start < kBudgetMs) {
      const size_t n = file_->read(buffer, sizeof(buffer));
      if (n == 0) {
        // end of the file: next one of the folder, or stop
        if (!step(1)) stop();
        return;
      }
      bytes_ += n;
      decoded_.write(buffer, n);
    }
    const uint32_t now = millisNow();
    elapsedMs_ += now - lastMs_;
    lastMs_ = now;
  }

  State state() const { return state_; }
  bool isPlaying() const { return state_ == State::kPlaying; }
  const std::string& path() const { return path_; }
  const std::string& error() const { return error_; }
  /// The MIME type from the extension (e.g. "audio/mpeg"), or nullptr.
  const char* mime() const { return mime_; }
  /// Sample rate, channels and bits of the decoded audio (0 until known).
  audio_tools::AudioInfo audioInfo() { return decoder_.audioInfo(); }
  /// Read part of the file 0..1.
  float progress() {
    if (!file_) return state_ == State::kStopped ? 0.0f : 1.0f;
    const uint32_t size = file_->size();
    return size > 0 ? static_cast<float>(file_->position()) / size : 0.0f;
  }
  uint32_t elapsedMs() const { return elapsedMs_; }
  /// Encoded bytes decoded so far.
  uint32_t bytesDecoded() const { return bytes_; }
  /// The audio files of the folder of the current file.
  const std::vector<std::string>& playlist() const { return playlist_; }
  /// Changes whenever the state changes (for redrawing a GUI).
  uint32_t revision() const { return revision_; }

 private:
  struct ExtensionMime : public audio_tools::MimeSource {
    const char* current = nullptr;
    const char* mime() override { return current; }
  };

  AudioPlayback() {
    decoder_.setMimeSource(mimeSource_);
    decoded_.setDecoder(&decoder_);
  }

  audio_tools::DecoderHelix decoder_;
  ExtensionMime mimeSource_;
  audio_tools::EncodedAudioStream decoded_;
  FileSystem* fs_ = nullptr;
  std::unique_ptr<FileHandle> file_;
  std::string path_, error_;
  const char* mime_ = nullptr;
  std::vector<std::string> playlist_;
  State state_ = State::kStopped;
  uint32_t elapsedMs_ = 0, lastMs_ = 0, bytes_ = 0, revision_ = 0;
  int owner_ = 0;

  bool fail(const char* message) {
    error_ = message;
    ++revision_;
    return false;
  }

  /// Stops without giving the output back (also used when another player takes it).
  void stopPlayback() {
    if (state_ != State::kStopped) decoded_.end();
    file_.reset();
    state_ = State::kStopped;
    ++revision_;
  }

  void buildPlaylist() {
    playlist_.clear();
    if (fs_ == nullptr) return;
    const std::string dir = path::parent(path_);
    for (const FileInfo& e : fs_->listSorted(dir)) {
      if (!e.isDirectory && path::matchesExtension(e.name, kExtensions)) playlist_.push_back(path::join(dir, e.name));
    }
  }

  bool step(int delta) {
    if (fs_ == nullptr) return false;
    for (size_t i = 0; i < playlist_.size(); ++i) {
      if (playlist_[i] != path_) continue;
      const int j = static_cast<int>(i) + delta;
      if (j < 0 || j >= static_cast<int>(playlist_.size())) return false;
      return play(*fs_, playlist_[static_cast<size_t>(j)]);
    }
    return false;
  }
};

}  // namespace tinyos
