/**
 * @file h264.cpp
 * @brief The H.264 video decoder of the media player (TinyH264), e.g. for
 * MP4 and MPEG-TS files.
 *
 * The global VideoDecoderRegistration registers the decoder with
 * VideoPlayback when the program starts (before setup()): no function needs
 * to be called. Without this file (or with TINYOS_WITH_MEDIA=0) the media
 * player has no H.264 (and needs no TinyH264).
 *
 * Why a file of its own (see also PdaApps.h): the decoder is large; in the
 * same translation unit as the media player (or the MPEG-1 decoder) it is
 * too large for the ESP32 linker ("l32r: literal target out of range").
 */
#include "PdaApps.h"

#if TINYOS_WITH_MEDIA
#include "TinyOS/Apps/VideoPlayback.h"  // AudioTools.h first
#include "AudioTools/Video/CodecH264.h"  // https://github.com/pschatzmann/TinyH264

static tinyos::VideoDecoderRegistration<audio_tools::H264Decoder> h264;
#endif
