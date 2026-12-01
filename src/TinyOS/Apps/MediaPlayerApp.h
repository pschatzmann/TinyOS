#pragma once
/**
 * @file MediaPlayerApp.h
 * @brief The media player: music (WAV, MP3, AAC) and videos (AVI, MP4, MPEG,
 * MPEG-TS) in one app, with arduino-audio-tools.
 * Needs https://github.com/pschatzmann/arduino-audio-tools,
 * https://github.com/pschatzmann/codec-helix, TinyJPEG, TinyMPG and TinyH264.
 */
#include <string>
#include <vector>

// AudioPlayback.h (AudioTools.h) first: the Arduino library discovery finds a library by its top level header
#include "TinyOS/Apps/AudioPlayback.h"
#include "TinyOS/Apps/VideoPlayback.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/UI/AppStyle.h"
#include "TinyOS/UI/FileMenu.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/UI/MediaControls.h"

namespace tinyos {

/**
 * @brief Plays music and videos: the app bar with the menu (Open, About, Exit), the
 * picture (the video, or a cover tile with the music icon), title, info,
 * progress, time and the buttons previous / play-pause / stop / next for the
 * media files of the folder (MediaControls); About in the menu lists the
 * supported formats.
 *
 * A video starts full screen (no bars and controls; a landscape video on a
 * portrait display is turned by 90 degrees); a tap on it switches between
 * full screen and the regular display, back leaves full screen. A tap on the
 * cover of music pauses it.
 *
 * - Music (.wav, .mp3, .aac) is played by AudioPlayback, a TinyOS service:
 *   it goes on when the app is left, with the next music file of the folder
 *   at the end of a file.
 * - Videos (AVI, MP4, MPEG, MPEG-TS with Motion-JPEG, MPEG-1 or H.264) are
 *   played by VideoPlayback while the app is shown; at the end the next file
 *   of the folder is played (music or video).
 *
 * Opening a file (e.g. in Files) plays it; started from the home screen the
 * app shows the file of last time, ready to play.
 */
class MediaPlayerApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Media";
  /// The extensions of the music and the video files.
  static constexpr const char* kExtensions = ".wav,.mp3,.aac,.avi,.mp4,.m4v,.mov,.mpg,.mpeg,.ts";

  /// Registers the player and the service that plays the music in the
  /// background. out: the audio output (e.g. I2SStream, AudioBoardStream,
  /// MiniAudioStream), already started; nullptr: videos without sound (music
  /// cannot be played then). Call it once per TinyOS.
  static AppInfo& install(TinyOS& os, audio_tools::AudioStream* out, const char* name = kName) {
    if (out != nullptr) MediaOutput::audio() = out;
    os.addService([]() { AudioPlayback::instance().update(); });
    os.addWakeLock([]() { return AudioPlayback::instance().isPlaying(); });  // no sleep while playing
    // every started file is remembered, also the next ones played in the background
    const std::string appName = name;
    AudioPlayback::instance().onPlay = [&os, appName](const std::string& file) {
      os.settings().set(appName, Settings::kLastDocument, file);
    };
    return os.registerApp<MediaPlayerApp>(name, icons::music).setColor(0xD81B60).setFileTypes(kExtensions);
  }

  /// True for a video file (else music).
  static bool isVideo(const std::string& file) { return path::matchesExtension(file, VideoPlayback::kExtensions); }

  ~MediaPlayerApp() override { video_.stop(); }

  void end() override { video_.stop(); }  // the music goes on

  bool onBack() override {
    if (context().isFullScreen()) {  // full screen video: back to the regular display
      context().setFullScreen(false);
      return true;
    }
    return menu_.onBack();
  }

  /// Full screen on / off (AppContext::setFullScreen()): the picture fills the
  /// display, or the regular layout with the bars and controls.
  bool onFullScreenChanged(bool) override {
    applyLayout();
    return true;  // the video goes on
  }

  /// The file that is shown (not played again when the app is restored).
  void saveState(Intent& intent) override { intent = path_.empty() ? Intent() : Intent(kActionMain, path_); }

  bool keepAwake() const override { return video_.isPlaying(); }

  /// The file that is shown ("" if none).
  const std::string& path() const { return path_; }
  /// True while the shown file plays.
  bool isPlaying() const {
    if (isVideo(path_)) return video_.isPlaying();
    const AudioPlayback& a = AudioPlayback::instance();
    return a.isPlaying() && a.path() == path_;
  }
  /// Video frames decoded / shown since the start of the video.
  uint32_t framesDecoded() const { return video_.framesDecoded(); }
  uint32_t framesShown() const { return video_.framesShown(); }
  /// Why the video could not be played ("" if it could).
  const std::string& videoError() const { return video_.error(); }
  /// The video pipeline (e.g. for tests: videoInfo(), containerName()).
  VideoPlayback& videoPlayback() { return video_; }
  /// As the play / pause button: plays the shown file (from the start if it
  /// was stopped or ended) or pauses / resumes it.
  void playPause() {
    if (path_.empty()) return;
    if (isVideo(path_)) {
      if (!video_.isActive() || video_.hasEnded()) {
        pending_ = path_;  // from the start
      } else if (video_.isPlaying()) {
        video_.pause();
      } else {
        video_.resume();
      }
    } else {
      AudioPlayback& a = AudioPlayback::instance();
      if (a.path() != path_ || a.state() == AudioPlayback::State::kStopped) {
        pending_ = path_;
      } else {
        a.toggle();
      }
    }
    updateControls();
    invalidate();
  }
  /// Plays the next file of the folder at the end of a video (default: true).
  void setAutoNext(bool next) { autoNext_ = next; }

 protected:
  void build(const Intent& intent) override {
    // the controls are laid out for the regular display (also when the app starts full screen)
    const int32_t w = width();
    const int32_t h = context().isFullScreen() ? height() - TINYOS_STATUS_BAR_HEIGHT - TINYOS_NAV_BAR_HEIGHT : height();
    regularW_ = w;
    regularH_ = h;
    bar_ = AppStyle::appBar(w, kName, theme());
    menu_.begin(context(), screen(), theme(), w, h, kExtensions);
    menu_.onShow = [this]() {  // the frames would be drawn over the menu
      video_.pause();
      updateControls();
    };
    menu_.onOpen = [this](const std::string& file) { play(file); };
    menu_.setAbout("Supported formats",
                   "Music: WAV, MP3, AAC\n"
                   "Video: AVI, MP4 (.mp4, .m4v, .mov), MPEG (.mpg, .mpeg), MPEG-TS (.ts)\n"
                   "Video codecs: Motion-JPEG, H.264 (baseline), MPEG-1\n"
                   "Sound of videos: MP3, AAC, PCM\n"
                   "Motion-JPEG plays best on a microcontroller.");
    bar_.trailing = &menu_.button(bar_);
    screen().addFixedWidget(bar_);

    // a tap on a video: full screen on / off; on the cover of music: pause
    picture_.onTap = [this]() {
      if (isVideo(path_)) {
        context().setFullScreen(!context().isFullScreen());
      } else {
        playPause();
      }
    };
    screen().addWidget(picture_);

    controls_.build(screen(), theme(), w, h, true);
    controls_.onPlayPause = [this]() { playPause(); };
    controls_.onStop = [this]() { stop(); };
    // the files of the folder (played from tick())
    controls_.onPrevious = [this]() { pending_ = neighbor(-1); };
    controls_.onNext = [this]() { pending_ = neighbor(1); };

    AudioPlayback& a = AudioPlayback::instance();
    FileSystem* fs = fileSystem();
    const std::string last = context().lastDocument();
    if (intent.isView() && !intent.path.empty()) {
      // opened (e.g. in Files): played, unless it is the music that is playing
      if (!isVideo(intent.path) && a.path() == intent.path && a.state() != AudioPlayback::State::kStopped) {
        select(intent.path);
      } else {
        play(intent.path);
      }
    } else if (!intent.path.empty() && fs != nullptr && fs->exists(intent.path)) {
      select(intent.path);  // restored (see saveState())
    } else if (!a.path().empty() && a.state() != AudioPlayback::State::kStopped) {
      select(a.path());  // the music that plays in the background
    } else if (!last.empty() && fs != nullptr && fs->exists(last)) {
      select(last);  // the file of last time, ready to play
    } else {
      controls_.setTitle("Open a file with the menu");
    }
    // full screen only for a video that plays
    if (context().isFullScreen() && !(isVideo(path_) && video_.isActive())) context().setFullScreen(false);
    applyLayout();
    updateControls();
  }

  bool tick(uint32_t now) override {
    bool redraw = menu_.poll();
    if (!pending_.empty()) {
      const std::string file = pending_;
      pending_.clear();
      play(file);
      redraw = true;
    }
    if (isVideo(path_)) {
      if (video_.update()) {  // the end of the video
        if (autoNext_) pending_ = neighbor(1);  // "" at the last one
        if (pending_.empty() && context().isFullScreen()) context().setFullScreen(false);
        updateControls();
        redraw = true;
      }
      const int frame = video_.present(picture_);
      if (frame == 2) {
        redraw = true;  // the whole screen (the background around the picture)
      } else if (frame == 1 && !screen().isDialogPresented()) {
        // only the picture, unless a menu or dialog is on top
        context().board().display().writeData(picture_.frame, tinymd::toPx(picture_.frameX()),
                                              tinymd::toPx(picture_.frameY()));
      }
      if (now - lastUiMs_ >= kVideoControlsMs) {
        lastUiMs_ = now;
        updateControls();
        redraw = true;
      }
      return redraw;
    }
    AudioPlayback& a = AudioPlayback::instance();
    // the next music file of the folder, started in the background
    if (!a.path().empty() && a.path() != path_ && a.state() != AudioPlayback::State::kStopped) {
      select(a.path());
      redraw = true;
    }
    if (a.revision() != revision_ || (a.isPlaying() && now - lastUiMs_ >= kMusicControlsMs)) {
      lastUiMs_ = now;
      updateControls();
      redraw = true;
    }
    return redraw;
  }

 private:
  /// Interval of the progress / time update (a redraw of the whole screen).
  static constexpr uint32_t kVideoControlsMs = 500;
  static constexpr uint32_t kMusicControlsMs = 250;

  tinymd::AppBar<RGB> bar_;
  FileMenu menu_;
  MediaPictureWidget picture_;
  MediaControls controls_;
  VideoPlayback video_;
  std::string path_, pending_;
  std::vector<std::string> playlist_;
  bool autoNext_ = true;
  int32_t regularW_ = 0, regularH_ = 0;  // the size of the app without full screen
  uint32_t revision_ = UINT32_MAX, lastUiMs_ = 0;

  /// Plays the file; it is remembered also if it cannot be played (e.g. no
  /// audio output), so that the app shows it again at the next start.
  void play(const std::string& file) {
    if (file.empty()) return;
    context().rememberDocument(file);
    select(file);
    AudioPlayback& a = AudioPlayback::instance();
    if (isVideo(file)) {
      a.stop();
      if (video_.start(fileSystem(), file)) context().setFullScreen(true);  // a video starts full screen
    } else {
      video_.rewind();
      if (fileSystem() != nullptr) a.play(*fileSystem(), file);
    }
    updateControls();
    invalidate();
  }

  /// Makes the file the shown one (without playing it) with the media files of its folder.
  void select(const std::string& file) {
    if (file != path_) video_.rewind();
    path_ = file;
    playlist_ = MediaControls::filesOfFolder(fileSystem(), path::parent(file), kExtensions);
    controls_.setTitle(path::fileName(path_));
    menu_.setFolder(path::parent(path_));
    picture_.icon = isVideo(path_) ? icons::video : icons::music;
    picture_.hasFrame = false;
    if (!isVideo(path_) && context().isFullScreen()) context().setFullScreen(false);
    invalidate();
  }

  /// The picture over the whole display (full screen), or the regular layout.
  void applyLayout() {
    const bool full = context().isFullScreen();
    bar_.visible = !full;
    controls_.setVisible(!full);
    if (full) {
      picture_.bounds = tinymd::Bounds(0, 0, width(), height());
      picture_.background = rgb(0x000000);
    } else {
      picture_.bounds = MediaControls::coverArea(regularW_, regularH_, true);
      if (picture_.bounds.h < 40) picture_.bounds.h = 40;  // room for a video also on short screens
      picture_.background = AppStyle::screenColor(context().isDarkMode());
    }
    picture_.rotateLandscape = full;
    picture_.hasFrame = false;
    if (isVideo(path_) && video_.isActive()) video_.redraw(picture_);  // the last frame in the new size
    screen().setScrollOffset(0);
    invalidate();
  }

  /// The file before / after the current one in the playlist ("" if none).
  std::string neighbor(int step) const {
    for (size_t i = 0; i < playlist_.size(); ++i) {
      if (playlist_[i] != path_) continue;
      const int j = static_cast<int>(i) + step;
      if (j < 0 || j >= static_cast<int>(playlist_.size())) return "";
      return playlist_[static_cast<size_t>(j)];
    }
    return "";
  }

  /// Stop: back to the start (a video shows the cover again).
  void stop() {
    if (isVideo(path_)) {
      video_.rewind();
      picture_.hasFrame = false;
    } else if (AudioPlayback::instance().path() == path_) {
      AudioPlayback::instance().stop();
    }
    updateControls();
    invalidate();
  }

  void updateControls() {
    if (isVideo(path_)) {
      controls_.setPlaying(video_.isPlaying());
      controls_.setProgress(video_.isActive() || video_.hasEnded() ? video_.progress() : 0.0f);
      const audio_tools::VideoInfo info = video_.videoInfo();
      if (!video_.error().empty()) {
        controls_.setInfo(video_.error());
      } else if (video_.isActive() && info.width > 0) {
        char buf[64];
        int n = snprintf(buf, sizeof(buf), "%s  -  %u x %u", video_.containerName(), static_cast<unsigned>(info.width),
                         static_cast<unsigned>(info.height));
        if (info.fps > 0 && n > 0 && n < static_cast<int>(sizeof(buf))) {
          snprintf(buf + n, sizeof(buf) - n, "  -  %.0f fps", info.fps);
        }
        controls_.setInfo(buf);
      } else {
        controls_.setInfo("");
      }
      std::string t;
      if (video_.isActive() || video_.hasEnded()) {
        t = formatDuration(video_.elapsedMs());
        if (video_.hasEnded()) {
          t += "  (finished)";
        } else if (!video_.isPlaying()) {
          t += "  (paused)";
        }
      }
      controls_.setTime(t);
      return;
    }
    AudioPlayback& a = AudioPlayback::instance();
    revision_ = a.revision();
    const bool current = !path_.empty() && a.path() == path_;
    controls_.setPlaying(current && a.isPlaying());
    std::string info;
    if (current && !a.error().empty()) {
      info = a.error();
    } else if (current && a.mime() != nullptr) {
      info = a.mime();
      audio_tools::AudioInfo ai = a.audioInfo();
      if (ai.sample_rate > 0) {
        info += "  -  " + std::to_string(ai.sample_rate) + " Hz";
        info += ai.channels == 1 ? "  mono" : "  stereo";
      }
    } else if (!path_.empty() && MediaOutput::mimeOf(path_) != nullptr) {
      info = MediaOutput::mimeOf(path_);
    }
    controls_.setInfo(info);
    controls_.setProgress(current ? a.progress() : 0.0f);
    std::string t;
    if (current && a.state() != AudioPlayback::State::kStopped) {
      t = formatDuration(a.elapsedMs());
      if (a.state() == AudioPlayback::State::kPaused) t += "  (paused)";
    }
    controls_.setTime(t);
  }
};

}  // namespace tinyos
