/**
 * @file screen_stats_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_stats_gen.h"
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

lv_obj_t * screen_stats_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_stats_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        ring_thin_create(lv_obj_0, lv_color_hex(0x4C8DFF));

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_0, "Usage");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_0, -86);
        lv_obj_set_style_text_font(lv_label_0, font_20, 0);
        lv_obj_set_style_text_color(lv_label_0, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Presses");
        lv_obj_set_align(lv_label_1, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_1, -45);
        lv_obj_set_y(lv_label_1, -48);
        lv_obj_set_style_text_font(lv_label_1, font_14, 0);
        lv_obj_set_style_text_color(lv_label_1, lv_color_hex(0x7A7A7A), 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "1234");
        lv_obj_set_align(lv_label_2, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_2, 55);
        lv_obj_set_y(lv_label_2, -48);
        lv_obj_set_style_text_font(lv_label_2, font_14, 0);
        lv_obj_set_style_text_color(lv_label_2, lv_color_hex(0xFFFFFF), 0);

        lv_obj_t * lv_label_3 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_3, "Today");
        lv_obj_set_align(lv_label_3, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_3, -45);
        lv_obj_set_y(lv_label_3, -20);
        lv_obj_set_style_text_font(lv_label_3, font_14, 0);
        lv_obj_set_style_text_color(lv_label_3, lv_color_hex(0x7A7A7A), 0);

        lv_obj_t * lv_label_4 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_4, "87");
        lv_obj_set_align(lv_label_4, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_4, 55);
        lv_obj_set_y(lv_label_4, -20);
        lv_obj_set_style_text_font(lv_label_4, font_14, 0);
        lv_obj_set_style_text_color(lv_label_4, lv_color_hex(0xFFFFFF), 0);

        lv_obj_t * lv_obj_1 = lv_obj_create(lv_obj_0);
        lv_obj_set_width(lv_obj_1, 7);
        lv_obj_set_height(lv_obj_1, 7);
        lv_obj_set_align(lv_obj_1, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_obj_1, -14);
        lv_obj_set_y(lv_obj_1, 96);
        lv_obj_set_style_radius(lv_obj_1, 32767, 0);
        lv_obj_set_style_bg_color(lv_obj_1, lv_color_hex(0x1C1C1C), 0);
        lv_obj_set_style_bg_opa(lv_obj_1, 255, 0);
        lv_obj_set_style_border_width(lv_obj_1, 0, 0);

        lv_obj_t * lv_obj_2 = lv_obj_create(lv_obj_0);
        lv_obj_set_width(lv_obj_2, 7);
        lv_obj_set_height(lv_obj_2, 7);
        lv_obj_set_align(lv_obj_2, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_obj_2, 0);
        lv_obj_set_y(lv_obj_2, 96);
        lv_obj_set_style_radius(lv_obj_2, 32767, 0);
        lv_obj_set_style_bg_color(lv_obj_2, lv_color_hex(0x4C8DFF), 0);
        lv_obj_set_style_bg_opa(lv_obj_2, 255, 0);
        lv_obj_set_style_border_width(lv_obj_2, 0, 0);

        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_0);
        lv_obj_set_width(lv_obj_3, 7);
        lv_obj_set_height(lv_obj_3, 7);
        lv_obj_set_align(lv_obj_3, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_obj_3, 14);
        lv_obj_set_y(lv_obj_3, 96);
        lv_obj_set_style_radius(lv_obj_3, 32767, 0);
        lv_obj_set_style_bg_color(lv_obj_3, lv_color_hex(0x1C1C1C), 0);
        lv_obj_set_style_bg_opa(lv_obj_3, 255, 0);
        lv_obj_set_style_border_width(lv_obj_3, 0, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

