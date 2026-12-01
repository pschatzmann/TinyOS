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
// Select one with #define TINYOS_BOARD TINYOS_BOARD_... before the includes.

/// The desktop: an SDL window (TINYOS_WIDTH x TINYOS_HEIGHT, the mouse is the
/// finger); storage: SD_MMC, the folder SD_MMC_ROOT of the Arduino-Emulator;
/// audio: the sound card (MiniAudio).
#define TINYOS_BOARD_DESKTOP 1
/// Hosyond "2.8" ESP32-S3 Display" (ILI9341 240 x 320, FT6336G touch);
/// storage: SD card (SD_MMC, 4 bit); audio: ES8311 codec (arduino-audio-driver).
#define TINYOS_BOARD_HOSYOND_ESP32S3_28 2
/// Guition "ESP32-S3 4.3" 480x272" JC4827W543 (NV3041A, GT911 touch);
/// storage: LittleFS (flash); audio: NS4168 I2S amplifier.
#define TINYOS_BOARD_GUITION_ESP32S3_43 3
/// "ESP32 Cheap Yellow Display" ESP32-2432S028R (ILI9341 240 x 320, CST816S
/// touch, no PSRAM); storage: LittleFS (flash); audio: the internal DAC.
#define TINYOS_BOARD_ESP32_CYD_24 4
/// Guition "ESP32-P4 4.3" 480x800" JC4880P443 (ST7701 MIPI-DSI, GT911
/// touch); storage: SD card (SD_MMC, the pins are set by the board); audio:
/// ES8311 codec (arduino-audio-driver).
#define TINYOS_BOARD_GUITION_ESP32P4_43 5
/// WeAct MiniSTM32H750 (ST7735 160 x 80, no touch); no storage, no audio,
/// no sleep.
#define TINYOS_BOARD_WEACT_STM32H750 6
/// STM32F723E-Discovery (ST7789H2 240 x 240, touch; needs the stm32f723-disco
/// library); no storage, no audio (SAI), no sleep.
#define TINYOS_BOARD_STM32F723_DISCOVERY 7
/// Any display of TFT_eSPI (its User_Setup.h), TINYOS_WIDTH x TINYOS_HEIGHT,
/// with touch; no storage, no audio, no sleep.
#define TINYOS_BOARD_TFT_ESPI 8

/// The board of TinyOS/Device.h (default: the Hosyond board on the ESP32, the
/// desktop otherwise).
#ifndef TINYOS_BOARD
#if defined(ESP32)
#define TINYOS_BOARD TINYOS_BOARD_HOSYOND_ESP32S3_28
#elif defined(ARDUINO_ARCH_STM32)
// no default: TinyOS/Device.h asks for the board
#else
#define TINYOS_BOARD TINYOS_BOARD_DESKTOP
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
