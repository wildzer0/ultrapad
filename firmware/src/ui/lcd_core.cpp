/**
 * @file lcd_core.cpp
 * @brief Placeholder LCD core (replaced by the LVGL implementation below in this commit series).
 */
#include "ui/lcd_core.h"

#include "app/app.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

void lcd_core_run(App* app) {
  multicore_lockout_victim_init();  // lets core 0 pause this core during flash writes
  UiSnapshot s;
  for (;;) {
    app->read_snapshot(&s);
    sleep_ms(30);
  }
}
