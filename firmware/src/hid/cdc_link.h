/**
 * @file cdc_link.h
 * @brief USB serial (CDC) transport for the protocol: line framing, back-pressure, events.
 *
 * Also implements two bootloader entries that must work even without the web app:
 *  - opening the port at 1200 baud (standard "touch" used by picotool and IDEs);
 *  - the `bootloader` command (App::bootloader_requested) after its reply is flushed.
 * Core 0 only.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "app/app.h"

class CdcLink {
public:
    explicit CdcLink(App& app) : app_(app) {}

    /** Register callbacks. Call once after tusb_init(). */
    void begin();

    /** Run the transport. Call every main-loop iteration. */
    void task(uint32_t now_ms);

    // Used by the TinyUSB callbacks in cdc_link.cpp
    void on_line_state(bool dtr);
    void on_line_coding(uint32_t baud);

private:
    void start_tx(const char* data, size_t len);
    void flush_tx();

    App&   app_;
    char   rx_[kMaxLineLen + 1];
    size_t rx_len_      = 0;
    bool   rx_overflow_ = false;

    char   tx_[kMaxLineLen + 2];
    size_t tx_len_ = 0, tx_pos_ = 0;

    bool     reset_requested_ = false;  // 1200 baud touch
    uint32_t reset_at_        = 0;
    bool     reset_armed_     = false;
};
