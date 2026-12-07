/**
 * @file pda.ino
 * @brief TinyOS demo: an Android like PDA with a home screen and all apps
 * (PdaApps): Calculator, E-Book, Editor, E-Mail, Files, Time, Images, Media,
 * Phone, To-do, Calendar, Clock and Settings.
 *
 * The board (display, storage, audio output, power saving) is selected with
 * TINYOS_BOARD (TinyOS/Device.h): e.g. the Hosyond ESP32-S3 2.8" display
 * (240 x 320) or the desktop (Arduino-Emulator: an SDL2 window, the mouse is
 * the finger; SD_MMC is the folder SD_MMC_ROOT, set by CMake).
 *
 * Needs TinyGPU, TinyMaterialDesign, TinyFonts, TinyJSON, arduino-lowpower
 * and, for the optional apps, TinyCalculator, TinyMobi, TinyJPEG, TinyEMail,
 * TinyFATFS, Arduino-TimeServices, TinyNTP, arduino-audio-tools, codec-helix,
 * TinyMPG, TinyH264, TinySIP, TinyMDNS, codec-g7xx and (ESP32) arduino-audio-driver. Switch apps off with
 * e.g. -DTINYOS_WITH_EMAIL=0 (see TinyOS/Config.h).
 */
// the board, e.g. TINYGPU_BOARD_HOSYOND_ESP32S3_28 or TINYGPU_BOARD_DESKTOP (all boards of
// TinyGPU and the default: see TinyOS/Config.h)
// #define TINYOS_BOARD TINYGPU_BOARD_HOSYOND_ESP32S3_28
#include <Arduino.h>
#include <SPI.h>   // display (TinyGPU)
#include <Wire.h>  // touch (TinyGPU)
#include "TinyOS.h"  // first: the Arduino library discovery finds TinyOS by its top level header
#include "TinyOS/Device.h"
#include "PdaApps.h"
#include "TinyOS/Core/SampleFiles.h"

tinyos::Device device;  // display, SD card, audio output and power saving of the board
tinyos::TinyOS os(device.board());
PdaApps apps;

void setup() {
  Serial.begin(115200);
  // the USB serial port needs a moment after a reset (for the messages below)
  while (!Serial && millis() < 2000) delay(10);
  device.begin();
  if (tinyos::FileSystem* storage = device.storage()) {
    tinyos::SampleFiles::create(*storage);  // folders and sample documents on an empty storage
    os.setFileSystem(*storage);             // also the place of the settings
  }
  apps.install(os, device.audioOutput(), device.isSmallScreen(), device.hasMicrophone());
  // after 60 s without a touch (Settings > Sleep selects another time) the
  // backlight goes off and the device sleeps; when the screen is on again the
  // WiFi and the time are checked
  device.enablePowerSaving(os, [](bool on) {
    if (on) apps.wakeUp();
  });
  os.begin();
}

void loop() {
  os.update();
  delay(1);  // lets the other tasks run (and the desktop not use 100% CPU)
}
