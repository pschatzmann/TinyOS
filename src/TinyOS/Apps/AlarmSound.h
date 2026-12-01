#pragma once
/**
 * @file AlarmSound.h
 * @brief The sound of a ringing alarm or timer (AlarmClock) on an audio
 * output of arduino-audio-tools.
 * Needs https://github.com/pschatzmann/arduino-audio-tools.
 */
#include <string.h>

// MediaSupport.h (AudioTools.h) first: the Arduino library discovery finds a library by its top level header
#include "TinyOS/Apps/MediaSupport.h"
#include "TinyOS/Core/AlarmClock.h"
#include "TinyOS/Core/TinyOS.h"

namespace tinyos {

/**
 * @brief Beeps (an 880 Hz tone, 4 times per second) while an alarm or the
 * timer rings. The beep takes the audio output (MediaOutput: music that is
 * playing stops) and gives its format back afterwards.
 *
 * @code
 *   static tinyos::AlarmSound alarmSound;  // lives as long as the system
 *   alarmSound.install(os, audioOut);
 * @endcode
 */
class AlarmSound {
 public:
  AlarmSound() : sound_(wave_) {}
  AlarmSound(const AlarmSound&) = delete;
  AlarmSound& operator=(const AlarmSound&) = delete;

  /// Plays the beep on out (started) whenever the AlarmClock rings.
  void install(TinyOS& os, audio_tools::AudioStream& out) {
    out_ = &out;
    AlarmClock::instance().onRing = [this](bool on) { ring(on); };
    // the output blocks when its buffer is full: that paces the beep
    os.addService([this]() { update(); });
  }

  bool isBeeping() const { return beeping_; }

 private:
  audio_tools::SineWaveGenerator<int16_t> wave_{8000};
  audio_tools::GeneratedSoundStream<int16_t> sound_;
  audio_tools::AudioStream* out_ = nullptr;
  audio_tools::AudioInfo savedInfo_;
  bool beeping_ = false;
  int owner_ = 0;

  void ring(bool on) {
    if (on) {
      // takes the audio output (music stops), remembers its format
      owner_ = MediaOutput::claim([this]() { beeping_ = false; });
      savedInfo_ = out_->audioInfo();
      audio_tools::AudioInfo info(22050, 1, 16);
      out_->setAudioInfo(info);
      wave_.begin(info, 880);
      sound_.begin(info);
      beeping_ = true;
    } else {
      beeping_ = false;
      MediaOutput::release(owner_);
      if (savedInfo_.sample_rate > 0) out_->setAudioInfo(savedInfo_);
    }
  }

  void update() {
    if (!beeping_) return;
    uint8_t buffer[512];
    const bool toneOn = (millisNow() / 250) % 2 == 0;  // 4 beeps per second
    if (toneOn) {
      sound_.readBytes(buffer, sizeof(buffer));
    } else {
      memset(buffer, 0, sizeof(buffer));
    }
    out_->write(buffer, sizeof(buffer));
  }
};

}  // namespace tinyos
