/**
 * @file cdc_link.cpp
 * @brief See cdc_link.h.
 */
#include "hid/cdc_link.h"

#include <cstring>

#include "pico/bootrom.h"
#include "tusb.h"

namespace {
CdcLink* g_link = nullptr;
bool reached(uint32_t now, uint32_t t) { return static_cast<int32_t>(now - t) >= 0; }
}  // namespace

extern "C" {
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
  (void)itf; (void)rts;
  if (g_link) g_link->on_line_state(dtr);
}
void tud_cdc_line_coding_cb(uint8_t itf, const cdc_line_coding_t* coding) {
  (void)itf;
  if (g_link) g_link->on_line_coding(coding->bit_rate);
}
}

void CdcLink::begin() { g_link = this; }

void CdcLink::on_line_state(bool dtr) { app_.set_host_connected(dtr); }

void CdcLink::on_line_coding(uint32_t baud) {
  if (baud == 1200) reset_requested_ = true;  // handled in task()
}

void CdcLink::start_tx(const char* data, size_t len) {
  std::memcpy(tx_, data, len);
  tx_[len] = '\n';
  tx_len_ = len + 1;
  tx_pos_ = 0;
}

void CdcLink::flush_tx() {
  while (tx_pos_ < tx_len_) {
    const uint32_t room = tud_cdc_write_available();
    if (room == 0) break;
    const size_t chunk = tx_len_ - tx_pos_ < room ? tx_len_ - tx_pos_ : room;
    tx_pos_ += tud_cdc_write(tx_ + tx_pos_, static_cast<uint32_t>(chunk));
  }
  tud_cdc_write_flush();
}

void CdcLink::task(uint32_t now_ms) {
  // 1200 baud touch or `bootloader` command: reboot into the UF2 bootloader.
  if (reset_requested_) reset_usb_boot(0, 0);  // never returns
  if (app_.bootloader_requested() && tx_pos_ >= tx_len_) {
    if (!reset_armed_) {
      reset_armed_ = true;
      reset_at_ = now_ms + 100;  // let the host read the reply first
    } else if (reached(now_ms, reset_at_)) {
      reset_usb_boot(0, 0);  // never returns
    }
  }

  if (!tud_cdc_connected()) {
    rx_len_ = 0;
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
    char c;
    if (tud_cdc_read(&c, 1) != 1) break;
    if (c == '\n' || c == '\r') {
      if (rx_overflow_) {
        static const char kErr[] = R"({"ok":false,"error":"line_too_long","msg":"request larger than 4608 bytes"})";
        start_tx(kErr, sizeof(kErr) - 1);
      } else if (rx_len_ > 0) {
        static char out[kMaxLineLen + 1];
        const size_t n = app_.protocol().handle_line(rx_, rx_len_, out, sizeof(out));
        start_tx(out, n);
      }
      const bool respond = rx_overflow_ || rx_len_ > 0;
      rx_len_ = 0;
      rx_overflow_ = false;
      if (respond) {
        flush_tx();
        return;
      }
    } else if (rx_len_ < kMaxLineLen) {
      rx_[rx_len_++] = c;
    } else {
      rx_overflow_ = true;
    }
  }

  // Events (only while idle, so they never interleave with a response).
  HostEvent ev;
  if (app_.pop_event(&ev)) {
    char line[160];
    const size_t n = format_event(ev, line, sizeof(line));
    if (n > 0) {
      start_tx(line, n);
      flush_tx();
    }
  }
}
