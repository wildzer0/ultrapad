/**
 * @file screens.h
 * @brief Draws a UiSnapshot with LVGL (LCD core only).
 *
 * WHERE TO TOUCH (the "how do I change the look" cheat sheet):
 *  - Layout, colours, fonts, sizes of every screen -> the LVGL Pro project in ui/ (see ui/README.md); the editor
 *                                                     writes the *_gen.c files there, never edit them by hand
 *  - What goes into the named widgets of a screen  -> create_*_screen() in screens.cpp
 *  - A new screen                                  -> Screen enum (app/ui_snapshot.h), the XML in ui/, a
 *                                                     create_*_screen() and a case in create_designed_screen(),
 *                                                     App::dispatch_* (ui/README.md has the whole list)
 *  - Which glyph an icon uses                      -> icons.cpp
 * The UI is "immediate": whenever the snapshot changes, the active screen is rebuilt from it. There is no state
 * in LVGL objects to keep in sync.
 */
#pragma once

#include "app/ui_snapshot.h"

class Ui {
public:
    /** Create the root object. Call after lv_init() and display creation. */
    void init();

    /**
   * Draw `s` if it differs from what is on screen. Call every ~30 ms.
   * @param now_ms  monotonic time, used to expire the toast
   */
    void update(const UiSnapshot& snapshot, uint32_t now_ms);

private:
    void              render(const UiSnapshot& snapshot);
    UiSnapshot        shown_;      ///< what is on screen (power normalised: only Off/Active matter)
    UiSnapshot        candidate_;  ///< scratch for the comparison, kept here to spare the small core-1 stack
    bool              have_shown_     = false;
    uint32_t          toast_until_    = 0;
    bool              toast_visible_  = false;
    uint32_t          last_toast_seq_ = 0;
    struct _lv_obj_t* root_           = nullptr;
    struct _lv_obj_t* designed_       = nullptr;  ///< the screen made by the LVGL Pro code, while one is shown
};
