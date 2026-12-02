/**
 * @file describe.cpp
 * @brief See describe.h.
 */
#include "actions/describe.h"

#include <cstdio>
#include <cstring>

// Short human text of an action ("PRIMARY+SHIFT+P", "click left", "profile next"...), used by the Test
// and Map screens. `p` supplies the string pool for text/profile targets.
void describe_action(const Action& action, const Profile& profile, char* buf, size_t cap) {
    if (cap == 0) return;
    switch (action.type) {
        case ActionType::None: std::snprintf(buf, cap, "none"); return;
        case ActionType::Keys: {
            size_t length = 0;
            buf[0]        = '\0';
            // Append with a '+' separator; snprintf's size argument is clamped so it can never overrun buf.
            auto add = [&](const char* text) {
                length += static_cast<size_t>(
                    std::snprintf(buf + length, length < cap ? cap - length : 0, "%s%s", length ? "+" : "", text));
            };
            if (action.mods & hidkeys::kModPrimary) add("PRIMARY");
            if (action.mods & hidkeys::kModCtrl) add("CTRL");
            if (action.mods & hidkeys::kModShift) add("SHIFT");
            if (action.mods & hidkeys::kModAlt) add("ALT");
            if (action.mods & hidkeys::kModGui) add("GUI");
            for (uint8_t key_index = 0; key_index < action.nkeys; ++key_index) {
                char name[16];
                hidkeys::key_name(action.keys[key_index], name, sizeof(name));
                add(name);
            }
            return;
        }
        case ActionType::Text: std::snprintf(buf, cap, "text"); return;
        case ActionType::Seq:
            if (action.sub == static_cast<uint8_t>(SeqLoop::Toggle))
                std::snprintf(buf, cap, "seq (%u) loop", action.len);
            else if (action.sub == static_cast<uint8_t>(SeqLoop::Held))
                std::snprintf(buf, cap, "seq (%u) held", action.len);
            else if (action.amount > 1)
                std::snprintf(buf, cap, "seq (%u) x%d", action.len, action.amount);
            else
                std::snprintf(buf, cap, "seq (%u)", action.len);
            return;
        case ActionType::Media: std::snprintf(buf, cap, "%s", hidkeys::media_name(action.code)); return;
        case ActionType::Mouse:
            if (action.sub == static_cast<uint8_t>(MouseKind::Click)) {
                std::snprintf(buf, cap, "click %s",
                              action.code == kMouseLeft    ? "left"
                              : action.code == kMouseRight ? "right"
                                                           : "middle");
            } else {
                std::snprintf(buf, cap, "%s %d",
                              action.sub == static_cast<uint8_t>(MouseKind::Scroll) ? "scroll" : "hscroll",
                              action.amount);
            }
            return;
        case ActionType::Profile:
            if (action.sub == static_cast<uint8_t>(ProfileTarget::Next))
                std::snprintf(buf, cap, "profile next");
            else if (action.sub == static_cast<uint8_t>(ProfileTarget::Prev))
                std::snprintf(buf, cap, "profile prev");
            else
                std::snprintf(buf, cap, "profile %.*s", static_cast<int>(action.len), profile.pool + action.off);
            return;
        case ActionType::Delay: std::snprintf(buf, cap, "delay %d", action.amount); return;
        case ActionType::Timer: {
            static const char* const kOps[] = {"timer", "timer start", "timer pause", "timer reset"};
            const char*              name   = kOps[action.sub < 4 ? action.sub : 0];
            if (action.amount == 1)
                std::snprintf(buf, cap, "%s pomodoro", name);
            else if (action.code > 0 && action.code % 60 == 0)
                std::snprintf(buf, cap, "%s %u min", name, action.code / 60);
            else if (action.code > 0)
                std::snprintf(buf, cap, "%s %u s", name, action.code);
            else
                std::snprintf(buf, cap, "%s", name);
            return;
        }
    }
}
