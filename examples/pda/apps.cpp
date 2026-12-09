/**
 * @file apps.cpp
 * @brief PdaApps::install() and PdaApps::wakeUp(): the WiFi (a global
 * DefaultWifi) and the apps that need no service of their own (Calculator,
 * E-Book, Editor, E-Mail, Files, Images, To-do, Calendar, Clock, Settings).
 *
 * Why a file of its own (see also PdaApps.h):
 * - The e-mail app needs TinyFATFS, which defines a global `SD` object. The
 *   SD library of the Arduino core (on the desktop the Arduino-Emulator's,
 *   included with SD_MMC.h by TinyOS/Device.h in pda.ino) defines `SD` as
 *   well: both cannot be in the same translation unit.
 * - On the ESP32 one translation unit with all apps is too large for the
 *   linker ("l32r: literal target out of range").
 * - The global objects (here the WiFi) live as long as the program: defined
 *   here, the other files do not need their headers.
 */
#include "PdaApps.h"
#include "TinyOS/Core/DefaultWifi.h"
#if TINYOS_WITH_CALCULATOR
#include "TinyOS/Apps/CalculatorApp.h"
#endif
#if TINYOS_WITH_EBOOK
#include "TinyOS/Apps/EBookApp.h"
#endif
#if TINYOS_WITH_EMAIL
#include "TinyOS/Apps/EMailApp.h"
#endif
#if TINYOS_WITH_IMAGES
#include "TinyOS/Apps/ImageViewerApp.h"
#endif

// Settings > WiFi, the status bar and the time services
static tinyos::DefaultWifi wifi;

void PdaApps::install(tinyos::TinyOS& os, audio_tools::AudioStream* audioOut, bool smallScreen, bool microphone) {
  using namespace tinyos;
  (void)audioOut;
  (void)smallScreen;
  (void)microphone;
  wifi.begin();
  os.setWifi(wifi.control());
#if TINYOS_WITH_HID
  installHID(os);
#endif
#if TINYOS_WITH_CALCULATOR
  CalculatorApp::install(os);
#endif
#if TINYOS_WITH_EBOOK
  EBookApp::install(os);
#endif
  EditorApp::install(os);
#if TINYOS_WITH_EMAIL
  EMailApp::install(os, TinyEMailGUI::Config{TINYOS_MAIL_ADDRESS, TINYOS_MAIL_PASSWORD, TINYOS_MAIL_SD_CS, "mails.img"})
      .setFullScreen(smallScreen);
#endif
  FileBrowserApp::install(os);
#if TINYOS_WITH_TIME
  installTime(os);
#endif
#if TINYOS_WITH_IMAGES
  ImageViewerApp::install(os);
#endif
#if TINYOS_WITH_MEDIA
  installMedia(os, audioOut);
#endif
#if TINYOS_WITH_PHONE
  if (audioOut != nullptr && microphone) installPhone(os, *audioOut);
#endif
  TodoApp::install(os);
  CalendarApp::install(os);
  ClockApp::install(os);
  SettingsApp::install(os);
}

void PdaApps::wakeUp() {
  wifi.reconnect();
#if TINYOS_WITH_TIME
  checkTime();
#endif
}
