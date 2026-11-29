/**
 * @file describe.cpp
 * @brief See describe.h.
 */
#include "actions/describe.h"

#include <cstdio>
#include <cstring>

// Short human text of an action ("PRIMARY+SHIFT+P", "click left", "profile next"...), used by the Test
// and Map screens. `p` supplies the string pool for text/profile targets.
void describe_action(const Action& a, const Profile& p, char* buf, size_t cap) {
  if (cap == 0) return;
  switch (a.type) {
    case ActionType::None:
      std::snprintf(buf, cap, "none");
      return;
    case ActionType::Keys: {
      size_t n = 0;
      buf[0] = '\0';
      // Append with a '+' separator; snprintf's size argument is clamped so it can never overrun buf.
      auto add = [&](const char* s) {
        n += static_cast<size_t>(std::snprintf(buf + n, n < cap ? cap - n : 0, "%s%s", n ? "+" : "", s));
      };
      if (a.mods & hidkeys::kModPrimary) add("PRIMARY");
      if (a.mods & hidkeys::kModCtrl) add("CTRL");
      if (a.mods & hidkeys::kModShift) add("SHIFT");
      if (a.mods & hidkeys::kModAlt) add("ALT");
      if (a.mods & hidkeys::kModGui) add("GUI");
      for (uint8_t i = 0; i < a.nkeys; ++i) {
        char name[16];
        hidkeys::key_name(a.keys[i], name, sizeof(name));
        add(name);
      }
      return;
    }
    case ActionType::Text:
      std::snprintf(buf, cap, "text");
      return;
    case ActionType::Seq:
      std::snprintf(buf, cap, "seq (%u)", a.len);
      return;
    case ActionType::Media:
      std::snprintf(buf, cap, "%s", hidkeys::media_name(a.code));
      return;
    case ActionType::Mouse:
      if (a.sub == static_cast<uint8_t>(MouseKind::Click)) {
        std::snprintf(buf, cap, "click %s", a.code == kMouseLeft ? "left" : a.code == kMouseRight ? "right" : "middle");
      } else {
        std::snprintf(buf, cap, "%s %d", a.sub == static_cast<uint8_t>(MouseKind::Scroll) ? "scroll" : "hscroll", a.amount);
      }
      return;
    case ActionType::Profile:
      if (a.sub == static_cast<uint8_t>(ProfileTarget::Next)) std::snprintf(buf, cap, "profile next");
      else if (a.sub == static_cast<uint8_t>(ProfileTarget::Prev)) std::snprintf(buf, cap, "profile prev");
      else std::snprintf(buf, cap, "profile %.*s", static_cast<int>(a.len), p.pool + a.off);
      return;
    case ActionType::Delay:
      std::snprintf(buf, cap, "delay %d", a.amount);
      return;
  }
}
