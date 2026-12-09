/**
 * @file hid.cpp
 * @brief PdaApps::installHID(): a USB mouse and keyboard with TinyHID
 * (https://github.com/pschatzmann/TinyHID) and TinyMaterialDesign's
 * TinyHIDInput.
 *
 * - Mouse: the pointer moves over the whole display; the left button is the
 *   finger (a click is a tap, also on the navigation bar; a drag is a swipe),
 *   the wheel scrolls. Moving it wakes the screen.
 * - Keyboard: types into the text field being edited (its on-screen keyboard
 *   is shown); Enter finishes.
 *
 * The USB port of the ESP32-S2/S3/P4 is then a host port: board setting
 * "USB Mode: USB-OTG (TinyUSB)" (arduino-cli: USBMode=default), the mouse
 * needs 5 V on VBUS. There is no USB serial port then, and an upload needs
 * the bootloader (hold BOOT while pressing RESET). With another USB mode the
 * file does nothing.
 *
 * Why a file of its own (see also PdaApps.h): TinyHID.h has a
 * `using namespace thid;`, and the USB host stack is only needed here.
 */
#include "PdaApps.h"

#if TINYOS_WITH_HID
#include "TinyHID.h"
#include "TinyHID/USBHIDInput.h"
#include "TinyMaterialDesign/Input/TinyHIDInput.h"
#include "TinyOS/Core/SystemInfo.h"

#if defined(ARDUINO) && THID_PLATFORM_ESP32 && SOC_USB_OTG_SUPPORTED && ARDUINO_USB_MODE == 0
#define PDA_USB_HOST 1
#endif

#if PDA_USB_HOST
static thid::USBHIDInput usbIn;            // the USB port as host: mice and keyboards (hubs too)
static thid::HIDBridge bridge;             // the inputs to the outputs
static tinymd::TinyHIDInput<tinyos::RGB> pointer;  // to the UI: the pointer, clicks, wheel and keys
// the connected devices: the device does not sleep while one is connected
// (asleep, the USB host does not see the mouse; the screen still goes off)
static int devices = 0;
static uint32_t mouseEvents = 0, keyEvents = 0;  // shown in Settings > About
static bool hostStarted = false;
static void onDevice(const thid::HIDEvent& e, void*) {
  if (e.type == thid::EventType::Mouse) {
    ++mouseEvents;
  } else if (e.type == thid::EventType::Keyboard) {
    ++keyEvents;
  } else {
    devices += e.type == thid::EventType::DeviceAdded ? 1 : -1;
    if (devices < 0) devices = 0;
  }
}
static thid::CallbackOutput deviceEvents(onDevice, nullptr,
                                         thid::eventMask(thid::EventType::DeviceAdded) |
                                             thid::eventMask(thid::EventType::DeviceRemoved) |
                                             thid::eventMask(thid::EventType::Mouse) |
                                             thid::eventMask(thid::EventType::Keyboard));
#endif

void PdaApps::installHID(tinyos::TinyOS& os) {
#if PDA_USB_HOST
  bridge.addInput(usbIn);
  bridge.addOutput(pointer);
  bridge.addOutput(deviceEvents);
  hostStarted = bridge.begin();
  if (!hostStarted) Serial.println("hid: the USB host could not be started");
  os.addInput(pointer);
  // Settings > About: there is no USB serial log in host mode
  tinyos::TinyOS* system = &os;
  tinyos::SystemInfo::addLine("USB", []() {
    if (!hostStarted) return std::string("host failed");
    char buf[48];
    snprintf(buf, sizeof(buf), "%d device(s), %u mouse, %u key", devices, static_cast<unsigned>(mouseEvents),
             static_cast<unsigned>(keyEvents));
    return std::string(buf);
  });
  // every device on the bus (hubs too): address, vendor:product, speed (L/F/H)
  tinyos::SystemInfo::addLine("USB bus", []() {
    std::string out;
    for (uint8_t addr = 1; addr <= CFG_TUH_DEVICE_MAX + CFG_TUH_HUB; ++addr) {
      if (!tuh_mounted(addr)) continue;
      uint16_t vid = 0, pid = 0;
      tuh_vid_pid_get(addr, &vid, &pid);
      const tusb_speed_t speed = tuh_speed_get(addr);
      char buf[24];
      snprintf(buf, sizeof(buf), "%s%u:%04x:%04x%c", out.empty() ? "" : " ", addr, vid, pid,
               speed == TUSB_SPEED_LOW ? 'L' : speed == TUSB_SPEED_HIGH ? 'H' : 'F');
      out += buf;
    }
    return out.empty() ? std::string("nothing") : out;
  });
  tinyos::SystemInfo::addLine("Pointer", [system]() {
    if (!system->canDrawPointer()) return std::string("no memory");
    char buf[32];
    const tinygpu::Point p = pointer.pointer();
    snprintf(buf, sizeof(buf), "%d, %d %s", p.x, p.y, pointer.isPointerShown() ? "shown" : "hidden");
    return std::string(buf);
  });
  os.addService([]() { bridge.loop(); });  // receives the events (the same task as the UI)
  os.addWakeupSource([]() { return devices > 0 ? 0u : UINT32_MAX; });
#else
  (void)os;  // no USB host (e.g. "USB Mode: Hardware CDC"): no mouse
#endif
}
#endif
