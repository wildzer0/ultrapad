/**
 * @file events.cpp
 * @brief See events.h.
 */
#include "protocol/events.h"

#include "protocol/json_writer.h"

// One event as a JSON line (see SPEC.md 7: key, enc, enc_btn, profile). Keys are numbered from 1 for
// people. Returns 0 if it did not fit (the event is then dropped).
size_t format_event(const HostEvent& host_event, char* out, size_t cap) {
    JsonWriter writer(out, cap);
    switch (host_event.kind) {
        case HostEvent::Kind::Key:
            writer.raw("{\"evt\":\"key\",\"k\":");
            writer.num(host_event.index + 1);
            writer.raw(",\"state\":");
            writer.str(host_event.down ? "down" : "up");
            writer.raw("}");
            break;
        case HostEvent::Kind::Encoder:
            writer.raw("{\"evt\":\"enc\",\"dir\":");
            writer.num(host_event.dir);
            writer.raw("}");
            break;
        case HostEvent::Kind::EncoderButton:
            writer.raw("{\"evt\":\"enc_btn\",\"state\":");
            writer.str(host_event.down ? "down" : "up");
            writer.raw("}");
            break;
        case HostEvent::Kind::ProfileChanged:
            writer.raw("{\"evt\":\"profile\",\"id\":");
            writer.str(host_event.id);
            writer.raw("}");
            break;
    }
    return writer.overflow() ? 0 : writer.size();
}
