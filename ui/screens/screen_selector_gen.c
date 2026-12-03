/**
 * @file screen_selector_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_selector_gen.h"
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

lv_obj_t * screen_selector_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_selector_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        ring_create(lv_obj_0, lv_color_hex(0x4C8DFF));

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_0, "A");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_0, 0);
        lv_obj_set_y(lv_label_0, -90);
        lv_obj_set_style_text_font(lv_label_0, font_28, 0);
        lv_obj_set_style_text_color(lv_label_0, lv_color_hex(0xFFFFFF), 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "B");
        lv_obj_set_align(lv_label_1, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_1, 78);
        lv_obj_set_y(lv_label_1, -45);
        lv_obj_set_style_text_font(lv_label_1, font_20, 0);
        lv_obj_set_style_text_color(lv_label_1, lv_color_hex(0xF2A93B), 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "C");
        lv_obj_set_align(lv_label_2, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_2, 78);
        lv_obj_set_y(lv_label_2, 45);
        lv_obj_set_style_text_font(lv_label_2, font_20, 0);
        lv_obj_set_style_text_color(lv_label_2, lv_color_hex(0x2EB67D), 0);

        lv_obj_t * lv_label_3 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_3, "D");
        lv_obj_set_align(lv_label_3, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_3, 0);
        lv_obj_set_y(lv_label_3, 90);
        lv_obj_set_style_text_font(lv_label_3, font_20, 0);
        lv_obj_set_style_text_color(lv_label_3, lv_color_hex(0xE5484D), 0);

        lv_obj_t * lv_label_4 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_4, "E");
        lv_obj_set_align(lv_label_4, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_4, -78);
        lv_obj_set_y(lv_label_4, 45);
        lv_obj_set_style_text_font(lv_label_4, font_20, 0);
        lv_obj_set_style_text_color(lv_label_4, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * lv_label_5 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_5, "F");
        lv_obj_set_align(lv_label_5, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_5, -78);
        lv_obj_set_y(lv_label_5, -45);
        lv_obj_set_style_text_font(lv_label_5, font_20, 0);
        lv_obj_set_style_text_color(lv_label_5, lv_color_hex(0x7A7A7A), 0);

        lv_obj_t * lv_label_6 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_6, "K");
        lv_obj_set_align(lv_label_6, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_6, -14);
        lv_obj_set_style_text_font(lv_label_6, font_40, 0);
        lv_obj_set_style_text_color(lv_label_6, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * lv_label_7 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_7, "Debug");
        lv_obj_set_align(lv_label_7, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_7, 34);
        lv_obj_set_width(lv_label_7, 130);
        lv_label_set_long_mode(lv_label_7, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(lv_label_7, font_20, 0);
        lv_obj_set_style_text_color(lv_label_7, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(lv_label_7, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

