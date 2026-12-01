/**
 * @file media.cpp
 * @brief PdaApps::installMedia(): the media player (music and videos) and the
 * sound of the alarms (arduino-audio-tools, codec-helix, TinyJPEG).
 *
 * The AlarmSound is a global object: its beep is played by a TinyOS service
 * for as long as the program runs.
 *
 * Why a file of its own (see also PdaApps.h): the audio and video pipeline
 * of arduino-audio-tools (decoders, demuxers, Motion-JPEG) is large; with the
 * other apps the translation unit would be too large for the ESP32 linker
 * ("l32r: literal target out of range"). Without TINYOS_WITH_MEDIA the file
 * is empty.
 */
#include "PdaApps.h"

#if TINYOS_WITH_MEDIA
#include "TinyOS/Apps/AlarmSound.h"
#include "TinyOS/Apps/MediaPlayerApp.h"

static tinyos::AlarmSound alarmSound;

void PdaApps::installMedia(tinyos::TinyOS& os, audio_tools::AudioStream* out) {
  tinyos::MediaPlayerApp::install(os, out);  // without an output: videos without sound
  if (out != nullptr) alarmSound.install(os, *out);
}
#endif
