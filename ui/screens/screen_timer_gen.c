/**
 * @file screen_timer_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_timer_gen.h"
#include "../macropad_ui.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/***********************
 *  STATIC VARIABLES
 **********************/

/***********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * screen_timer_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_timer_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        ring_create(lv_obj_0, lv_color_hex(0x1C1C1C));

        timer_arc_create(lv_obj_0, lv_color_hex(0x4C8DFF));

        lv_obj_t * timer_caption = lv_label_create(lv_obj_0);
        lv_obj_set_name(timer_caption, "timer_caption");
        lv_label_set_text(timer_caption, "Pomodoro");
        lv_obj_set_align(timer_caption, LV_ALIGN_CENTER);
        lv_obj_set_y(timer_caption, -64);
        lv_obj_set_width(timer_caption, 150);
        lv_label_set_long_mode(timer_caption, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(timer_caption, font_20, 0);
        lv_obj_set_style_text_color(timer_caption, lv_color_hex(0x4C8DFF), 0);
        lv_obj_set_style_text_align(timer_caption, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * timer_time = lv_label_create(lv_obj_0);
        lv_obj_set_name(timer_time, "timer_time");
        lv_label_set_text(timer_time, "25:00");
        lv_obj_set_align(timer_time, LV_ALIGN_CENTER);
        lv_obj_set_y(timer_time, -8);
        lv_obj_set_width(timer_time, 190);
        lv_label_set_long_mode(timer_time, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(timer_time, font_40, 0);
        lv_obj_set_style_text_color(timer_time, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(timer_time, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * timer_hint1 = lv_label_create(lv_obj_0);
        lv_obj_set_name(timer_hint1, "timer_hint1");
        lv_label_set_text(timer_hint1, "click: pause   turn: home");
        lv_obj_set_align(timer_hint1, LV_ALIGN_CENTER);
        lv_obj_set_y(timer_hint1, 54);
        lv_obj_set_width(timer_hint1, 170);
        lv_label_set_long_mode(timer_hint1, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(timer_hint1, font_12, 0);
        lv_obj_set_style_text_color(timer_hint1, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(timer_hint1, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * timer_hint2 = lv_label_create(lv_obj_0);
        lv_obj_set_name(timer_hint2, "timer_hint2");
        lv_label_set_text(timer_hint2, "hold: cancel");
        lv_obj_set_align(timer_hint2, LV_ALIGN_CENTER);
        lv_obj_set_y(timer_hint2, 74);
        lv_obj_set_width(timer_hint2, 170);
        lv_label_set_long_mode(timer_hint2, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(timer_hint2, font_12, 0);
        lv_obj_set_style_text_color(timer_hint2, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(timer_hint2, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

