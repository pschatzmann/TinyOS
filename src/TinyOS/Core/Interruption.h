#pragma once
/**
 * @file Interruption.h
 * @brief A phone call (or anything else that needs the sound and the screen
 * for a while) interrupts the alarms and the media.
 */

namespace tinyos {

/**
 * @brief While an interruption is active (e.g. a phone call) the alarms and
 * the music wait: the music and the videos pause, a ringing alarm is silent
 * and its ringing screen is not shown. When it ends, they go on: the music
 * continues, an alarm that still rings beeps again and shows its screen.
 *
 * Nested interruptions are counted: the last end() ends it. Use
 * MediaOutput::beginInterruption() (TinyOS/Apps/MediaSupport.h), which also
 * keeps the format of the audio output.
 */
class Interruption {
 public:
  static bool active() { return count() > 0; }
  static void begin() { ++count(); }
  static void end() {
    if (count() > 0) --count();
  }

 private:
  static int& count() {
    static int n = 0;
    return n;
  }
};

}  // namespace tinyos
