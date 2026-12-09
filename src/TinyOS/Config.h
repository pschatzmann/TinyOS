#pragma once
/**
 * @file Config.h
 * @brief Compile time settings of TinyOS. Every value can be overridden with a
 * -D compiler flag or a #define before the first #include <TinyOS.h>.
 */
#include <stdint.h>

#include "TinyMaterialDesign.h"

/// Height of the status bar (clock, title) at the top of the screen in pixels.
#ifndef TINYOS_STATUS_BAR_HEIGHT
#define TINYOS_STATUS_BAR_HEIGHT 24
#endif

/// A moving touch (a swipe or drag) counts as released after this many polls
/// without a touch in a row: touch controllers sometimes miss a reading in the
/// middle of a swipe. A touch that did not move (a tap) is released at once,
/// so a tap is not made longer.
#ifndef TINYOS_TOUCH_RELEASE_POLLS
#define TINYOS_TOUCH_RELEASE_POLLS 2
#endif
/// Pixels a touch must have moved to count as moving (see above).
#ifndef TINYOS_TOUCH_MOVE_PX
#define TINYOS_TOUCH_MOVE_PX 10
#endif

/// Height of the navigation bar (back, home, recents) at the bottom in pixels.
#ifndef TINYOS_NAV_BAR_HEIGHT
#define TINYOS_NAV_BAR_HEIGHT 36
#endif

/// Full screen apps: width of the zone at the left and bottom edge where the
/// system gestures (swipe right = back, swipe up = home) start.
#ifndef TINYOS_EDGE_ZONE
#define TINYOS_EDGE_ZONE 8
#endif

/// Minimum length of an edge swipe in pixels.
#ifndef TINYOS_EDGE_SWIPE_DISTANCE
#define TINYOS_EDGE_SWIPE_DISTANCE 40
#endif

/// Number of entries in the list of recent apps.
#ifndef TINYOS_MAX_RECENTS
#define TINYOS_MAX_RECENTS 8
#endif

/// Number of apps that can be stacked by launch() (back navigation).
#ifndef TINYOS_MAX_BACK_STACK
#define TINYOS_MAX_BACK_STACK 16
#endif

/// Largest file the text editor loads. Larger files are opened read only.
#ifndef TINYOS_EDITOR_MAX_BYTES
#define TINYOS_EDITOR_MAX_BYTES 32768
#endif

/// Largest image file the image viewer loads.
#ifndef TINYOS_IMAGE_MAX_BYTES
#define TINYOS_IMAGE_MAX_BYTES (1024 * 1024)
#endif

// ---- the optional apps of the PDA example (each needs its libraries, see TinyOS.h) ----

/// Calculator (TinyCalculator).
#ifndef TINYOS_WITH_CALCULATOR
#define TINYOS_WITH_CALCULATOR 1
#endif
/// E-book reader (TinyMobi, TinyJPEG).
#ifndef TINYOS_WITH_EBOOK
#define TINYOS_WITH_EBOOK 1
#endif
/// E-mail (TinyEMail, TinyFATFS, TinyJPEG).
#ifndef TINYOS_WITH_EMAIL
#define TINYOS_WITH_EMAIL 1
#endif
/// Time services with NTP (Arduino-TimeServices, TinyNTP).
#ifndef TINYOS_WITH_TIME
#define TINYOS_WITH_TIME 1
#endif
/// Image viewer (TinyJPEG).
#ifndef TINYOS_WITH_IMAGES
#define TINYOS_WITH_IMAGES 1
#endif
/// Media player (arduino-audio-tools, codec-helix, TinyJPEG, TinyMPG, TinyH264).
#ifndef TINYOS_WITH_MEDIA
#define TINYOS_WITH_MEDIA 1
#endif
/// Telephone: calls and text messages over SIP (TinySIP, TinyMDNS,
/// arduino-audio-tools, codec-g7xx; needs an audio output with a microphone).
#ifndef TINYOS_WITH_PHONE
#define TINYOS_WITH_PHONE 1
#endif
/// Mouse and keyboard (TinyHID; examples/pda: a USB mouse or keyboard on an
/// ESP32-S2/S3/P4 with "USB Mode: USB-OTG (TinyUSB)"). Default: on the ESP32
/// (on the desktop the mouse of the window is the finger).
#ifndef TINYOS_WITH_HID
#if defined(ESP32)
#define TINYOS_WITH_HID 1
#else
#define TINYOS_WITH_HID 0
#endif
#endif

/// The mail account of the e-mail app (Gmail: an App Password). Do not commit
/// real credentials: define them with -D flags instead.
#ifndef TINYOS_MAIL_ADDRESS
#define TINYOS_MAIL_ADDRESS "me@gmail.com"
#endif
#ifndef TINYOS_MAIL_PASSWORD
#define TINYOS_MAIL_PASSWORD "app-password"
#endif
/// Chip select of the SD card of the e-mail app (ESP32).
#ifndef TINYOS_MAIL_SD_CS
#define TINYOS_MAIL_SD_CS 10
#endif

/// Port of the NTP server of the time services (ports below 1024 need
/// privileges on the desktop).
#ifndef TINYOS_NTP_PORT
#define TINYOS_NTP_PORT 123
#endif

/// Size of the display of the desktop examples (an SDL window).
#ifndef TINYOS_WIDTH
#define TINYOS_WIDTH 320
#endif
#ifndef TINYOS_HEIGHT
#define TINYOS_HEIGHT 480
#endif

// ---- the boards (TinyOS/Device.h) -------------------------------------------------
// The board identifiers (TINYGPU_BOARD_...) are defined by TinyGPU in
// TinyGPU/Boards/BoardIds.h. Select one with #define TINYOS_BOARD TINYGPU_BOARD_...
// before the includes.

/// The board of TinyOS/Device.h (default: the Hosyond board on the ESP32, the
/// desktop otherwise).
#ifndef TINYOS_BOARD
#if defined(ESP32)
#define TINYOS_BOARD TINYGPU_BOARD_HOSYOND_ESP32S3_28
#elif defined(ARDUINO_ARCH_STM32)
// no default: TinyOS/Device.h asks for the board
#else
#define TINYOS_BOARD TINYGPU_BOARD_DESKTOP
#endif
#endif

/// Version of the library.
#define TINYOS_VERSION "0.1.0"

namespace tinyos {

/// Color type of TinyOS: LCDBoard displays are RGB565.
using RGB = tinygpu::RGB565;
/// The Material theme used by the system and by the built-in apps.
using Theme = tinymd::MaterialTheme<RGB>;
/// Icon painter: draws a glyph into a box (same signature as tinymd icons).
using IconPainter = tinymd::IconPainter<RGB>;

/// Milliseconds since start (Arduino millis() or the TinyGPU clock).
inline uint32_t millisNow() { return tinymd::App<RGB>::nowMillis(); }

/// RGB565 color from 0xRRGGBB.
inline RGB rgb(uint32_t hex) { return tinymd::colorFromHex<RGB>(hex); }

}  // namespace tinyos
