/**
 * @file cdc_link.cpp
 * @brief See cdc_link.h.
 */
#include "hid/cdc_link.h"

#include <cstring>

#include "pico/bootrom.h"
#include "tusb.h"

namespace {
// TinyUSB calls plain C callbacks, so the one CdcLink is reachable through this pointer.
CdcLink* g_link = nullptr;
bool     reached(uint32_t now, uint32_t deadline_ms) {
    return static_cast<int32_t>(now - deadline_ms) >= 0;
}
}  // namespace

extern "C" {
// DTR = a program has opened the port: that is when the pad starts sending events (web app 'connected').
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
    (void)itf;
    (void)rts;
    if (g_link) g_link->on_line_state(dtr);
}
// Opening the port at 1200 baud is the standard 'reboot into bootloader' touch (picotool, Arduino IDE...).
void tud_cdc_line_coding_cb(uint8_t itf, const cdc_line_coding_t* coding) {
    (void)itf;
    if (g_link) g_link->on_line_coding(coding->bit_rate);
}
}

void CdcLink::begin() {
    g_link = this;
}

void CdcLink::on_line_state(bool dtr) {
    app_.set_host_connected(dtr);
}

// Only sets a flag: the reboot itself happens in task(), not inside the USB callback.
void CdcLink::on_line_coding(uint32_t baud) {
    if (baud == 1200) reset_requested_ = true;  // handled in task()
}

// Queue one reply/event line (newline added) in the single TX buffer.
void CdcLink::start_tx(const char* data, size_t len) {
    std::memcpy(tx_, data, len);
    tx_[len] = '\n';
    tx_len_  = len + 1;
    tx_pos_  = 0;
}

// Push as much of the TX line as the USB buffer accepts; the rest goes out on the next calls (no blocking).
void CdcLink::flush_tx() {
    while (tx_pos_ < tx_len_) {
        const uint32_t room = tud_cdc_write_available();
        if (room == 0) break;
        const size_t chunk = tx_len_ - tx_pos_ < room ? tx_len_ - tx_pos_ : room;
        tx_pos_ += tud_cdc_write(tx_ + tx_pos_, static_cast<uint32_t>(chunk));
    }
    tud_cdc_write_flush();
}

// Called every main-loop iteration; never blocks. One request at a time, in this order:
// reboot requests, disconnected -> reset, finish the pending TX, read a line and answer it,
// then (only when idle) at most one event, so events never interleave with a reply.
void CdcLink::task(uint32_t now_ms) {
    // 1200 baud touch or `bootloader` command: reboot into the UF2 bootloader.
    if (reset_requested_) reset_usb_boot(0, 0);  // never returns
    // `bootloader` command: wait for the reply to be fully sent, plus 100 ms for the host to read it, then reboot.
    if (app_.bootloader_requested() && tx_pos_ >= tx_len_) {
        if (!reset_armed_) {
            reset_armed_ = true;
            reset_at_    = now_ms + 100;  // let the host read the reply first
        } else if (reached(now_ms, reset_at_)) {
            reset_usb_boot(0, 0);  // never returns
        }
    }

    if (!tud_cdc_connected()) {
        rx_len_      = 0;
        rx_overflow_ = false;
        tx_len_ = tx_pos_ = 0;
        return;
    }

    if (tx_pos_ < tx_len_) {
        flush_tx();
        return;  // finish sending before handling anything else (back-pressure)
    }

    // One request at a time: read until the first complete line.
    while (tud_cdc_available()) {
        char received_char;
        if (tud_cdc_read(&received_char, 1) != 1) break;
        if (received_char == '\n' || received_char == '\r') {
            if (rx_overflow_) {
                // A line longer than the buffer is dropped whole and answered with an error: never half-parsed.
                static const char kErr[] =
                    R"({"ok":false,"error":"line_too_long","msg":"request larger than 4608 bytes"})";
                start_tx(kErr, sizeof(kErr) - 1);
            } else if (rx_len_ > 0) {
                static char  out[kMaxLineLen + 1];
                const size_t response_length = app_.protocol().handle_line(rx_, rx_len_, out, sizeof(out));
                start_tx(out, response_length);
            }
            const bool respond = rx_overflow_ || rx_len_ > 0;
            rx_len_            = 0;
            rx_overflow_       = false;
            if (respond) {
                flush_tx();
                return;
            }
        } else if (rx_len_ < kMaxLineLen) {
            rx_[rx_len_++] = received_char;
        } else {
            rx_overflow_ = true;
        }
    }

    // Events (only while idle, so they never interleave with a response).
    HostEvent host_event;
    if (app_.pop_event(&host_event)) {
        char         line[160];
        const size_t line_length = format_event(host_event, line, sizeof(line));
        if (line_length > 0) {
            start_tx(line, line_length);
            flush_tx();
        }
    }
}
