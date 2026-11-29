/**
 * @file events.cpp
 * @brief See events.h.
 */
#include "protocol/events.h"

#include "protocol/json_writer.h"

// One event as a JSON line (see SPEC.md 7: key, enc, enc_btn, profile). Keys are numbered from 1 for
// people. Returns 0 if it did not fit (the event is then dropped).
size_t format_event(const HostEvent& e, char* out, size_t cap) {
  JsonWriter w(out, cap);
  switch (e.kind) {
    case HostEvent::Kind::Key:
      w.raw("{\"evt\":\"key\",\"k\":");
      w.num(e.index + 1);
      w.raw(",\"state\":");
      w.str(e.down ? "down" : "up");
      w.raw("}");
      break;
    case HostEvent::Kind::Encoder:
      w.raw("{\"evt\":\"enc\",\"dir\":");
      w.num(e.dir);
      w.raw("}");
      break;
    case HostEvent::Kind::EncoderButton:
      w.raw("{\"evt\":\"enc_btn\",\"state\":");
      w.str(e.down ? "down" : "up");
      w.raw("}");
      break;
    case HostEvent::Kind::ProfileChanged:
      w.raw("{\"evt\":\"profile\",\"id\":");
      w.str(e.id);
      w.raw("}");
      break;
  }
  return w.overflow() ? 0 : w.size();
}
