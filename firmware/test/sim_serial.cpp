// Host-side simulator of the pad: runs the real App + Protocol on stdin/stdout.
//
// One JSON request per line in, one JSON response per line out (exactly like the CDC port).
// Extra simulator-only commands start with '!':
//   !key <1..9> down|up     simulate a key edge
//   !enc <+1|-1>            simulate an encoder detent
//   !wait <ms>              advance simulated time
// Events produced by the pad ({"evt":...}) are printed as they happen.
//
// Used by tools/test_client_sim.py to test tools/macropad.py without hardware.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include "app/app.h"
#include "mem_storage.h"

struct NullSink : HidSink {
  void keyboard(uint8_t, const uint8_t[6]) override {}
  void consumer(uint16_t) override {}
  void mouse(uint8_t, int8_t, int8_t) override {}
};

static void print_events(App& app) {
  HostEvent e;
  char line[160];
  while (app.pop_event(&e)) {
    if (format_event(e, line, sizeof(line))) std::printf("%s\n", line);
  }
  std::fflush(stdout);
}

int main() {
  static MemStorage fs;
  static NullSink sink;
  static App app(fs, sink);
  uint32_t t = 1000;
  app.init(t);
  app.set_host_connected(true);

  std::string line;
  static char out[kMaxLineLen + 1];
  while (std::getline(std::cin, line)) {
    if (line.empty()) continue;
    if (line[0] == '!') {
      char cmd[16] = {};
      int a = 0;
      char b[8] = {};
      std::sscanf(line.c_str(), "!%15s %d %7s", cmd, &a, b);
      if (!std::strcmp(cmd, "key")) app.on_key(static_cast<uint8_t>(a - 1), !std::strcmp(b, "down"), t);
      else if (!std::strcmp(cmd, "enc")) app.on_encoder_rotate(static_cast<int8_t>(a), t);
      else if (!std::strcmp(cmd, "wait")) {
        for (int i = 0; i < a; ++i) app.tick(++t);
      }
      print_events(app);
      continue;
    }
    const size_t n = app.protocol().handle_line(line.data(), line.size(), out, sizeof(out));
    std::printf("%.*s\n", static_cast<int>(n), out);
    std::fflush(stdout);
    for (int i = 0; i < 5; ++i) app.tick(++t);
    print_events(app);
    if (app.bootloader_requested()) {
      std::printf("{\"sim\":\"bootloader\"}\n");
      std::fflush(stdout);
      return 0;
    }
  }
  return 0;
}
