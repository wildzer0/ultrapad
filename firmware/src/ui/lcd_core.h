/**
 * @file lcd_core.h
 * @brief Entry point of the LCD core (core 1): display driver + LVGL + screens.
 */
#pragma once

class App;

/**
 * Runs forever on core 1. Reads UiSnapshot copies from `app` and draws them.
 * Never touches input, USB or flash (see SPEC.md 6.3, "Due core").
 */
void lcd_core_run(App* app);
