/**
 * @file usb_hid_sink.cpp
 * @brief See usb_hid_sink.h. Report IDs must match usb_descriptors.c.
 */
#include "hid/usb_hid_sink.h"

#include <cstring>

#include "tusb.h"

namespace {
// Report IDs of the composite HID interface; they must match the descriptor in usb_descriptors.c.
constexpr uint8_t kIdKeyboard = 1, kIdConsumer = 2, kIdMouse = 3;
}

// Reports are queued (small ring) and sent by pump() when the USB endpoint is ready: the input path never waits for the PC.
void UsbHidSink::push(const Report& r) {
  const uint8_t next = static_cast<uint8_t>((head_ + 1) % kQueue);
  if (next == tail_) return;  // full (PC not reading): drop; cannot happen at human speed
  q_[head_] = r;
  head_ = next;
}

// Boot-style keyboard report: 1 byte of modifiers + up to 6 keys (report ID is added by TinyUSB).
void UsbHidSink::keyboard(uint8_t mods, const uint8_t keys[6]) {
  Report r{1, {}};
  r.data[0] = mods;
  std::memcpy(r.data + 1, keys, 6);
  push(r);
}

// Consumer report: one 16-bit usage, 0 = released.
void UsbHidSink::consumer(uint16_t usage) {
  Report r{2, {}};
  r.data[0] = static_cast<uint8_t>(usage & 0xFF);
  r.data[1] = static_cast<uint8_t>(usage >> 8);
  push(r);
}

// Mouse report: buttons + vertical wheel + horizontal pan (the pad never moves the pointer).
void UsbHidSink::mouse(uint8_t buttons, int8_t wheel, int8_t pan) {
  Report r{3, {}};
  r.data[0] = buttons;
  r.data[1] = static_cast<uint8_t>(wheel);
  r.data[2] = static_cast<uint8_t>(pan);
  push(r);
}

// Send one queued report if the endpoint is ready. If the PC is suspended, wake it (remote wakeup) and
// keep the report queued until the bus resumes: a key press can wake the computer.
void UsbHidSink::pump() {
  if (tail_ == head_) return;
  if (tud_suspended()) {
    tud_remote_wakeup();  // wake the PC; the report is sent once the bus resumes
    return;
  }
  if (!tud_hid_ready()) return;
  const Report& r = q_[tail_];
  bool sent = false;
  switch (r.type) {
    case 1: {
      uint8_t keys[6];
      std::memcpy(keys, r.data + 1, 6);
      sent = tud_hid_keyboard_report(kIdKeyboard, r.data[0], keys);
      break;
    }
    case 2: {
      uint16_t usage = static_cast<uint16_t>(r.data[0] | (r.data[1] << 8));
      sent = tud_hid_report(kIdConsumer, &usage, sizeof(usage));
      break;
    }
    case 3:
      sent = tud_hid_mouse_report(kIdMouse, r.data[0], 0, 0, static_cast<int8_t>(r.data[1]),
                                  static_cast<int8_t>(r.data[2]));
      break;
  }
  if (sent) tail_ = static_cast<uint8_t>((tail_ + 1) % kQueue);
}
