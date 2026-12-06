/**
 * @file usb_hid_sink.cpp
 * @brief See usb_hid_sink.h. Report IDs must match usb_descriptors.c.
 */
#include "hid/usb_hid_sink.h"

#include <cstring>

#include "hardware/structs/usb.h"
#include "pico/time.h"
#include "device/dcd.h"
#include "tusb.h"

namespace {
// Report IDs of the composite HID interface; they must match the descriptor in usb_descriptors.c.
constexpr uint8_t kIdKeyboard = 1, kIdConsumer = 2, kIdMouse = 3;
}  // namespace

// Reports are queued (small ring) and sent by pump() when the USB endpoint is ready: the input path never waits for the PC.
void UsbHidSink::push(const Report& report) {
    const uint8_t next = static_cast<uint8_t>((head_ + 1) % kQueue);
    if (next == tail_) return;  // full (PC not reading): drop; cannot happen at human speed
    q_[head_] = report;
    head_     = next;
}

// Boot-style keyboard report: 1 byte of modifiers + up to 6 keys (report ID is added by TinyUSB).
void UsbHidSink::keyboard(uint8_t mods, const uint8_t keys[6]) {
    Report report{1, {}};
    report.data[0] = mods;
    std::memcpy(report.data + 1, keys, 6);
    push(report);
}

// Consumer report: one 16-bit usage, 0 = released.
void UsbHidSink::consumer(uint16_t usage) {
    Report report{2, {}};
    report.data[0] = static_cast<uint8_t>(usage & 0xFF);
    report.data[1] = static_cast<uint8_t>(usage >> 8);
    push(report);
}

// Mouse report: buttons + vertical wheel + horizontal pan (the pad never moves the pointer).
void UsbHidSink::mouse(uint8_t buttons, int8_t wheel, int8_t pan) {
    Report report{3, {}};
    report.data[0] = buttons;
    report.data[1] = static_cast<uint8_t>(wheel);
    report.data[2] = static_cast<uint8_t>(pan);
    push(report);
}

// While TinyUSB says "suspended", look at the USB frame counter (it only advances when the host sends SOF packets,
// i.e. when the bus is awake). Frames arriving on a bus that is supposedly suspended mean the resume event was lost
// (seen behind a hub after the Mac woke up): inject it, so tud_suspended() clears and reports flow again.
void UsbHidSink::watch_bus_while_suspended(uint32_t now_ms) {
    if (now_ms - last_sample_ms_ < kBusSamplePeriodMs) return;
    last_sample_ms_      = now_ms;
    const uint16_t frame = static_cast<uint16_t>(usb_hw->sof_rd & USB_SOF_RD_BITS);
    live_samples_        = (frame != last_frame_) ? static_cast<uint8_t>(live_samples_ + 1) : 0;
    last_frame_          = frame;
    if (live_samples_ >= kLiveSamples) {
        live_samples_ = 0;
        dcd_event_bus_signal(0, DCD_EVENT_RESUME, false);
    }
}

// Ask the host to wake up, at most once per kWakeRetryMs: repeating the resume signal every loop iteration
// (about 1 kHz) is not allowed by the USB spec and can upset hubs.
void UsbHidSink::wake_host(uint32_t now_ms) {
    if (wake_sent_ && now_ms - last_wake_ms_ < kWakeRetryMs) return;
    if (!wake_sent_) first_wake_ms_ = now_ms;
    wake_sent_    = true;
    last_wake_ms_ = now_ms;
    tud_remote_wakeup();
}

// Send one queued report if the endpoint is ready. If the PC is suspended, wake it (remote wakeup) and
// keep the report queued until the bus resumes: a key press can wake the computer. Reports that wait longer than
// kStaleReportMs are dropped, so an old key press is never typed when the computer wakes up much later.
void UsbHidSink::pump() {
    const uint32_t now_ms = to_ms_since_boot(get_absolute_time());
    if (tud_suspended()) {
        if (!was_suspended_) {
            was_suspended_ = true;
            wake_sent_     = false;
            live_samples_  = 0;
        }
        watch_bus_while_suspended(now_ms);
        if (tail_ == head_) return;
        if (tud_suspended()) {  // (the check above may have just resumed)
            if (wake_sent_ && now_ms - first_wake_ms_ > kStaleReportMs) {
                tail_      = head_;  // stale: forget it
                wake_sent_ = false;
                return;
            }
            wake_host(now_ms);
            return;
        }
    }
    was_suspended_ = false;
    if (tail_ == head_) return;
    if (!tud_hid_ready()) return;
    const Report& report = q_[tail_];
    bool          sent   = false;
    switch (report.type) {
        case 1: {
            uint8_t keys[6];
            std::memcpy(keys, report.data + 1, 6);
            sent = tud_hid_keyboard_report(kIdKeyboard, report.data[0], keys);
            break;
        }
        case 2: {
            uint16_t usage = static_cast<uint16_t>(report.data[0] | (report.data[1] << 8));
            sent           = tud_hid_report(kIdConsumer, &usage, sizeof(usage));
            break;
        }
        case 3:
            sent = tud_hid_mouse_report(kIdMouse, report.data[0], 0, 0, static_cast<int8_t>(report.data[1]),
                                        static_cast<int8_t>(report.data[2]));
            break;
    }
    if (sent) tail_ = static_cast<uint8_t>((tail_ + 1) % kQueue);
}
