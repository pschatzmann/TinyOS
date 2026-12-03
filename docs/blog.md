# TinyOS: an App System for Touch Displays on the ESP32

![Screenshots](screenshots.png)

Cheap boards with a touch display and an ESP32-S3 are everywhere now. The
Hosyond 2.8" board, for example, has a 240 x 320 touch screen, 8 MB of PSRAM,
an SD card slot, an audio codec and WiFi. That is more than many of us had in
our first PC. Yet most sketches for these boards still do just one thing: they
show one screen, or a few screens tied together with a state variable and a
lot of `if` statements.

TinyOS is my attempt to do better. It is a small, Android-like app system as a
header-only C++ library for Arduino and the desktop. It is built on my
libraries [TinyGPU](https://github.com/pschatzmann/TinyGPU) (displays and
touch), [TinyMaterialDesign](https://github.com/pschatzmann/TinyMaterialDesign)
(widgets) and [TinyFonts](https://github.com/pschatzmann/TinyFonts).

## Why another layer?

As soon as a device does more than one thing, you need the same parts again
and again:

- a home screen to start things from;
- a way back: a back button, and a way to switch between what was open last;
- settings that survive a restart;
- a status bar with the time and the WiFi;
- files that open in the right viewer;
- services that keep running in the background, like music or the time sync.

None of this is hard on its own, but writing it again for every project takes
longer than the actual feature you wanted to build. TinyOS provides it once,
so that a new feature is just a new app.

## How it works

An app is a class with a name, an icon and a factory. Here is a complete app:

```cpp
class CounterApp : public tinyos::ScreenApplication {
 public:
  void saveState(tinyos::Intent& intent) override { intent.data = std::to_string(count_); }

 protected:
  void build(const tinyos::Intent& intent) override {
    if (!intent.data.empty()) count_ = atoi(intent.data.c_str());
    button_ = tinymd::Button<tinyos::RGB>(tinymd::Bounds(20, 80, width() - 40, 48), "+1");
    button_.onClick = [this]() { ++count_; };
    screen().addWidget(button_);
  }

 private:
  tinymd::Button<tinyos::RGB> button_;
  int count_ = 0;
};

os.registerApp<CounterApp>("Counter", tinyos::icons::calculator);
```

The app appears on the home screen. When the user goes somewhere else, it
saves its state in an `Intent`; when the user comes back with back or the
recents button, the state is given back to it.

The key design decision is **one app at a time**: only the app on the screen
exists in memory. When you leave it, it is destroyed. This is what makes a
dozen apps fit on a microcontroller, and it is why apps save their state
instead of just staying alive.

## What you get out of the box

The `pda` example turns the board into a little PDA. It has these apps:

- **Productivity:** an editor, a file browser, a to-do list and a calendar.
- **Tools:** a clock with alarms, a timer and a stopwatch, and a calculator.
- **Reading and media:**
  - an e-book reader for MOBI / AZW3;
  - an image viewer;
  - a media player for music (WAV, MP3, AAC) and videos (Motion-JPEG, H.264 and
    MPEG-1 in AVI, MP4, MPEG and MPEG-TS).
- **Connected:** an e-mail client, and an NTP time server.
- **System:** settings for the WiFi, the time zone, dark mode and sleep.

Each of these apps is optional: you only need the libraries of the apps you
use, and you can switch every one of them off with a define.

These apps also show how TinyOS ties my other libraries together. Each app is
a thin layer over a library that also works on its own. For example:

- the media player uses arduino-audio-tools;
- the e-book reader uses TinyMobi;
- the time server uses Arduino-TimeServices.

## Develop on the desktop, run on the device

Flashing an ESP32 takes about a minute. That is fine for the final test, but
painful when you only want to move a button by 4 pixels. So TinyOS also runs on
the desktop, in an SDL2 window, built with CMake. The same code, the same apps:
you build and run them in seconds, with a debugger.

The desktop build also brings testing:

- A board in memory takes scripted touches.
- A screenshot tool starts every app, taps through it and saves a screenshot.
  It checks the results on the way. The images in this post come from it.
- Running it again at 240 x 320 shows at once whether a layout breaks on the
  small screen.

## Boards

One `#define` selects the board. Each board brings its display, storage, audio
output and power saving:

```cpp
#define TINYOS_BOARD TINYGPU_BOARD_HOSYOND_ESP32S3_28
#include "TinyOS.h"
#include "TinyOS/Device.h"
```

Device.h defines all the boards of TinyGPU, including the Guition ESP32-S3 and
ESP32-P4 boards and the "Cheap Yellow Display". To be honest: so far only the
Hosyond board and the desktop have actually been tested.

## Limits

This is not Android, and it does not pretend to be. Video on an ESP32-S3 is
software decoding: about 10 frames per second for small Motion-JPEG videos,
less for H.264. There is one app at a time, and no multitasking beyond the
background services. But for a device that should do a handful of useful
things with a decent touch UI, it works surprisingly well.

## Try it

The library is on GitHub: https://github.com/pschatzmann/TinyOS. Start with
`examples/custom-app` to write your own app, or flash `examples/pda` to see
everything in action. The README has the details for the Arduino IDE,
arduino-cli and the desktop build.
