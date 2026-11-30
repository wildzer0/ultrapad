/**
 * @file usb_hid_sink.h
 * @brief HidSink that sends reports over USB (TinyUSB). Core 0 only.
 *
 * Reports are queued in a small ring buffer and sent one per call to pump(),
 * as soon as the USB endpoint is free. Order is always preserved, so a quick
 * press+release is never merged into nothing. If the PC is asleep, the first
 * report requests a remote wake-up.
 */
#pragma once

#include <cstdint>

#include "actions/executor.h"

class UsbHidSink : public HidSink {
public:
    void keyboard(uint8_t mods, const uint8_t keys[6]) override;
    void consumer(uint16_t usage) override;
    void mouse(uint8_t buttons, int8_t wheel, int8_t pan) override;

    /** Send at most one queued report. Call every main-loop iteration. */
    void pump();

private:
    struct Report {
        uint8_t type;  // 1 keyboard, 2 consumer, 3 mouse
        uint8_t data[8];
    };
    static constexpr uint8_t kQueue = 32;
    void                     push(const Report& report);

    Report  q_[kQueue];
    uint8_t head_ = 0, tail_ = 0;
};
