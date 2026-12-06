/**
 * @file usb_hid_sink.h
 * @brief HidSink that sends reports over USB (TinyUSB). Core 0 only.
 *
 * Reports are queued in a small ring buffer and sent one per call to pump(),
 * as soon as the USB endpoint is free. Order is always preserved, so a quick
 * press+release is never merged into nothing. If the PC is asleep, the first
 * report requests a remote wake-up.
 *
 * Suspend recovery: behind some hubs the resume event never reaches TinyUSB and tud_suspended() stays true
 * after the host woke up (the pad then looks dead until replugged). pump() watches the USB frame counter and,
 * if frames keep arriving while "suspended", tells TinyUSB the bus has resumed.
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
    static constexpr uint8_t  kQueue             = 32;
    static constexpr uint32_t kWakeRetryMs       = 500;   ///< minimum time between two remote wake-up signals
    static constexpr uint32_t kStaleReportMs     = 3000;  ///< reports older than this are dropped while suspended
    static constexpr uint32_t kBusSamplePeriodMs = 2;     ///< frame counter sampling period
    static constexpr uint8_t  kLiveSamples       = 5;     ///< consecutive samples with a new frame = bus is alive
    void                      push(const Report& report);
    void                      watch_bus_while_suspended(uint32_t now_ms);
    void                      wake_host(uint32_t now_ms);

    Report  q_[kQueue];
    uint8_t head_ = 0, tail_ = 0;

    // Suspend handling (see pump()).
    bool     was_suspended_  = false;
    uint32_t first_wake_ms_  = 0;
    uint32_t last_wake_ms_   = 0;
    bool     wake_sent_      = false;
    uint32_t last_sample_ms_ = 0;
    uint16_t last_frame_     = 0;
    uint8_t  live_samples_   = 0;
};
