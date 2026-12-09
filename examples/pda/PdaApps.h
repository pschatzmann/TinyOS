#pragma once
/**
 * @file PdaApps.h
 * @brief All apps of the PDA with the services they need (WiFi, the time
 * from NTP, the sound of the alarms). Shared by pda.ino and the screenshot
 * tool.
 *
 * Why the .cpp files: the member functions and the services (global
 * objects, which live as long as the program) are in several translation
 * units, as
 * - on the ESP32 one translation unit with every app (or every video
 *   decoder) is too large for the linker ("l32r: literal target out of
 *   range": the Xtensa instructions reach their constants only within a
 *   limited distance), and
 * - some libraries cannot be in the same translation unit: TinyFATFS (e-mail)
 *   and the SD library of the Arduino core (SD_MMC.h, included by
 *   TinyOS/Device.h in pda.ino) both define
 *   a global `SD`.
 *
 * - apps.cpp: the WiFi and the apps without further services
 * - time.cpp: the time from NTP and the Time app
 * - media.cpp: the media player and the sound of the alarms
 * - phone.cpp: the telephone (TinySIP), which answers calls in the
 *   background
 * - hid.cpp: a USB mouse and keyboard (TinyHID)
 * - h264.cpp, mpeg1.cpp: the H.264 and MPEG-1 video decoders (registered by
 *   a global object: leave a file out to drop the decoder and its library)
 *
 * The optional apps are switched with TINYOS_WITH_... (TinyOS/Config.h, e.g.
 * -DTINYOS_WITH_EMAIL=0).
 */
#include "TinyOS.h"

namespace audio_tools {
class AudioStream;
}

class PdaApps {
 public:
  /// Registers the apps of the home screen (Calculator, E-Book, Editor,
  /// E-Mail, Files, Time, Images, Media, Phone, To-do, Calendar, Clock,
  /// Settings) and starts their services. audioOut: the started audio output
  /// of the media player and the alarms (nullptr: none). smallScreen: the
  /// apps that need room (e-mail) run full screen. microphone: audioOut has a
  /// microphone as well (Device::hasMicrophone()): the Phone app.
  void install(tinyos::TinyOS& os, audio_tools::AudioStream* audioOut = nullptr, bool smallScreen = false,
               bool microphone = false);

  /// Call when the screen is switched on after a sleep: connects the WiFi
  /// again if it was lost and has NTP set the time again if it is invalid.
  void wakeUp();

 private:
  void installTime(tinyos::TinyOS& os);                                 // time.cpp
  void checkTime();                                                     // time.cpp
  void installMedia(tinyos::TinyOS& os, audio_tools::AudioStream* out);  // media.cpp
  void installPhone(tinyos::TinyOS& os, audio_tools::AudioStream& audio);  // phone.cpp
  void installHID(tinyos::TinyOS& os);                                     // hid.cpp
};
