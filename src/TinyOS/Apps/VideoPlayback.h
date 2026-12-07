#pragma once
/**
 * @file VideoPlayback.h
 * @brief Plays videos (AVI, MP4, MPEG, MPEG-TS with Motion-JPEG, MPEG-1 or
 * H.264 video and MP3 / AAC / PCM sound) with arduino-audio-tools'
 * VideoPlayer, and the picture widget that shows the frames (or a cover
 * tile). Used by MediaPlayerApp.
 * Needs https://github.com/pschatzmann/arduino-audio-tools, codec-helix and
 * TinyJPEG; H.264 (https://github.com/pschatzmann/TinyH264) and MPEG-1
 * (https://github.com/pschatzmann/TinyMPG) are added with
 * VideoDecoderRegistration.
 */
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// MediaSupport.h (AudioTools.h) first: the Arduino library discovery finds a library by its top level header
#include "TinyOS/Apps/MediaSupport.h"
#include "AudioTools/AudioCodecs/CodecAACHelix.h"
#include "AudioTools/AudioCodecs/CodecMP3Helix.h"
#include "AudioTools/AudioCodecs/CodecWAV.h"
#include "AudioTools/AudioCodecs/ContainerAVI.h"
#include "AudioTools/AudioCodecs/ContainerMP4.h"
#include "AudioTools/AudioCodecs/ContainerMPG.h"
#include "AudioTools/AudioCodecs/ContainerMTS.h"
#include "AudioTools/Video/CodecJPEG.h"
#include "AudioTools/Video/VideoPlayer.h"
#include "TinyGPU/Surface/SurfaceWithExternalBuffer.h"
#include "TinyOS/Config.h"
#include "TinyOS/FS/FileSystem.h"
#include "TinyOS/UI/MediaControls.h"
#include "TinyOS/UI/Icons.h"

namespace tinyos {

/**
 * @brief VideoOutput that keeps the newest decoded frame for the main thread.
 *
 * audio-tools decodes and renders video on its own task. The frames are not
 * drawn there: the display (and on the desktop SDL) is used by the main loop,
 * so the newest frame is copied here and present() draws it from update().
 */
class FrameMailbox : public audio_tools::VideoOutput {
 public:
  void setVideoInfoSource(audio_tools::VideoInfoSource& source) override { source_ = &source; }
  /// The decoder: the size and format of the decoded pictures (preferred to
  /// the container, which may not know them, e.g. MPEG-TS).
  void setDecoderInfoSource(audio_tools::VideoInfoSource* decoder) { decoder_ = decoder; }

  size_t write(const uint8_t* data, size_t len) override {
    audio_tools::VideoInfo info = decoder_ != nullptr ? decoder_->videoInfo() : audio_tools::VideoInfo();
    if (info.width == 0 && source_ != nullptr) info = source_->videoInfo();
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.assign(data, data + len);
    pendingInfo_ = info;
    hasNew_ = true;
    ++received_;
    return len;
  }

  /// Takes the newest frame (if there is a new one) into frame/info.
  bool take(std::vector<uint8_t>& frame, audio_tools::VideoInfo& info) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!hasNew_) return false;
    frame.swap(pending_);
    info = pendingInfo_;
    hasNew_ = false;
    return true;
  }

  void clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    hasNew_ = false;
    pending_.clear();
  }

  /// Number of frames that were decoded.
  uint32_t received() const { return received_; }

 private:
  audio_tools::VideoInfoSource* source_ = nullptr;
  audio_tools::VideoInfoSource* decoder_ = nullptr;
  std::mutex mutex_;
  std::vector<uint8_t> pending_;
  audio_tools::VideoInfo pendingInfo_;
  bool hasNew_ = false;
  volatile uint32_t received_ = 0;
};

/**
 * @brief A demuxer (e.g. DemuxerAVI) that counts the video frames it passes
 * on (to the render queue of VideoPlayer), so the reading of the file can be
 * paced.
 */
template <class DemuxerT>
class CountingDemuxer : public DemuxerT {
 public:
  void setOutputVideo(audio_tools::VideoOutput& out) override {
    counter_.target = &out;
    DemuxerT::setOutputVideo(counter_);
  }
  using DemuxerT::setOutputVideo;
  /// Video frames passed on since begin().
  uint32_t framesDemuxed() const { return counter_.frames; }
  bool begin() override {
    counter_.frames = 0;
    return DemuxerT::begin();
  }

 private:
  struct Counter : public audio_tools::VideoOutput {
    audio_tools::VideoOutput* target = nullptr;
    uint32_t frames = 0;
    size_t write(const uint8_t* data, size_t len) override {
      ++frames;
      return target != nullptr ? target->write(data, len) : len;
    }
    void flush() override {
      if (target != nullptr) target->flush();
    }
    void setSkipRender(bool skip) override {
      if (target != nullptr) target->setSkipRender(skip);
    }
    bool isKeyFrame(const uint8_t* data, size_t len) override {
      return target != nullptr && target->isKeyFrame(data, len);
    }
    void setVideoInfoSource(audio_tools::VideoInfoSource& source) override {
      if (target != nullptr) target->setVideoInfoSource(source);
    }
  } counter_;
};

/// The picture of the media player: the last video frame (centered on the
/// background), or the cover tile with an icon (e.g. for music); reports taps
/// (onTap of the GestureArea) and takes every other gesture.
class MediaPictureWidget : public tinymd::GestureArea<RGB> {
 public:
  MediaPictureWidget() { consumeAll = true; }
  RGB background = rgb(0xE0E0E0);  ///< around the picture (see AppStyle::screenColor())
  IconPainter icon = icons::music;  ///< of the cover tile (when there is no frame)
  /// A landscape video in a portrait area is turned by 90 degrees (clockwise:
  /// the top of the video is on the right), so that it fills more of the area
  /// (e.g. full screen on a portrait display).
  bool rotateLandscape = false;
  tinygpu::Surface<RGB> frame{1, 1, tinygpu::FontRGB565};
  bool hasFrame = false;

  /// The position of the frame on the screen.
  int32_t frameX() const { return bounds.x + (bounds.w - static_cast<int32_t>(frame.width())) / 2; }
  int32_t frameY() const { return bounds.y + (bounds.h - static_cast<int32_t>(frame.height())) / 2; }

  void draw(tinygpu::ISurface<RGB>& target) override {
    target.fillRect(tinymd::toPx(bounds.x), tinymd::toPx(bounds.y), tinymd::toPx(bounds.w), tinymd::toPx(bounds.h),
                    background);
    if (!hasFrame) {
      drawCoverTile(target, bounds, theme(), icon);
      return;
    }
    // drawSprite leaves out the pixels of the background color: they look the same
    target.drawSprite(tinymd::toPx(frameX()), tinymd::toPx(frameY()), frame, background);
  }
};

/**
 * @brief Plays a video file: the container (AVI, MP4, MPEG, MPEG-TS) and
 * the video codec are recognized from the data. Motion-JPEG is built in;
 * H.264 and MPEG-1 are added with VideoDecoderRegistration (each in a .cpp
 * file of its own: on the ESP32 one translation unit with all decoders is too
 * large for the linker, "l32r: literal target out of range").
 *
 * The frames are decoded by the render task of audio-tools and kept in a
 * FrameMailbox; present() scales the newest one into a MediaPictureWidget on
 * the main thread. update() reads the file at the speed of the video. The
 * sound goes to the audio output of MediaOutput (music that is playing is
 * stopped).
 *
 * Sound: MP3, AAC or PCM (MPEG-1 files usually have MP2 sound: they play
 * without it). MPEG-TS files do not tell their frame rate: they are played
 * at 25 frames per second. On a microcontroller Motion-JPEG is by far the
 * cheapest to decode, e.g.
 *   ffmpeg -i in.mp4 -vf "scale=320:-2,fps=15" -c:v mjpeg -q:v 5 -c:a mp3 out.avi
 * MP4 files need their index ("moov") at the start:
 *   ffmpeg -i in.mp4 -vf "scale=320:-2" -c:v libx264 -profile:v baseline -c:a aac -movflags +faststart out.mp4
 */
class VideoPlayback {
 public:
  /// Creates a video decoder for a pipeline (see VideoDecoderRegistration).
  using DecoderFactory = std::function<audio_tools::VideoDecoder*()>;

  /// The registered video decoders besides Motion-JPEG.
  static std::vector<DecoderFactory>& decoderFactories() {
    static std::vector<DecoderFactory> factories;
    return factories;
  }

  /// AVI, MP4 (also .m4v, .mov), MPEG program streams and MPEG transport streams.
  static constexpr const char* kExtensions = ".avi,.mp4,.m4v,.mov,.mpg,.mpeg,.ts";

  ~VideoPlayback() { stop(); }

  /// Opens the file and starts playing. False (see error()) if it cannot be played.
  bool start(FileSystem* fs, const std::string& path) {
    stop();
    ended_ = false;
    error_.clear();
    std::unique_ptr<FileHandle> file = fs != nullptr ? fs->open(path) : nullptr;
    if (!file) {
      error_ = "The file cannot be opened";
      return false;
    }
    stream_.setFile(std::move(file));
    stream_.setTimeout(0);  // no waiting for more data at the end of the file
    frames_.clear();
    lastInfo_ = audio_tools::VideoInfo();
    frames_.setDecoderInfoSource(nullptr);  // the decoder of the old pipeline is deleted
    // a new pipeline for every file: the decoders keep pointers to the player
    // they were added to (e.g. for the audio format), so they cannot be reused
    // with a new player
    pipeline_.reset(new Pipeline());
    Pipeline& pl = *pipeline_;
    audio_tools::VideoPlayer& p = pl.player;
    p.addDemuxer(pl.avi);
    p.addDemuxer(pl.mp4);
    p.addDemuxer(pl.mpg);
    p.addDemuxer(pl.mts);
    p.addVideoDecoder(pl.mjpeg);
    for (DecoderFactory& create : decoderFactories()) {
      pl.decoders.emplace_back(create());
      p.addVideoDecoder(*pl.decoders.back());
    }
    p.setVideoOutput(frames_);
    audio_tools::AudioStream* out = MediaOutput::audio();
    if (out != nullptr) {
      owner_ = MediaOutput::claim([this]() { pause(); });
      p.setAudioOutput(*out);
      p.addAudioDecoder(pl.mp3, "audio/mpeg");
      p.addAudioDecoder(pl.aac, "audio/aac");
      p.addAudioDecoder(pl.wav, "audio/vnd.wave");
    }
    // The frames are scheduled by the wall clock, not by the audio clock: the
    // render task of PacedVideoOutput waits for the presentation time of a frame
    // without checking for the end of the task, so with an audio clock that stops
    // (pause, end of the sound, a video without sound) end() would never return.
    // The sound is paced by the audio output itself.
    p.setUseAudioClock(false);
    p.setMaxQueuedIFrames(0);  // every MJPEG frame is a key frame
    frames_.setDecoderInfoSource(&p.videoDecoder());
    if (!p.begin(stream_)) {
      error_ = "The video cannot be played";
      stop();
      return false;
    }
    active_ = playing_ = true;
    lastMs_ = millisNow();
    elapsedMs_ = 0;
    shown_ = 0;
    return true;
  }

  void stop() {
    if (active_ && pipeline_) pipeline_->player.end();
    active_ = playing_ = false;
    stream_.close();
    MediaOutput::release(owner_);
  }

  /// Back to the start (stopped, not ended).
  void rewind() {
    stop();
    ended_ = false;
    elapsedMs_ = 0;
  }

  void pause() {
    if (!playing_) return;
    elapsedMs_ += millisNow() - lastMs_;
    playing_ = false;
  }
  void resume() {
    if (!active_ || playing_) return;
    playing_ = true;
    lastMs_ = millisNow();
  }

  /// Reads the file (at the speed of the video). True when the video just ended.
  bool update() {
    if (!playing_) return false;
    if (MediaOutput::isInterrupted()) {  // a phone call: the video pauses (play goes on)
      pause();
      return false;
    }
    const uint32_t begin = millisNow();
    while (millisNow() - begin < kBudgetMs && !aheadOfTime()) {
      if (pipeline_->player.copy() == 0) {
        elapsedMs_ += millisNow() - lastMs_;
        playing_ = false;
        ended_ = true;
        return true;
      }
    }
    return false;
  }

  /// Takes the newest frame into the picture (scaled, aspect ratio kept;
  /// turned by 90 degrees, see MediaPictureWidget::rotateLandscape).
  /// Returns 0 if there is none, 1 for a new frame of the same size (only the
  /// picture needs to be drawn), 2 if the size changed (the whole screen).
  int present(MediaPictureWidget& picture) {
    audio_tools::VideoInfo info;
    if (!frames_.take(frame_, info) || info.width == 0 || info.height == 0) return 0;
    lastInfo_ = info;
    return render(picture, info);
  }

  /// Draws the last frame again into the picture (e.g. after its size
  /// changed). False if there is none.
  bool redraw(MediaPictureWidget& picture) { return lastInfo_.width > 0 && render(picture, lastInfo_) > 0; }

 private:
  int render(MediaPictureWidget& picture, const audio_tools::VideoInfo& info) {
    const size_t srcW = info.width, srcH = info.height;
    const bool i420 = info.format == audio_tools::VideoFormat::I420;
    const size_t needed = i420 ? srcW * srcH * 3 / 2 : srcW * srcH * 2;
    if (frame_.size() < needed) return 0;
    const size_t areaW = static_cast<size_t>(picture.bounds.w), areaH = static_cast<size_t>(picture.bounds.h);
    const bool rotate = picture.rotateLandscape && srcW > srcH && areaH > areaW;
    // the size of the (turned) video, scaled into the area
    const size_t fitW = rotate ? srcH : srcW, fitH = rotate ? srcW : srcH;
    size_t tw = areaW, th = fitH * areaW / fitW;
    if (th > areaH) {
      th = areaH;
      tw = fitW * areaH / fitH;
    }
    if (tw == 0 || th == 0) return 0;
    tinygpu::Surface<RGB>& out = picture.frame;
    const bool resized = !picture.hasFrame || out.width() != tw || out.height() != th;
    if (resized) {
      out.resize(tw, th);
      out.begin();
    }
    tinygpu::SurfaceWithExternalBuffer<RGB> rgb;
    if (!i420) {
      rgb.setExternalBuffer(frame_.data(), frame_.size());
      rgb.resize(srcW, srcH);
    }
    const uint8_t* yPlane = frame_.data();
    const uint8_t* uPlane = yPlane + srcW * srcH;
    const uint8_t* vPlane = uPlane + (srcW / 2) * (srcH / 2);
    for (size_t y = 0; y < th; ++y) {
      for (size_t x = 0; x < tw; ++x) {
        // the source pixel of (x, y): turned clockwise, the top row of the video is the right column
        size_t sx, sy;
        if (rotate) {
          sx = y * srcW / th;
          sy = srcH - 1 - x * srcH / tw;
        } else {
          sx = x * srcW / tw;
          sy = y * srcH / th;
        }
        if (i420) {
          const size_t c = (sy / 2) * (srcW / 2) + sx / 2;
          out.setPixel(x, y, yuv(yPlane[sy * srcW + sx], uPlane[c], vPlane[c]));
        } else {
          out.setPixel(x, y, rgb.getPixel(sx, sy));
        }
      }
    }
    picture.hasFrame = true;
    ++shown_;
    return resized ? 2 : 1;
  }

 public:
  bool isPlaying() const { return playing_; }
  /// A file is open (playing or paused).
  bool isActive() const { return active_; }
  /// The video was played to its end.
  bool hasEnded() const { return ended_; }
  const std::string& error() const { return error_; }
  /// Read part of the file 0..1.
  float progress() {
    if (ended_) return 1.0f;
    FileHandle* f = stream_.file();
    return f != nullptr && f->size() > 0 ? static_cast<float>(f->position()) / f->size() : 0.0f;
  }
  uint32_t elapsedMs() const { return elapsedMs_ + (playing_ ? millisNow() - lastMs_ : 0); }
  /// Size and frame rate (0 until known; MPEG-TS has no frame rate).
  audio_tools::VideoInfo videoInfo() {
    if (!pipeline_) return audio_tools::VideoInfo();
    audio_tools::VideoInfo info = pipeline_->player.demuxer().getVideoInfo();
    if (info.width == 0) {  // the container does not tell: the size of the decoded pictures
      const audio_tools::VideoInfo decoded = pipeline_->player.videoDecoder().videoInfo();
      info.width = decoded.width;
      info.height = decoded.height;
    }
    return info;
  }
  /// The container, e.g. "AVI" ("" until it is known).
  const char* containerName() {
    if (!pipeline_) return "";
    const audio_tools::Demuxer* d = pipeline_->player.demuxer().selectedDemuxer();
    if (d == &pipeline_->avi) return "AVI";
    if (d == &pipeline_->mp4) return "MP4";
    if (d == &pipeline_->mpg) return "MPEG";
    if (d == &pipeline_->mts) return "MPEG-TS";
    return "";
  }
  /// Frames decoded / shown since the start of the video.
  uint32_t framesDecoded() const { return frames_.received(); }
  uint32_t framesShown() const { return shown_; }

 private:
  static constexpr uint32_t kBudgetMs = 10;
  static constexpr uint32_t kLeadFrames = 3;
  /// The frame rate of a video that does not tell its own.
  static constexpr float kDefaultFps = 25.0f;

  /// The audio-tools pipeline of one file (the player is declared last: it is deleted first).
  struct Pipeline {
    CountingDemuxer<audio_tools::DemuxerAVI> avi;
    CountingDemuxer<audio_tools::DemuxerMP4> mp4;
    CountingDemuxer<audio_tools::DemuxerMPG> mpg;
    CountingDemuxer<audio_tools::DemuxerMTS> mts;
    audio_tools::MJPEGDecoder mjpeg;
    std::vector<std::unique_ptr<audio_tools::VideoDecoder>> decoders;  // the registered ones
    audio_tools::MP3DecoderHelix mp3;
    audio_tools::AACDecoderHelix aac;
    audio_tools::WAVDecoder wav;
    audio_tools::VideoPlayer player;
    /// Video frames passed on (only the demuxer of the file counts).
    uint32_t framesDemuxed() const {
      return avi.framesDemuxed() + mp4.framesDemuxed() + mpg.framesDemuxed() + mts.framesDemuxed();
    }
  };
  FrameMailbox frames_;
  FileHandleStream stream_;
  std::unique_ptr<Pipeline> pipeline_;

  bool playing_ = false, active_ = false, ended_ = false;
  int owner_ = 0;
  uint32_t elapsedMs_ = 0, lastMs_ = 0, shown_ = 0;
  std::vector<uint8_t> frame_;  // the last frame
  audio_tools::VideoInfo lastInfo_;
  std::string error_;

  /// True if the frames read so far reach further than kLeadFrames beyond the
  /// playback time: the file is read at the speed of the video (and the sound
  /// in it), not as fast as possible.
  bool aheadOfTime() {
    float fps = videoInfo().fps;
    // no frame rate (MPEG-TS has none in its headers, or the header was not read yet)
    if (fps <= 0) fps = kDefaultFps;
    const uint32_t ms = elapsedMs_ + (millisNow() - lastMs_);
    return pipeline_->framesDemuxed() > static_cast<uint32_t>(ms * fps / 1000.0f) + kLeadFrames;
  }

  static RGB yuv(uint8_t y, uint8_t u, uint8_t v) {
    const int c = y - 16, d = u - 128, e = v - 128;
    auto clip = [](int x) { return static_cast<uint8_t>(x < 0 ? 0 : x > 255 ? 255 : x); };
    return RGB(clip((298 * c + 409 * e + 128) >> 8), clip((298 * c - 100 * d - 208 * e + 128) >> 8),
               clip((298 * c + 516 * d + 128) >> 8));
  }
};

/**
 * @brief Adds a video decoder of arduino-audio-tools to every VideoPlayback,
 * as a global object, e.g. in a .cpp file of its own:
 * @code
 *   // h264.cpp
 *   #include "AudioTools/Video/CodecH264.h"  // TinyH264
 *   #include "TinyOS/Apps/VideoPlayback.h"
 *   static tinyos::VideoDecoderRegistration<audio_tools::H264Decoder> h264;
 * @endcode
 */
template <class DecoderT>
struct VideoDecoderRegistration {
  VideoDecoderRegistration() {
    VideoPlayback::decoderFactories().push_back([]() -> audio_tools::VideoDecoder* { return new DecoderT(); });
  }
};

}  // namespace tinyos
