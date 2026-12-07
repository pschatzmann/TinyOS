#pragma once
/**
 * @file TinyOS.h
 * @brief TinyOS: a small Android like app system for TinyGPU / TinyMaterialDesign
 * displays, header only, for Arduino and the desktop.
 *
 * This header contains the system (TinyOS), the app API (Application,
 * ScreenApplication, AppInfo, Intent), the storage (FileSystem) and the
 * built-in apps that only need TinyMaterialDesign: the launcher, the recent
 * apps, the text editor, the file browser and the settings.
 *
 * The apps that need further libraries have their own headers:
 *   #include <TinyOS/Apps/CalculatorApp.h>   // TinyCalculator
 *   #include <TinyOS/Apps/EBookApp.h>        // TinyMobi, TinyJPEG
 *   #include <TinyOS/Apps/EMailApp.h>        // TinyEMail, TinyFATFS, TinyJPEG
 *   #include <TinyOS/Apps/TimeApp.h>         // Arduino-TimeServices, TinyNTP
 *   #include <TinyOS/Apps/ImageViewerApp.h>  // TinyJPEG
 *   #include <TinyOS/Apps/MediaPlayerApp.h>  // arduino-audio-tools, codec-helix, TinyJPEG
 *
 * Storage on an Arduino file system (SD, LittleFS, ...): include the file
 * system library first, then
 *   #include <TinyOS/FS/ArduinoFileSystem.h>
 */
#include "TinyMaterialDesign.h"
#include "TinyOS/Config.h"
#include "TinyOS/Intent.h"
#include "TinyOS/FS/FileSystem.h"
#if __has_include(<dirent.h>)
#include "TinyOS/FS/PosixFileSystem.h"
#endif
#include "TinyOS/Core/Clock.h"
#include "TinyOS/Core/Interruption.h"
#include "TinyOS/Core/Settings.h"
#include "TinyOS/Core/AppRegistry.h"
#include "TinyOS/Core/Application.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/ViewportBoard.h"
#include "TinyOS/UI/Icons.h"
#include "TinyOS/UI/SystemTheme.h"
#include "TinyOS/UI/SystemBars.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/Apps/LauncherApp.h"
#include "TinyOS/Apps/RecentsApp.h"
#include "TinyOS/Apps/EditorApp.h"
#include "TinyOS/Apps/FileBrowserApp.h"
#include "TinyOS/Apps/SettingsApp.h"
#include "TinyOS/Apps/TodoApp.h"
#include "TinyOS/Apps/CalendarApp.h"
#include "TinyOS/Apps/ClockApp.h"
