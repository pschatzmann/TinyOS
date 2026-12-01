/**
 * @file mpeg1.cpp
 * @brief The MPEG-1 video decoder of the media player (TinyMPG), for .mpg
 * files.
 *
 * The global VideoDecoderRegistration registers the decoder with
 * VideoPlayback when the program starts (before setup()): no function needs
 * to be called. Without this file (or with TINYOS_WITH_MEDIA=0) the media
 * player has no MPEG-1 (and needs no TinyMPG).
 *
 * Why a file of its own (see also PdaApps.h): the decoder is large; in the
 * same translation unit as the media player (or the H.264 decoder) it is too
 * large for the ESP32 linker ("l32r: literal target out of range").
 */
#include "PdaApps.h"

#if TINYOS_WITH_MEDIA
#include "TinyOS/Apps/VideoPlayback.h"  // AudioTools.h first
#include "AudioTools/Video/CodecMPG.h"  // https://github.com/pschatzmann/TinyMPG

static tinyos::VideoDecoderRegistration<audio_tools::MPGDecoder> mpeg1;
#endif
