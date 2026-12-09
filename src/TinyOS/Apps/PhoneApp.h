#pragma once
/**
 * @file PhoneApp.h
 * @brief The telephone of TinySIP: calls and text messages over SIP (a SIP
 * server, or direct calls between the phones of the network).
 * Needs https://github.com/pschatzmann/TinySIP, TinyMDNS, arduino-audio-tools
 * and codec-g7xx.
 */
// MediaSupport.h (AudioTools.h) first: the Arduino library discovery finds a library by its top level header
#include "TinyOS/Apps/MediaSupport.h"
#include <TinySIP.h>
#include "TinySIP/gui/client/TelephoneGUI.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"
#include "TinyOS/FS/FileSystem.h"

namespace tinyos {

/**
 * @brief The files of the phone in the storage of TinyOS (TinyOS::setFileSystem(): SD_MMC, LittleFS...):
 * a tinysip::SipStorage on a FileSystem.
 */
class PhoneStorage : public tinysip::SipStorage {
 public:
  explicit PhoneStorage(FileSystem& fs) : fs_(fs) {}

  bool begin() override { return true; }  // the device has begun the storage
  bool exists(const char* path) override { return fs_.exists(path); }
  tinysip::SipFile open(const char* path, const char* mode = "r") override {
    std::unique_ptr<FileHandle> file = fs_.open(path, mode != nullptr && mode[0] == 'w');
    if (!file) return tinysip::SipFile();
    return tinysip::SipFile(std::make_shared<File>(std::move(file)));
  }
  bool remove(const char* path) override { return fs_.remove(path); }
  bool mkdir(const char* path) override { return fs_.makeDirectory(path); }

 protected:
  FileSystem& fs_;

  /// A FileHandle as a file of the SipStorage
  class File : public tinysip::SipFileImpl {
   public:
    explicit File(std::unique_ptr<FileHandle> file) : file_(std::move(file)) {}
    ~File() override { close(); }
    int available() override { return file_ ? file_->available() : 0; }
    int read() override {
      uint8_t c;
      return file_ && file_->read(&c, 1) == 1 ? c : -1;
    }
    size_t read(uint8_t* data, size_t len) override { return file_ ? file_->read(data, len) : 0; }
    int peek() override {
      if (!file_) return -1;
      const uint32_t pos = file_->position();
      const int c = read();
      file_->seek(pos);
      return c;
    }
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t* data, size_t len) override { return file_ ? file_->write(data, len) : 0; }
    void flush() override {}
    void close() override {
      if (file_) file_->close();
      file_.reset();
    }
    size_t size() override { return file_ ? file_->size() : 0; }
    bool isOpen() override { return file_ != nullptr; }

   private:
    std::unique_ptr<FileHandle> file_;
  };
};

/**
 * @brief The telephone in the background: the phone answers whichever app is
 * shown.
 *
 * Owns the TinySIP Telephone (the SIP client, the audio, the files, the
 * settings, the contacts, the calls and the text messages), which runs as a
 * TinyOS service. The Phone app is only the screen of it:
 * - a call that comes in switches the screen on and shows the Phone app; when
 *   the call is over the app that was shown before comes back;
 * - while the phone rings or a call is on, it has the audio output: music,
 *   videos and alarms wait (MediaOutput::beginInterruption()); afterwards
 *   the music goes on and an alarm that still rings beeps and shows its
 *   screen;
 * - the device stays awake during a call, and with keepReachable the device
 *   does not sleep while the phone can be called (the screen still goes off):
 *   asleep, the WiFi does not hear the calls.
 *
 * The settings, the contacts and the messages are in /.tinyos/phone of the
 * storage of TinyOS (or of the storage of setStorage(), e.g. a share).
 *
 * @code
 *   static tinyos::PhoneService phone(audio);  // the codec: microphone and speaker
 *   phone.install(os);                         // the service and the Phone app
 * @endcode
 */
class PhoneService {
 public:
  /// The folder of the phone's files (settings, contacts, messages)
  static constexpr const char* kFolder = "/.tinyos/phone";

  /// audio: the microphone and the speaker (a codec with both, e.g. the ES8311
  /// of the Hosyond board), started by the device (Device::begin()).
  explicit PhoneService(audio_tools::AudioStream& audio) : audio_(audio), telephone_(audio, audio) {}
  PhoneService(const PhoneService&) = delete;
  PhoneService& operator=(const PhoneService&) = delete;

  /// Starts the phone in the background and registers the Phone app. The
  /// storage must be ready (Device::begin()). keepReachable: no sleep while the
  /// phone can be called (see the class).
  AppInfo& install(TinyOS& os, bool keepReachable = true, const char* name = "Phone");

  tinysip::Telephone& telephone() { return telephone_; }

  /// Where the phone's files are kept (e.g. a tinysip::SipSMBStorage on a share): by default the
  /// storage of TinyOS (TinyOS::setFileSystem()). Call before install().
  void setStorage(tinysip::SipStorage& storage) { storage_ = &storage; }

 private:
  audio_tools::AudioStream& audio_;
  tinysip::Telephone telephone_;
  tinysip::SipStorage* storage_ = nullptr;     // setStorage()
  std::unique_ptr<PhoneStorage> osStorage_;    // the storage of TinyOS
  TinyOS* os_ = nullptr;
  std::string name_;
  bool interrupting_ = false;     // MediaOutput::beginInterruption() while the phone has the audio
  bool launchedForCall_ = false;  // the Phone app was shown for a call that came in

  void callStateChanged(tinysip::SipCallState state);
};

/**
 * @brief The screen of the telephone: TinySIP's TelephoneGUI (Phone,
 * Messages, Contacts, Log and the settings) for the PhoneService.
 *
 * The screen is created when the app is shown and destroyed when another app
 * is shown; the phone goes on in the PhoneService.
 */
class PhoneApp : public ScreenApplication {
 public:
  static constexpr const char* kName = "Phone";

  explicit PhoneApp(PhoneService& phone) : phone_(phone) {}

  /// The device stays awake (and the screen on) during a call.
  bool keepAwake() const override { return phone_.telephone().isInCall(); }

 protected:
  void build(const Intent&) override {
    gui_.reset(new tinysip::TelephoneGUI<RGB>(phone_.telephone()));
    gui_->setStatusBarVisible(false);  // TinyOS shows the time and the WiFi
    gui_->begin(screen(), tinymd::Bounds(0, 0, width(), height()));
  }

  bool tick(uint32_t nowMs) override {
    gui_->update(nowMs);
    return false;  // the pages ask for their redraw
  }

 private:
  PhoneService& phone_;
  std::unique_ptr<tinysip::TelephoneGUI<RGB>> gui_;
};

inline AppInfo& PhoneService::install(TinyOS& os, bool keepReachable, const char* name) {
  os_ = &os;
  name_ = name;
  if (storage_ == nullptr && os.fileSystem() != nullptr) {
    osStorage_.reset(new PhoneStorage(*os.fileSystem()));
    storage_ = osStorage_.get();
  }
  if (storage_ != nullptr) telephone_.setStorage(*storage_);
  telephone_.setStorageFolder(kFolder);
#if TINYOS_WITH_TIME
  tinysip::SipClock::setNtpServer(nullptr);  // the time services of TinyOS set the clock (time())
#endif
  telephone_.setAudioStarted(true);  // the device has started the codec
  telephone_.setMessagesActive(true);
  telephone_.onCallStateChanged = [this](tinysip::SipCallState state, const String&) { callStateChanged(state); };
  // the ringtone and the calls take the audio output: music, videos and alarms wait
  if (MediaOutput::audio() == nullptr) MediaOutput::audio() = &audio_;
  telephone_.onAudioActive = [this](bool active) {
    if (active == interrupting_) return;
    interrupting_ = active;
    if (active) {
      MediaOutput::beginInterruption();
    } else {
      MediaOutput::endInterruption();
    }
  };
  telephone_.begin();  // the settings, the contacts and the messages of the last run
  os.addService([this]() {
    telephone_.setWifiConnected(WiFi.status() == WL_CONNECTED);
    telephone_.loop();
  });
  os.addWakeLock([this]() { return telephone_.isInCall(); });
  if (keepReachable) {
    // no sleep while the phone can be called (0: the device is needed now)
    os.addWakeupSource([this]() { return telephone_.isReachable() ? 0u : UINT32_MAX; });
  }
  return os.registerApp(name, icons::phone, [this]() { return new PhoneApp(*this); }).setColor(0x43A047);
}

/// A call that comes in shows the Phone app (the screen on); when it is over
/// the app before comes back.
inline void PhoneService::callStateChanged(tinysip::SipCallState state) {
  if (state == tinysip::SipCallState::Incoming) {
    os_->wakeUp();
    if (os_->currentAppName() != name_) {
      launchedForCall_ = true;
      os_->launch(name_);
    }
  } else if (state == tinysip::SipCallState::Idle && launchedForCall_) {
    launchedForCall_ = false;
    if (os_->currentAppName() == name_) os_->back();
  }
}

}  // namespace tinyos
