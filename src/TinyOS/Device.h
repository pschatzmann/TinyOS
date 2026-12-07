#pragma once
/**
 * @file Device.h
 * @brief The hardware of a board in one object: the display with touch
 * (TinyGPU LCDBoard), the storage, the audio output and the power saving.
 * The board is selected with one define before the include:
 *
 * @code
 *   #define TINYOS_BOARD TINYGPU_BOARD_HOSYOND_ESP32S3_28
 *   #include "TinyOS/Device.h"
 *
 *   tinyos::Device device;
 *   tinyos::TinyOS os(device.board());
 *
 *   void setup() {
 *     device.begin();                                     // storage, audio output
 *     if (device.storage()) os.setFileSystem(*device.storage());
 *     device.enablePowerSaving(os);                       // backlight off and sleep when idle
 *     os.begin();
 *   }
 * @endcode
 *
 * The boards are those of TinyGPU (the TINYGPU_BOARD_... values in
 * TinyGPU/Boards/BoardIds.h; TINYGPU_BOARD_... are aliases in TinyOS/Config.h).
 * The default (Config.h): the Hosyond board on the ESP32,
 * the desktop (Arduino-Emulator / SDL) otherwise.
 *
 * Switches: TINYOS_WITH_AUDIO (default: TINYOS_WITH_MEDIA; needs
 * arduino-audio-tools, for the boards with a codec also arduino-audio-driver)
 * and TINYOS_WITH_SLEEP (default 1 on the boards that can sleep; needs
 * arduino-lowpower).
 *
 * A new board: a further section below that defines its LCD board class (and
 * constructor arguments), its storage, its audio output and whether it can
 * sleep.
 */

// The boards (TINYGPU_BOARD_...) are defined in TinyGPU/Boards/BoardIds.h, the
// default board (TINYOS_BOARD) in TinyOS/Config.h.

// the storage of a board
#define TINYOS_STORAGE_NONE 0
#define TINYOS_STORAGE_SD_MMC 1
#define TINYOS_STORAGE_LITTLEFS 2

#include <functional>

#include "TinyOS.h"

#ifndef TINYOS_BOARD
#error "TinyOS: select the board with #define TINYOS_BOARD TINYGPU_BOARD_... (see TinyOS/Config.h)"
#endif

#if TINYOS_BOARD == TINYGPU_BOARD_DESKTOP
#define TINYOS_LCD_BOARD tinygpu::LCDBoardDesktopSDL
#define TINYOS_LCD_BOARD_ARGS TINYOS_WIDTH, TINYOS_HEIGHT
#define TINYOS_STORAGE TINYOS_STORAGE_SD_MMC
#define TINYOS_CAN_SLEEP 1  // arduino-lowpower: a dummy (a sleep waits)

#elif TINYOS_BOARD == TINYGPU_BOARD_HOSYOND_ESP32S3_28
#define TINYOS_LCD_BOARD tinygpu::LCDBoardESP32S3_2_8Display
#define TINYOS_LCD_BOARD_ARGS
#define TINYOS_STORAGE TINYOS_STORAGE_SD_MMC
#define TINYOS_SD_MMC_PINS 38, 40, 39, 41, 48, 47  // CLK, CMD, D0..D3
#define TINYOS_CAN_SLEEP 1

#elif TINYOS_BOARD == TINYGPU_BOARD_GUITION_ESP32S3_43
#define TINYOS_LCD_BOARD tinygpu::LCDBoardGuitionESP32S3_4_3Display
#define TINYOS_LCD_BOARD_ARGS
#define TINYOS_STORAGE TINYOS_STORAGE_LITTLEFS
#define TINYOS_CAN_SLEEP 1

#elif TINYOS_BOARD == TINYGPU_BOARD_ESP32_CYD_24
#define TINYOS_LCD_BOARD tinygpu::LCDBoardGuitionESP32_LVGL_2_4Display
#define TINYOS_LCD_BOARD_ARGS
#define TINYOS_STORAGE TINYOS_STORAGE_LITTLEFS
#define TINYOS_CAN_SLEEP 1

#elif TINYOS_BOARD == TINYGPU_BOARD_GUITION_ESP32P4_43
// the class name says H4: the chip is an ESP32-P4 (see TinyGPU); begin() sets the SD_MMC pins
#define TINYOS_LCD_BOARD tinygpu::LCDBoardGuitionESP32H4_4_3Display
#define TINYOS_LCD_BOARD_ARGS
#define TINYOS_STORAGE TINYOS_STORAGE_SD_MMC
#define TINYOS_CAN_SLEEP 1

#elif TINYOS_BOARD == TINYGPU_BOARD_WEACT_STM32H750
#define TINYOS_LCD_BOARD tinygpu::LCDBoardWeActMiniSTM32H750
#define TINYOS_LCD_BOARD_ARGS
#define TINYOS_STORAGE TINYOS_STORAGE_NONE
#define TINYOS_CAN_SLEEP 0  // arduino-lowpower has no STM32

#elif TINYOS_BOARD == TINYGPU_BOARD_STM32F723_DISCOVERY
#include "TinyGPU/Boards/LCDBoardsSTM32F723Discovery.h"  // needs the stm32f723-disco library
#define TINYOS_LCD_BOARD tinygpu::LCDBoardSTM32F723Discovery
#define TINYOS_LCD_BOARD_ARGS
#define TINYOS_STORAGE TINYOS_STORAGE_NONE
#define TINYOS_CAN_SLEEP 0

#elif TINYOS_BOARD == TINYGPU_BOARD_TFT_ESPI
#include "TinyGPU/Boards/LCDBoardsTFTeSPI.h"  // needs TFT_eSPI (configured in its User_Setup.h)
#define TINYOS_LCD_BOARD tinygpu::LCDBoardTFTeSPI
#define TINYOS_LCD_BOARD_ARGS TINYOS_WIDTH, TINYOS_HEIGHT, true
#define TINYOS_STORAGE TINYOS_STORAGE_NONE
#define TINYOS_CAN_SLEEP 0

#else
#error "TinyOS: unknown TINYOS_BOARD (see TinyOS/Device.h)"
#endif

// ---- switches and libraries --------------------------------------------------------

#ifndef TINYOS_WITH_AUDIO
#define TINYOS_WITH_AUDIO (TINYOS_WITH_MEDIA || TINYOS_WITH_PHONE)
#endif
#ifndef TINYOS_WITH_SLEEP
#define TINYOS_WITH_SLEEP TINYOS_CAN_SLEEP
#endif

#if TINYOS_STORAGE == TINYOS_STORAGE_SD_MMC
#include <SD_MMC.h>
#elif TINYOS_STORAGE == TINYOS_STORAGE_LITTLEFS
#include <LittleFS.h>
#endif
#if TINYOS_STORAGE != TINYOS_STORAGE_NONE
#include "TinyOS/FS/ArduinoFileSystem.h"
#endif
#if TINYOS_WITH_SLEEP
#include "LowPower.h"  // https://github.com/pschatzmann/arduino-lowpower (desktop: a dummy)
#endif

// the audio output of the board
#if TINYOS_WITH_AUDIO
#include "AudioTools.h"  // first: the Arduino library discovery finds a library by its top level header
#if TINYOS_BOARD == TINYGPU_BOARD_DESKTOP
#include "AudioTools/AudioLibs/MiniAudioStream.h"
#define TINYOS_AUDIO_OUTPUT audio_tools::MiniAudioStream
#define TINYOS_AUDIO_OUTPUT_ARGS
#define TINYOS_AUDIO_DUPLEX 1  // the microphone of the computer too (the phone)
#elif TINYOS_BOARD == TINYGPU_BOARD_HOSYOND_ESP32S3_28
#include "AudioTools/AudioLibs/AudioBoardStream.h"  // https://github.com/pschatzmann/arduino-audio-driver
#define TINYOS_AUDIO_OUTPUT audio_tools::AudioBoardStream
#define TINYOS_AUDIO_OUTPUT_ARGS audio_driver::ESP32S3HosyondDisplay
#define TINYOS_AUDIO_DUPLEX 1  // the ES8311 has a microphone (the phone)
#elif TINYOS_BOARD == TINYGPU_BOARD_GUITION_ESP32S3_43
#define TINYOS_AUDIO_OUTPUT audio_tools::I2SStream
#define TINYOS_AUDIO_OUTPUT_ARGS
#define TINYOS_AUDIO_I2S_PINS 1  // the pins of the board
#elif TINYOS_BOARD == TINYGPU_BOARD_ESP32_CYD_24
#define TINYOS_AUDIO_OUTPUT audio_tools::AnalogAudioStream
#define TINYOS_AUDIO_OUTPUT_ARGS
#elif TINYOS_BOARD == TINYGPU_BOARD_GUITION_ESP32P4_43
#include "AudioTools/AudioLibs/AudioBoardStream.h"  // https://github.com/pschatzmann/arduino-audio-driver
#define TINYOS_AUDIO_OUTPUT audio_tools::AudioBoardStream
#define TINYOS_AUDIO_OUTPUT_ARGS audio_driver::GenericES8311
#define TINYOS_AUDIO_DUPLEX 1  // the ES8311 has a microphone (the phone)
#define TINYOS_AUDIO_I2S_PINS 1
#define TINYOS_AUDIO_AMPLIFIER 1  // switched on by setAmplifierActive()
#endif
#endif

/// Longest sleep: without a touch interrupt the touch is checked between the sleeps.
#ifndef TINYOS_MAX_SLEEP_MS
#define TINYOS_MAX_SLEEP_MS 250
#endif

namespace audio_tools {
class AudioStream;
}

namespace tinyos {

/**
 * @brief The display, the storage, the audio output and the power saving of
 * the board selected with TINYOS_BOARD (see the file comment).
 */
class Device {
 public:
  /// The display with touch, for TinyOS.
  tinygpu::LCDBoard& board() { return lcd_; }

  /// Starts the storage and the audio output; reports them on Serial.
  /// False if there is no storage (the files cannot be stored).
  bool begin() {
    const bool ok = beginStorage();
#if defined(TINYOS_AUDIO_OUTPUT)
#if defined(TINYOS_AUDIO_DUPLEX)
    // the microphone too (the phone); without one the output alone
    auto duplex = audio_.defaultConfig(audio_tools::RXTX_MODE);
#if defined(TINYOS_AUDIO_I2S_PINS)
    lcd_.setI2SPins(duplex);
#endif
    audioStarted_ = microphone_ = audio_.begin(duplex);
#endif
    auto cfg = audio_.defaultConfig(audio_tools::TX_MODE);
#if defined(TINYOS_AUDIO_I2S_PINS)
    lcd_.setI2SPins(cfg);
#endif
    if (!audioStarted_) audioStarted_ = audio_.begin(cfg);
#if defined(TINYOS_AUDIO_AMPLIFIER)
    lcd_.setAmplifierActive(audioStarted_);
#endif
    if (!audioStarted_) Serial.println("No audio output");
#endif
    return ok;
  }

  /// The files (nullptr: the board has no storage).
  FileSystem* storage() {
#if TINYOS_STORAGE != TINYOS_STORAGE_NONE
    return &storage_;
#else
    return nullptr;
#endif
  }

  /// The started audio output (nullptr if there is none).
  audio_tools::AudioStream* audioOutput() {
#if defined(TINYOS_AUDIO_OUTPUT)
    if (audioStarted_) return &audio_;
#endif
    return nullptr;
  }

  /// True if the audio output has a microphone as well (the phone).
  bool hasMicrophone() const { return microphone_; }

  /// A short display (less than 400 pixels high).
  bool isSmallScreen() { return lcd_.height() < 400; }

  /// Switches the backlight on / off (if the board has a backlight pin).
  void setBacklight(bool on) {
    if (lcd_.backlightPin() >= 0) digitalWrite(lcd_.backlightPin(), on ? HIGH : LOW);
  }

  /**
   * @brief Power saving: after idleMs without a touch (the default: Settings
   * > Sleep selects another time) the backlight goes off and the device
   * sleeps (light sleep keeps the apps, the timer and the stopwatch; the
   * alarms and the timer wake it in time). onScreen is called with the new
   * state of the screen (e.g. on: connect the WiFi again). Without sleep
   * (TINYOS_WITH_SLEEP=0) only the callback is set.
   */
  void enablePowerSaving(TinyOS& os, std::function<void(bool on)> onScreen = nullptr, uint32_t idleMs = 60000) {
    onScreen_ = std::move(onScreen);
    os.onScreen = [this](bool on) {
      setBacklight(on);
      if (onScreen_) onScreen_(on);
    };
#if TINYOS_WITH_SLEEP
    low_power::LowPower.setSleepMode(low_power::sleep_mode_enum_t::lightSleep);
    os.setSleep([](uint32_t ms) { low_power::LowPower.sleepFor(ms, low_power::time_unit_t::ms); }, idleMs,
                TINYOS_MAX_SLEEP_MS);
#else
    (void)idleMs;
#endif
  }

 private:
  TINYOS_LCD_BOARD lcd_{TINYOS_LCD_BOARD_ARGS};
#if TINYOS_STORAGE == TINYOS_STORAGE_SD_MMC
  ArduinoFileSystem<decltype(SD_MMC)> storage_{SD_MMC};
#elif TINYOS_STORAGE == TINYOS_STORAGE_LITTLEFS
  ArduinoFileSystem<decltype(LittleFS)> storage_{LittleFS};
#endif
#if defined(TINYOS_AUDIO_OUTPUT)
  TINYOS_AUDIO_OUTPUT audio_{TINYOS_AUDIO_OUTPUT_ARGS};
  bool audioStarted_ = false;
#endif
  bool microphone_ = false;  // the audio was started with the microphone (TINYOS_AUDIO_DUPLEX)
  std::function<void(bool on)> onScreen_;

  bool beginStorage() {
#if TINYOS_STORAGE == TINYOS_STORAGE_SD_MMC
#if defined(TINYOS_SD_MMC_PINS)
    SD_MMC.setPins(TINYOS_SD_MMC_PINS);
#endif
    if (!SD_MMC.begin()) {
      Serial.println("SD_MMC: no SD card (the files cannot be stored)");
      return false;
    }
    char info[64];
    snprintf(info, sizeof(info), "SD_MMC: %lu MB, %lu MB used", static_cast<unsigned long>(SD_MMC.cardSize() >> 20),
             static_cast<unsigned long>(SD_MMC.usedBytes() >> 20));
    Serial.println(info);
    return true;
#elif TINYOS_STORAGE == TINYOS_STORAGE_LITTLEFS
    if (!LittleFS.begin(true)) {  // formatted if needed
      Serial.println("LittleFS: no file system (the files cannot be stored)");
      return false;
    }
    return true;
#else
    Serial.println("No storage on this board (the files cannot be stored)");
    return false;
#endif
  }
};

}  // namespace tinyos
