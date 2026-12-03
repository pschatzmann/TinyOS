/**
 * @file custom-app.ino
 * @brief How to write and register your own apps.
 *
 * - CounterApp: a ScreenApplication (TinyMaterialDesign widgets) that keeps
 *   its count in the Intent, so it is restored after back / recents.
 * - Notes: registered with a lambda as factory; it opens ".note" files, so the
 *   file browser starts it for them.
 * - The built-in Files app and Editor.
 */
// the board (see TinyOS/Config.h; default: the Hosyond board on the ESP32, else the desktop),
// here without the audio output and the power saving (no further libraries needed)
// #define TINYOS_BOARD TINYGPU_BOARD_HOSYOND_ESP32S3_28
#define TINYOS_WITH_AUDIO 0
#define TINYOS_WITH_SLEEP 0
#include <Arduino.h>
#include <SPI.h>   // display (TinyGPU)
#include <Wire.h>  // touch (TinyGPU)

#include "TinyOS.h"  // first: the Arduino library discovery finds TinyOS by its top level header
#include "TinyOS/Device.h"

using namespace tinyos;

/// A counter: a label and two buttons.
class CounterApp : public ScreenApplication {
 public:
  // restore the state that was saved in the intent
  void saveState(Intent& intent) override { intent.data = std::to_string(count_); }

 protected:
  void build(const Intent& intent) override {
    if (!intent.data.empty()) count_ = atoi(intent.data.c_str());
    bar_ = tinymd::AppBar<RGB>(tinymd::Bounds(0, 0, width(), 48), "Counter");
    label_ = tinymd::Label<RGB>(tinymd::Bounds(0, height() / 2 - 60, width(), 40), "", tinymd::TypographyRole::kHeadline);
    label_.setAlign(tinymd::TextAlign::kCenter);
    minus_ = tinymd::Button<RGB>(tinymd::Bounds(width() / 2 - 110, height() / 2, 100, 44), "- 1",
                                 tinymd::ButtonVariant::kTonal);
    plus_ = tinymd::Button<RGB>(tinymd::Bounds(width() / 2 + 10, height() / 2, 100, 44), "+ 1");
    minus_.onClick = [this]() { change(-1); };
    plus_.onClick = [this]() { change(+1); };
    screen().addFixedWidget(bar_);
    screen().addWidget(label_);
    screen().addWidget(minus_);
    screen().addWidget(plus_);
    change(0);
  }

 private:
  tinymd::AppBar<RGB> bar_;
  tinymd::Label<RGB> label_;
  tinymd::Button<RGB> minus_, plus_;
  int count_ = 0;

  void change(int delta) {
    count_ += delta;
    label_.setText(std::to_string(count_).c_str());
  }
};

Device device;  // display and storage of the board
TinyOS os(device.board());

void setup() {
  Serial.begin(115200);
  device.begin();
  if (FileSystem* storage = device.storage()) {
    if (!storage->exists("/hello.note")) storage->writeText("/hello.note", "A note: opened by the Notes app");
    os.setFileSystem(*storage);
  }

  // an app class with a default constructor
  os.registerApp<CounterApp>("Counter", icons::calculator).setColor(0x8E24AA);

  // a factory function: here the built-in editor with another name and icon for ".note" files
  os.registerApp("Notes", icons::textFile, [] { return new EditorApp(); }).setColor(0xF4511E).setFileTypes(".note");

  FileBrowserApp::install(os);
  EditorApp::install(os);
  SettingsApp::install(os);
  os.begin();
}

void loop() {
  os.update();
  delay(1);  // lets the other tasks run (and the desktop not use 100% CPU)
}
