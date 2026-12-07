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
#include "TinySIP/client/TelephoneService.h"
#include "TinySIP/gui/client/TelephoneGUI.h"
#include "TinyOS/Core/ScreenApplication.h"
#include "TinyOS/Core/TinyOS.h"

namespace tinyos {

/**
 * @brief The telephone in the background: the phone answers whichever app is
 * shown.
 *
 * Owns the TinySIP Telephone (the SIP client, the audio, the files) and the
 * TelephoneService (the logic of the phone: settings, contacts, calls, text
 * messages), which run as a TinyOS service. The Phone app is only the screen
 * of it:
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
 * The settings, the contacts and the messages are in /.tinyos/phone.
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
  explicit PhoneService(audio_tools::AudioStream& audio) : audio_(audio), telephone_(audio, audio), service_(telephone_) {}
  PhoneService(const PhoneService&) = delete;
  PhoneService& operator=(const PhoneService&) = delete;

  /// Starts the phone in the background and registers the Phone app. The
  /// storage must be ready (Device::begin()). keepReachable: no sleep while the
  /// phone can be called (see the class).
  AppInfo& install(TinyOS& os, bool keepReachable = true, const char* name = "Phone");

  tinysip::Telephone& telephone() { return telephone_; }
  tinysip::TelephoneService& service() { return service_; }

 private:
  audio_tools::AudioStream& audio_;
  tinysip::Telephone telephone_;
  tinysip::TelephoneService service_;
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
  bool keepAwake() const override { return phone_.service().isInCall(); }

 protected:
  void build(const Intent&) override {
    gui_.reset(new tinysip::TelephoneGUI<RGB>(phone_.service()));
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
  telephone_.setStorageFolder(kFolder);
  telephone_.setAudioStarted(true);  // the device has started the codec
  service_.setMessagesActive(true);
  service_.onCallStateChanged = [this](tinysip::SipCallState state, const String&) { callStateChanged(state); };
  // the ringtone and the calls take the audio output: music, videos and alarms wait
  if (MediaOutput::audio() == nullptr) MediaOutput::audio() = &audio_;
  service_.onAudioActive = [this](bool active) {
    if (active == interrupting_) return;
    interrupting_ = active;
    if (active) {
      MediaOutput::beginInterruption();
    } else {
      MediaOutput::endInterruption();
    }
  };
  service_.begin();  // the settings, the contacts and the messages of the last run
  os.addService([this]() {
    telephone_.loop();
    service_.setWifiConnected(WiFi.status() == WL_CONNECTED);
    service_.update(millis());
  });
  os.addWakeLock([this]() { return service_.isInCall(); });
  if (keepReachable) {
    // no sleep while the phone can be called (0: the device is needed now)
    os.addWakeupSource([this]() { return service_.isReachable() ? 0u : UINT32_MAX; });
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
