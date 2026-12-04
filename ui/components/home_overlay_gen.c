/**
 * @file home_overlay_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "home_overlay_gen.h"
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

lv_obj_t * home_overlay_create(lv_obj_t * parent)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(parent);
        lv_obj_set_name_static(lv_obj_0, "home_overlay_#");
        lv_obj_set_width(lv_obj_0, 240);
        lv_obj_set_height(lv_obj_0, 240);
        lv_obj_set_align(lv_obj_0, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_bg_opa(lv_obj_0, 0, 0);
        lv_obj_set_style_border_width(lv_obj_0, 0, 0);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * home_dot = lv_obj_create(lv_obj_0);
        lv_obj_set_name(home_dot, "home_dot");
        lv_obj_set_width(home_dot, 8);
        lv_obj_set_height(home_dot, 8);
        lv_obj_set_align(home_dot, LV_ALIGN_CENTER);
        lv_obj_set_y(home_dot, -104);
        lv_obj_set_scrollable(home_dot, false);
        lv_obj_set_style_radius(home_dot, 32767, 0);
        lv_obj_set_style_border_width(home_dot, 0, 0);
        lv_obj_set_style_bg_opa(home_dot, 255, 0);
        lv_obj_set_style_bg_color(home_dot, lv_color_hex(0x2EB67D), 0);

        lv_obj_t * home_test = lv_label_create(lv_obj_0);
        lv_obj_set_name(home_test, "home_test");
        lv_label_set_text(home_test, "TEST");
        lv_obj_set_align(home_test, LV_ALIGN_CENTER);
        lv_obj_set_y(home_test, -62);
        lv_obj_set_style_text_font(home_test, font_14, 0);
        lv_obj_set_style_text_color(home_test, lv_color_hex(0xF2A93B), 0);

        timer_arc_create(lv_obj_0, lv_color_hex(0x4C8DFF));

        lv_obj_t * home_timer_time = lv_label_create(lv_obj_0);
        lv_obj_set_name(home_timer_time, "home_timer_time");
        lv_label_set_text(home_timer_time, "12:34");
        lv_obj_set_align(home_timer_time, LV_ALIGN_CENTER);
        lv_obj_set_y(home_timer_time, 90);
        lv_obj_set_style_text_font(home_timer_time, font_20, 0);
        lv_obj_set_style_text_color(home_timer_time, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * home_toast = lv_obj_create(lv_obj_0);
        lv_obj_set_name(home_toast, "home_toast");
        lv_obj_set_width(home_toast, 144);
        lv_obj_set_height(home_toast, 32);
        lv_obj_set_align(home_toast, LV_ALIGN_CENTER);
        lv_obj_set_y(home_toast, 76);
        lv_obj_set_scrollable(home_toast, false);
        lv_obj_set_style_radius(home_toast, 16, 0);
        lv_obj_set_style_border_width(home_toast, 0, 0);
        lv_obj_set_style_pad_all(home_toast, 0, 0);
        lv_obj_set_style_bg_opa(home_toast, 255, 0);
        lv_obj_set_style_bg_color(home_toast, lv_color_hex(0x4C8DFF), 0);
        lv_obj_t * home_toast_text = lv_label_create(home_toast);
        lv_obj_set_name(home_toast_text, "home_toast_text");
        lv_label_set_text(home_toast_text, "Volume");
        lv_obj_set_align(home_toast_text, LV_ALIGN_CENTER);
        lv_obj_set_width(home_toast_text, 132);
        lv_obj_set_height(home_toast_text, 28);
        lv_label_set_long_mode(home_toast_text, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(home_toast_text, font_20, 0);
        lv_obj_set_style_text_color(home_toast_text, lv_color_hex(0x000000), 0);
        lv_obj_set_style_text_align(home_toast_text, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

