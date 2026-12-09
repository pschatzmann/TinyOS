# TinyOS

[![Arduino Library](https://img.shields.io/badge/Arduino-Library-blue.svg)](https://www.arduino.cc/reference/en/libraries/)
[![CMake](https://img.shields.io/badge/CMake-Supported-blue.svg)](CMakeLists.txt)
[![License: Apache](https://img.shields.io/badge/License-Apache-yellow.svg)](https://opensource.org/licenses/Apache-2.0)

A small Android like app system for touch displays, as a header only C++
library for Arduino and the desktop. It is built on
[TinyGPU](https://github.com/pschatzmann/TinyGPU),
[TinyMaterialDesign](https://github.com/pschatzmann/TinyMaterialDesign) and
[TinyFonts](https://github.com/pschatzmann/TinyFonts).

![Screenshots](docs/screenshots.png)

## Features

- **Home screen** with an icon for every registered app
- **Status bar** (time, date, optional WiFi and battery) and **navigation bar** with
  back, home and recent apps; full screen apps use edge swipes instead
- **App registration API**: an app is a name, an icon and a factory
- **Documents by type**: `open(path)` starts the app registered for the
  extension of the file, e.g. from the file browser
- **Back stack and recent apps**: apps save their state in an `Intent` and are
  restored when the user comes back
- **Settings** in a JSON file (TinyJSON): the dark mode, and the last opened
  document of the viewer apps
- **Background services** that run whichever app is shown (music playback,
  the time server, ...)
- **One look** for all apps (the look of the e-mail app), TinyFonts for all text
- One app at a time: only the app on the screen uses memory
- Runs on microcontrollers (e.g. ESP32-S3) and on the desktop in an SDL2
  window, built with CMake

## Apps

| App | What it does | Header | Needs |
|---|---|---|---|
| Home, Recent apps | the launcher and the recents button | `TinyOS.h` (built in) | |
| Editor | text files; menu: New, Open, Save, Save as, Exit | `TinyOS.h` | |
| Files | browse folders, open files by type, delete files and folders | `TinyOS.h` | |
| To-do | a to-do list: add, check off, delete, clear completed | `TinyOS.h` | |
| Calendar | month view and the agenda of a day: add and delete events | `TinyOS.h` | |
| Clock | alarms, timer (presets or any duration), stopwatch | `TinyOS.h` | |
| Settings | dark mode, WiFi (networks, password), time zone, sleep time, recent apps, system information; Sleep and Shutdown | `TinyOS.h` | |
| Calculator | keypad, functions, units, plots | `TinyOS/Apps/CalculatorApp.h` | [TinyCalculator](https://github.com/pschatzmann/TinyCalculator) |
| E-Book | MOBI, AZW, AZW3 and PRC books | `TinyOS/Apps/EBookApp.h` | [TinyMobi](https://github.com/pschatzmann/TinyMobi), [TinyJPEG](https://github.com/pschatzmann/TinyJPEG) |
| E-Mail | read, write and fetch mails (IMAP, SMTP) | `TinyOS/Apps/EMailApp.h` | [TinyEMail](https://github.com/pschatzmann/TinyEMail), [TinyFATFS](https://github.com/pschatzmann/TinyFATFS), TinyJPEG |
| Time | time server: NTP, GNSS and BLE sources, NTP and BLE publishing | `TinyOS/Apps/TimeApp.h` | [Arduino-TimeServices](https://github.com/pschatzmann/Arduino-TimeServices), [TinyNTP](https://github.com/pschatzmann/TinyNTP) |
| Images | BMP, JPEG, PNG and GIF | `TinyOS/Apps/ImageViewerApp.h` | TinyJPEG |
| Media | music (WAV, MP3, AAC) and videos (AVI, MP4, MPEG, MPEG-TS with Motion-JPEG, H.264 or MPEG-1) | `TinyOS/Apps/MediaPlayerApp.h` | [arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools), [codec-helix](https://github.com/pschatzmann/codec-helix), TinyJPEG, [TinyH264](https://github.com/pschatzmann/TinyH264), [TinyMPG](https://github.com/pschatzmann/TinyMPG) |
| Phone | calls and text messages over SIP (a SIP server, or directly between the phones of the network); answers in the background | `TinyOS/Apps/PhoneApp.h` | [TinySIP](https://github.com/pschatzmann/TinySIP), [TinyMDNS](https://github.com/pschatzmann/TinyMDNS), arduino-audio-tools, [codec-g7xx](https://github.com/pschatzmann/codec-g7xx) |

Every app needs TinyGPU, TinyMaterialDesign, TinyFonts and
[TinyJSON](https://github.com/pschatzmann/TinyJSON).

Files opens these document types:

| Extensions | App |
|---|---|
| `.txt .md .csv .log .ini .json .xml .html .htm .cfg .conf .yaml .yml .h .c .cpp .ino .py .js` | Editor |
| `.mobi .azw .azw3 .prc` | E-Book |
| `.bmp .jpg .jpeg .png .gif` | Images |
| `.wav .mp3 .aac .avi .mp4 .m4v .mov .mpg .mpeg .ts` | Media |

More can be added with `AppInfo::setFileTypes()` or `TinyOS::associate()`.

### Using the apps

- **Navigation**: back (◁) goes back a step (up a folder, closes a dialog,
  closes the app), home (○) shows the home screen, recents (□) lists the
  recently used apps; pressed twice, it switches to the last one. Without
  the bars (full screen): a swipe from the left edge is back, a swipe up from
  the bottom edge is home, and in a book or a video a swipe down from the top
  edge shows the bars again.
- **Editor**: the document fills the screen below the app bar. A new document
  asks for its file name on the first save, and Save as always does (✓ in the
  app bar or Done saves, ✕ cancels); without an extension ".txt" is added, and
  replacing another file asks first. New, Open, Exit and back ask to save
  changes. Text is added and deleted at the end.
- **Files**: tap a folder to open it, a file to open it with its app; + makes
  a new text document. To delete, long press a file or folder to select it and
  tap more to select them too; the bin deletes them after asking (folders with
  all their content). ✕ or back ends the selection.
- **To-do**: + adds a task, a tap checks it off (or on again), a long press
  deletes it; the menu has Clear completed. The tasks are kept in
  `/.tinyos/todo.json`.
- **Calendar**: today is circled, days with events have a dot. Tap a day to
  see its events; swipe the month (or ◀ ▶) to change it; the menu has Today.
  + adds an event to the selected day (title and an optional time like 9:30),
  a long press deletes one. The events are kept in `/.tinyos/calendar.json`.
  Today comes from the clock of the system (`TinyOS::clock`; NTP on the
  ESP32); without a date the build date is used.
- **Clock**: Alarms (+ adds one: the time with a keypad, the repeat and an
  optional label; ✓ saves; a tap edits it, with Delete), Timer (1 / 5 / 10
  min, or Set for any duration as h:mm; Start, Reset) and Stopwatch (laps).
- **E-Book**: swipe to turn pages; links (in blue) jump to their chapter, and
  a swipe back from there returns to the page of the link (e.g. the table of
  contents). The book is shown full screen; a double tap on the page (or a
  swipe down from the top edge) shows the bars (title and menu), another
  double tap hides them again.
- **Media, Images**: the menu has Open, About (Media: the supported formats)
  and Exit. The media player plays music and videos: the picture (the video,
  or a cover for music), title, info, progress and previous / play-pause /
  stop / next for the music and video files of the folder; at the end of a
  file the next one is played. The music goes on when you leave the app;
  starting a video stops it. A video starts full screen (a landscape video on
  a portrait display turned by 90 degrees); a tap switches between full
  screen and the regular display. In Images, swipe for the next / previous
  picture of the folder.
- **Settings**: dark mode; WiFi shows the connection and opens the WiFi page
  (scan, choose a network, password, connect / disconnect); the time zone;
  Sleep: the time without a touch until the device sleeps; the menu has Sleep
  (now) and Shutdown (the reset button starts the ESP32 again); the System card
  shows uptime, memory (heap and PSRAM on the ESP32), free storage, CPU,
  display, updates per second and the number of apps and services, updated
  every second.
- **Phone**: TinySIP's telephone (Phone, Messages, Contacts, Log and the
  settings). The phone runs as a service, so it can be called whichever app
  is shown: a call that comes in switches the screen on and shows the Phone
  app, and when the call is over the app shown before comes back. The ringtone
  and the call take the audio output (music stops). The device stays awake
  during a call; while the phone can be called it does not sleep (the screen
  still goes off), as a sleeping WiFi does not hear the calls. Needs an audio
  output with a microphone (`Device::hasMicrophone()`, e.g. the ES8311 of the
  Hosyond board). Settings, contacts and messages are in `/.tinyos/phone`.
- **Last documents**: E-Book, Editor, Images and Media show their last
  document again when they are started from the home screen (the book, the
  text and the picture are opened, music and videos are ready to play).

## Building on the desktop

Needs CMake, a C++17 compiler and SDL2 (`sudo apt install libsdl2-dev`).

```sh
cmake -B build -S .
cmake --build build -j
./build/examples/pda          # the PDA with all apps
./build/examples/custom-app     # how to write own apps
ctest --test-dir build          # unit tests and a run of every app
```

The libraries are taken from the folder next to TinyOS (the Arduino libraries
folder) if they are there, otherwise they are downloaded from GitHub. Apps can
be switched off, e.g. `-DTINYOS_WITH_EMAIL=OFF` (also `CALCULATOR`, `EBOOK`,
`TIME`, `IMAGES`, `MEDIA` and `PHONE`); `-DTINYOS_TLS=OFF` builds without TLS (e-mail
then cannot fetch).

- The PDA keeps its files on its "SD card": the Arduino-Emulator's `SD_MMC`
  is the folder `build/tinyos-files` (the environment variable `SD_MMC_ROOT`
  selects another one); copy books to `Books`,
  music to `Music` and videos to `Videos`. A sample text, picture and sound
  are created on the first start.
- The sound goes to the default output of the computer (MiniAudio).
- The NTP server of the Time app listens on port 12123 (`TS_NTP_PORT`
  selects another one; port 123 needs privileges).
- `TINYGPU_SDL_SCALE=2` makes the window larger.

`tinyos_screenshots` starts every app on a display in memory and saves BMP
files (`TINYOS_SCREENSHOTS=<folder>`, optional `TINYOS_SAMPLE_BOOK=<book.mobi>`
and `TINYOS_SAMPLE_MEDIA=<folder>` with music and video files, which are
played and checked). For tests of your own apps,
`TinyOS/Testing/MemoryBoard.h` provides a board in memory with scripted
touches.

## Arduino

### Libraries

Install TinyOS and the libraries it needs in the Arduino libraries folder
(e.g. with `git clone` into `~/Arduino/libraries`):

| Library | Needed for |
|---|---|
| [TinyGPU](https://github.com/pschatzmann/TinyGPU), [TinyMaterialDesign](https://github.com/pschatzmann/TinyMaterialDesign), [TinyFonts](https://github.com/pschatzmann/TinyFonts), [TinyJSON](https://github.com/pschatzmann/TinyJSON) | always |
| [arduino-lowpower](https://github.com/pschatzmann/arduino-lowpower) | the power saving of `TinyOS/Device.h` (`TINYOS_WITH_SLEEP`) |
| [arduino-audio-tools](https://github.com/pschatzmann/arduino-audio-tools), [arduino-audio-driver](https://github.com/pschatzmann/arduino-audio-driver) | the audio output of `TinyOS/Device.h` (`TINYOS_WITH_AUDIO`) |
| [TinyCalculator](https://github.com/pschatzmann/TinyCalculator) | Calculator |
| [TinyMobi](https://github.com/pschatzmann/TinyMobi), [TinyJPEG](https://github.com/pschatzmann/TinyJPEG) | E-Book |
| [TinyEMail](https://github.com/pschatzmann/TinyEMail), [TinyFATFS](https://github.com/pschatzmann/TinyFATFS), TinyJPEG | E-Mail |
| [Arduino-TimeServices](https://github.com/pschatzmann/Arduino-TimeServices), [TinyNTP](https://github.com/pschatzmann/TinyNTP) | Time |
| TinyJPEG | Images |
| arduino-audio-tools, [codec-helix](https://github.com/pschatzmann/codec-helix), TinyJPEG; [TinyH264](https://github.com/pschatzmann/TinyH264), [TinyMPG](https://github.com/pschatzmann/TinyMPG) for H.264 / MPEG-1 videos | Media |
| [TinySIP](https://github.com/pschatzmann/TinySIP), [TinyMDNS](https://github.com/pschatzmann/TinyMDNS), arduino-audio-tools, [codec-g7xx](https://github.com/pschatzmann/codec-g7xx) | Phone |
| [TinyHID](https://github.com/pschatzmann/TinyHID) | a mouse and keyboard (`TINYOS_WITH_HID`) |

Apps whose libraries you do not install are switched off with
`TINYOS_WITH_...=0` (see [Configuration](#configuration)).

### A sketch

- Select the board with `#define TINYOS_BOARD TINYGPU_BOARD_...` (see
  [Boards](#boards)) before the includes, or use the default.
- Include `<SPI.h>`, `<Wire.h>` and `TinyOS.h` first: the Arduino library
  discovery finds a library by its top level header (`TinyOS.h`,
  `AudioTools.h`, ...), only then its other headers (`TinyOS/Device.h`, ...).
- Keep large apps in separate `.cpp` files of the sketch (see
  `examples/pda/PdaApps.h`): on the ESP32 one translation unit with all apps
  is too large for the linker (`l32r: literal target out of range`), and
  TinyFATFS (e-mail) and the SD library of the Arduino core both define a
  global `SD`, so they must be in different files.

### ESP32-S3 (Hosyond 2.8" display)

`examples/pda` runs on the Hosyond ESP32-S3 2.8" display (240 x 320, SD card,
audio codec). Board settings in the Arduino IDE (Tools):

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB |
| PSRAM | OPI PSRAM |
| Partition Scheme | a large app partition, e.g. "16M Flash (3MB APP/9.9MB FATFS)" |
| USB CDC On Boot | Enabled (the messages on Serial) |

or with arduino-cli:

```sh
arduino-cli compile --upload -p /dev/ttyACM0 \
  -b esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc \
  examples/pda
```

The PDA with all apps but e-mail needs about 2.5 MB of the app partition
(`-DTINYOS_WITH_EMAIL=0`, e.g. `--build-property "compiler.cpp.extra_flags=-DTINYOS_WITH_EMAIL=0"`).
While the device sleeps (power saving) the USB port may not answer an upload:
touch the screen first, or hold BOOT and press RESET. On screens lower than
400 pixels the e-mail app runs full screen.

## Usage

```cpp
#define TINYOS_BOARD TINYGPU_BOARD_HOSYOND_ESP32S3_28  // or TINYGPU_BOARD_DESKTOP (see below)
#include <SPI.h>   // display (TinyGPU)
#include <Wire.h>  // touch (TinyGPU)
#include <TinyOS/Device.h>
#include <TinyOS/Apps/CalculatorApp.h>

tinyos::Device device;  // display, SD card, audio output and power saving of the board
tinyos::TinyOS os(device.board());

void setup() {
  device.begin();                       // storage (on the desktop the folder SD_MMC_ROOT), audio output
  if (device.storage()) os.setFileSystem(*device.storage());  // also the place of the settings
  tinyos::CalculatorApp::install(os);
  tinyos::EditorApp::install(os);
  tinyos::FileBrowserApp::install(os);
  tinyos::TodoApp::install(os);
  tinyos::SettingsApp::install(os);
  device.enablePowerSaving(os);         // backlight off and light sleep when idle
  os.begin();
}

void loop() {
  os.update();
  delay(1);
}
```

### Boards

`TinyOS/Device.h` defines the hardware of every board of TinyGPU; one define
selects it. The boards and the default (the Hosyond board on the ESP32, the
desktop otherwise) are in `TinyOS/Config.h`:

| `TINYOS_BOARD` | Display | Storage | Audio output | Sleep |
|---|---|---|---|---|
| `TINYGPU_BOARD_DESKTOP` | SDL window, `TINYOS_WIDTH` x `TINYOS_HEIGHT` | the folder `SD_MMC_ROOT` (Arduino-Emulator) | `MiniAudioStream` | (waits) |
| `TINYGPU_BOARD_HOSYOND_ESP32S3_28` | Hosyond ESP32-S3 2.8", 240 x 320 | SD card (`SD_MMC`) | ES8311 (`AudioBoardStream`) | light sleep |
| `TINYGPU_BOARD_GUITION_ESP32S3_43` | Guition JC4827W543, 480 x 272 | LittleFS | I2S amplifier (`I2SStream`) | light sleep |
| `TINYGPU_BOARD_ESP32_CYD_24` | ESP32-2432S028R ("Cheap Yellow Display"), 240 x 320 | LittleFS | internal DAC (`AnalogAudioStream`) | light sleep |
| `TINYGPU_BOARD_GUITION_ESP32P4_43` | Guition JC4880P443 (ESP32-P4), 480 x 800 | SD card (`SD_MMC`) | ES8311 (`AudioBoardStream`) | light sleep |
| `TINYGPU_BOARD_WEACT_STM32H750` | WeAct MiniSTM32H750, 160 x 80, no touch | - | - | - |
| `TINYGPU_BOARD_STM32F723_DISCOVERY` | STM32F723E-Discovery, 240 x 240 | - | - | - |
| `TINYGPU_BOARD_TFT_ESPI` | any TFT_eSPI display, `TINYOS_WIDTH` x `TINYOS_HEIGHT` | - | - | - |

`device.storage()` is `nullptr` on the boards without storage. `TINYOS_WITH_AUDIO=0` leaves the audio output out (no arduino-audio-tools
needed), `TINYOS_WITH_SLEEP=0` the power saving (no arduino-lowpower). Only
the Hosyond board and the desktop are tested with TinyOS. A new board is a
further section in `Device.h` with its LCD board class, storage, audio output
and whether it can sleep.

The apps appear on the home screen in the order of registration.

`examples/pda` registers all apps with the services they need: the WiFi
(`DefaultWifi`), the time from NTP (`NtpTimeService`), the sound of the alarms
(`AlarmSound`), the telephone (`PhoneService`) and sample documents on an empty storage (`SampleFiles`). The
optional apps are switched with `TINYOS_WITH_CALCULATOR`, `..._EBOOK`,
`..._EMAIL`, `..._TIME`, `..._IMAGES`, `..._MEDIA` and `..._PHONE` (`TinyOS/Config.h`,
e.g. `-DTINYOS_WITH_EMAIL=0`). The apps are registered in several .cpp files
of the sketch, with the services as global objects there: on the ESP32 one
translation unit with every app (or every video decoder) is too large for the
linker (`l32r: literal target out of range`).

### Writing an app

Derive from `ScreenApplication`, which gives the app its own TinyMaterialDesign
`Screen` in the area between the status and the navigation bar, with the
system theme and the grey background:

```cpp
class CounterApp : public tinyos::ScreenApplication {
 public:
  // called before the app is closed: the state goes into the intent
  void saveState(tinyos::Intent& intent) override { intent.data = std::to_string(count_); }

 protected:
  void build(const tinyos::Intent& intent) override {
    if (!intent.data.empty()) count_ = atoi(intent.data.c_str());
    bar_ = tinyos::AppStyle::appBar(width(), "Counter", theme());
    screen().addFixedWidget(bar_);
    button_ = tinymd::Button<tinyos::RGB>(tinymd::Bounds(20, 80, width() - 40, 48), "+1");
    button_.onClick = [this]() { ++count_; };
    screen().addWidget(button_);
  }

 private:
  tinymd::AppBar<tinyos::RGB> bar_;
  tinymd::Button<tinyos::RGB> button_;
  int count_ = 0;
};
```

Add or remove widgets of a container in `tick()`, not in a callback of one of
its widgets (the container is iterating over them). Apps that bring their own
`tinymd::App` (like the readers of TinyMobi or Arduino-TimeServices) derive
from `Application` and create it on `context.board()`, see `EBookApp.h` and
`TimeApp.h`.

### Registering apps

```cpp
// a class with a default constructor
os.registerApp<CounterApp>("Counter", tinyos::icons::calculator).setColor(0x8E24AA);

// any factory, with options
os.registerApp("Notes", tinyos::icons::textFile, [] { return new NotesApp(); })
    .setColor(0xF4511E)          // color of the launcher tile
    .setFileTypes(".note,.txt")  // documents the app opens
    .setFullScreen(false)        // true: no status and navigation bar
    .setHidden(false);           // true: not on the home screen

// open .log files with Notes, whatever else is registered for them
os.associate(".log", "Notes");
```

The icon is any function with the TinyMaterialDesign `IconPainter`
signature; `tinyos::icons` has calculator, book, editor, file, textFile, mail,
folder, clock, image, music, video, todo, calendar, settings and more.

### The life of an app

Only the app on the screen exists. The OS creates it with its factory, calls
`begin(context, intent)` and then `update()` from every `loop()`. When another
app is shown it calls `saveState(intent)` and `end()` and deletes the app. The
saved intent goes on the back stack and into the recent apps, and is passed
to `begin()` when the app is started again.

| Method | |
|---|---|
| `bool begin(AppContext&, const Intent&)` | start; the intent says why (`main`, `view` a document, `new` document in a folder) |
| `void update()` | called from every `loop()` |
| `bool onBack()` | back button: return true if handled (e.g. folder up, close a dialog), false closes the app |
| `void saveState(Intent&)` | store what is needed to restore the app |
| `void end()` | before the app is deleted |

From the app, the `AppContext` starts other apps and documents:
`launch(name, intent)`, `open(path)`, `finish()`, `home()`, `showRecents()`,
`switchTo(name, intent)`, plus `fileSystem()`, `settings()`, `theme()`,
`now()` and the `registry()`. Navigation requests are carried out at the start
of the next `update()`, so they can be called from any widget callback.

### Look

All apps look like the e-mail app: a 56 pixel app bar in the primary color
(black in dark mode) with the menu on the right, a grey screen with white
cards for list rows, black text with grey hints in entry fields, and TinyFonts
(Lato) for all text. The helpers for own apps:

| Header | |
|---|---|
| `TinyOS/UI/AppStyle.h` | `appBar()`, `styleCard()`, `card()`, `styleField()`, `screenColor()` |
| `TinyOS/UI/FileMenu.h` | the menu with Open (a file dialog with your file types) and Exit |
| `TinyOS/UI/MediaControls.h` | the layout of the music and video player |
| `TinyOS/UI/SystemTheme.h` | the system theme and fonts (`systemTypography()`, `compactTypography()`) |

Apps from other libraries that bring their own bitmap-font themes get the
TinyFonts typography too (the Time app), and the e-book reader gets the
colored title bar (with a TinyMobi that has
`MobiReaderApp::setTitleBarColors()`).

### Settings

The settings are a JSON file of the storage, `/.tinyos/settings.json`, read
and written with TinyJSON: the dark mode and text values per app and key.

```json
{"darkMode":false,"values":[{"app":"E-Book","key":"lastDocument","value":"/Books/novel.mobi"}]}
```

```cpp
std::string last = context().lastDocument();   // in an app: its last document
context().rememberDocument(path);
context().settings().set(context().appName(), "zoom", "2");   // saved at once
std::string zoom = context().settings().get(context().appName(), "zoom", "1");
```

### Storage

`FileSystem` is the storage of the apps and the settings:

- `PosixFileSystem(root)`: the desktop, and on the ESP32 every file system
  mounted in the VFS (e.g. `"/sd"` after `SD.begin()`, `"/littlefs"`)
- `ArduinoFileSystem<FS>(fs)`: any Arduino file system object (SD, LittleFS,
  ...); include the file system library and then
  `TinyOS/FS/ArduinoFileSystem.h`

Besides reading and writing files it lists folders sorted, creates and
removes folders, removes a folder with all its content (`removeAll()`) and
reports the size and the used space (`usage()`: `statvfs` on the desktop,
`totalBytes()` / `usedBytes()` of Arduino file systems).

### Music and video

The media player plays to an audio-tools `AudioStream` that the sketch starts:
`I2SStream`, `AudioBoardStream`, ... on a board, `MiniAudioStream` on the
desktop.

```cpp
AudioBoardStream audioOut(audio_driver::ESP32S3HosyondDisplay);

audioOut.begin(audioOut.defaultConfig(TX_MODE));
tinyos::MediaPlayerApp::install(os, &audioOut);  // nullptr: videos without sound
```

- **Music**: the type of a file comes from its extension with audio-tools'
  `MimeResolver` (`.mp3` -> `audio/mpeg`, `.aac` -> `audio/aac`, `.wav` ->
  `audio/vnd.wave`), and `DecoderHelix` (a `MultiDecoder` with the helix MP3
  and AAC decoders and the WAV decoder) picks the decoder for it. Playback runs
  as a TinyOS service (`TinyOS/Apps/AudioPlayback.h`), so it goes on in the
  background; `AudioPlayback::instance()` controls it from anywhere.
- **Video** (`TinyOS/Apps/VideoPlayback.h`, while the app is shown):
  audio-tools' `VideoPlayer`. The container (AVI, MP4, MPEG program stream,
  MPEG-TS) and the video codec (Motion-JPEG with TinyJPEG, H.264 with
  TinyH264, MPEG-1 with TinyMPG) are recognized from the data. Motion-JPEG is
  built in; H.264 and MPEG-1 are added with a global
  `VideoDecoderRegistration<audio_tools::H264Decoder>` (or `MPGDecoder`), each
  in a .cpp file of its own (see `examples/pda/h264.cpp`). The sound (MP3,
  AAC or PCM) uses the helix decoders. MP2 sound (usual in MPEG-1 files) is
  not decoded: such videos play without sound. MPEG-TS has no frame rate in
  its headers: it is played at 25 frames per second. On a microcontroller
  Motion-JPEG is by far the cheapest to decode:
  `ffmpeg -i in.mp4 -vf "scale=320:-2,fps=15" -c:v mjpeg -q:v 5 -c:a mp3 out.avi`.
  MP4 files need their index at the start (`-movflags +faststart`), H.264 the
  baseline profile:
  `ffmpeg -i in.mp4 -vf "scale=320:-2" -c:v libx264 -profile:v baseline -c:a aac -movflags +faststart out.mp4`.

### Phone

`PhoneService` (`TinyOS/Apps/PhoneApp.h`) owns TinySIP's `Telephone` (the
SIP client, the audio, the files, the settings, the contacts, the calls and
the text messages, without a screen) and runs it as a TinyOS service. The
Phone app is only the screen: TinySIP's `TelephoneGUI` attached to the
running telephone while the app is shown, so nothing is lost when you
switch apps (a message that comes in meanwhile is marked as unread).

```cpp
static tinyos::PhoneService phone(audio);  // started with RXTX_MODE: microphone and speaker
phone.install(os);                         // the service and the Phone app
```

`install(os, keepReachable)`: with `keepReachable` (the default) a wakeup
source keeps the device from sleeping while the phone can be called; the
screen still goes off after the sleep time. Without it the phone is reachable
only while the device is awake.

### Mouse and keyboard

`TinyOS::addInput()` takes a TinyMaterialDesign `InputExtension`, e.g.
`tinymd::TinyHIDInput` for the keyboards and mice of
[TinyHID](https://github.com/pschatzmann/TinyHID) (USB, BLE, Bluetooth,
CH9350). The pointer moves over the whole display, the bars included: a click
is a tap (Back, Home and Recents too), a drag with the button held is a swipe,
the wheel scrolls the app under the pointer, and the keys type into the text
field being edited. The pointer is drawn on top of the apps and the bars by
`PointerDisplay`, which keeps a copy of the display (on the ESP32 in PSRAM):
when only the pointer moves, two small rectangles are written and no app
redraws. A mouse that moves wakes the screen.

```cpp
thid::USBHIDInput usbIn;            // TinyHID: the USB port as host
thid::HIDBridge bridge;
tinymd::TinyHIDInput<RGB> pointer;  // TinyMaterialDesign/Input/TinyHIDInput.h

bridge.addInput(usbIn);
bridge.addOutput(pointer);
bridge.begin();
os.addInput(pointer);
os.addService([]() { bridge.loop(); });
```

`examples/pda` does this in `hid.cpp` (`TINYOS_WITH_HID`, on by default on the
ESP32): on an ESP32-S2/S3/P4 with the board setting "USB Mode: USB-OTG
(TinyUSB)" (`USBMode=default`) the USB port takes a mouse or a keyboard. There
is no USB serial port then, and the upload needs the bootloader (hold BOOT and
press RESET). While a USB device is connected the device does not sleep (the
screen still goes off).

### Time services

The Time app shows the GUI of Arduino-TimeServices. `NtpTimeService`
(`TinyOS/Apps/NtpTimeService.h`, see `examples/pda/time.cpp`) owns the
`TimeEngine`, the NTP sources and the NTP server, which keep running in the
background: `TimeApp::install(os, engine)` adds a service that ticks the
engine; the NTP queries block, so they run in their own thread (desktop) or
task (ESP32). The clock of TinyOS follows NTP, and `checkTime()` has NTP set
an invalid time again at once (e.g. after a sleep).

### WiFi

```cpp
tinyos::DefaultWifi wifi;   // TinyOS/Core/DefaultWifi.h: Esp32Wifi on the ESP32, else SimulatedWifi
wifi.begin();               // connects with the stored credentials
os.setWifi(wifi.control());
```

Settings then shows the connection and opens the WiFi page (`TinyOS::kWifi`,
which any app can `launch()`), the status bar shows a WiFi icon, and the
Time app uses it. `context().wifi()` gives the apps access to it.

### Background services and the status bar

```cpp
os.addService([] { ntpPublisher.process(); });  // runs in every update()
os.batteryLevel = [] { return 80; };             // status bar: battery in percent
os.wifiLevel = [] { return 3; };                 // status bar: WiFi bars 0..4 (default: from setWifi())
os.clock = [](tinyos::ClockTime& t) { ... };     // the time and date of the status bar
```

## Configuration

Set before including `TinyOS.h` (see `TinyOS/Config.h`):

| Macro | Default | |
|---|---|---|
| `TINYOS_STATUS_BAR_HEIGHT` | 24 | pixels |
| `TINYOS_NAV_BAR_HEIGHT` | 36 | pixels |
| `TINYOS_EDGE_ZONE` / `TINYOS_EDGE_SWIPE_DISTANCE` | 8 / 40 | edge swipes of full screen apps |
| `TINYOS_MAX_RECENTS` / `TINYOS_MAX_BACK_STACK` | 8 / 16 | |
| `TINYOS_EDITOR_MAX_BYTES` | 32768 | larger files are opened read only |
| `TINYOS_IMAGE_MAX_BYTES` | 1 MB | |
| `TINYOS_WITH_CALCULATOR`, `..._EBOOK`, `..._EMAIL`, `..._TIME`, `..._IMAGES`, `..._MEDIA`, `..._PHONE` | 1 | the optional apps of `examples/pda` |
| `TINYOS_WITH_HID` | 1 on the ESP32 | a USB mouse and keyboard in `examples/pda` ([TinyHID](https://github.com/pschatzmann/TinyHID)) |
| `TINYOS_MAIL_ADDRESS` / `TINYOS_MAIL_PASSWORD` / `TINYOS_MAIL_SD_CS` | placeholders / 10 | the account of the e-mail app (do not commit real credentials) |
| `TINYOS_NTP_PORT` | 123 | the NTP server of the time services |
| `TINYOS_WIDTH` / `TINYOS_HEIGHT` | 320 / 480 | the desktop window |
| `TINYOS_BOARD`, `TINYOS_WITH_AUDIO`, `TINYOS_WITH_SLEEP` | see [Boards](#boards) | `TinyOS/Device.h` |

## Limitations

- One app runs at a time; an app that is left is deleted and restored from
  its saved intent (TinyMaterialDesign allows only one `tinymd::App`).
- The editor adds and deletes text at the end (the behavior of
  TinyMaterialDesign's `TextArea`).
- Video frames are scheduled by the wall clock, not by the audio clock:
  audio-tools' `PacedVideoOutput` waits for the presentation time of a frame without
  checking for the end of its task, so with an audio clock that stops (pause,
  a video without sound) `VideoPlayer::end()` would never return. Video and
  sound are both read at the speed of the video, which keeps them together
  for normal videos.
- "Exit" in the menu of the e-mail app ends the program (TinyEMailGUI calls
  `exit()` / restarts the ESP32); use back or home instead.
- TinyEMail includes `<TinyFontsGPU.h>`, which the published TinyFonts does
  not contain. The CMake build provides a compatibility header
  (`cmake/compat`); in the Arduino IDE the e-mail app needs a TinyFonts that
  has it.
- TinyOS includes TinyJSON with `NO_TINYJSON_NAMESPACE`: its names (`Reader`,
  `Status`, `Error`, ...) stay in the `TinyJSON` namespace, as they would
  collide with names of other libraries.

## License

TinyOS is licensed under the [Apache License 2.0](LICENSE).
