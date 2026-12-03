/**
 * @file screen_settings_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_settings_gen.h"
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

lv_obj_t * screen_settings_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_settings_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * settings_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(settings_ring, "settings_ring");
        lv_obj_set_width(settings_ring, 240);
        lv_obj_set_height(settings_ring, 240);
        lv_obj_set_align(settings_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(settings_ring, false);
        lv_obj_set_style_bg_opa(settings_ring, 0, 0);
        lv_obj_set_style_radius(settings_ring, 32767, 0);
        lv_obj_set_style_pad_all(settings_ring, 0, 0);
        lv_obj_set_style_border_width(settings_ring, 7, 0);
        lv_obj_set_style_border_color(settings_ring, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * settings_row_0 = lv_label_create(lv_obj_0);
        lv_obj_set_name(settings_row_0, "settings_row_0");
        lv_label_set_text(settings_row_0, "Brightness  80%");
        lv_obj_set_align(settings_row_0, LV_ALIGN_CENTER);
        lv_obj_set_y(settings_row_0, -64);
        lv_obj_set_width(settings_row_0, 170);
        lv_obj_set_height(settings_row_0, 24);
        lv_label_set_long_mode(settings_row_0, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(settings_row_0, font_20, 0);
        lv_obj_set_style_text_color(settings_row_0, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(settings_row_0, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * settings_row_1 = lv_label_create(lv_obj_0);
        lv_obj_set_name(settings_row_1, "settings_row_1");
        lv_label_set_text(settings_row_1, "Rotate  0");
        lv_obj_set_align(settings_row_1, LV_ALIGN_CENTER);
        lv_obj_set_y(settings_row_1, -32);
        lv_obj_set_width(settings_row_1, 170);
        lv_obj_set_height(settings_row_1, 24);
        lv_label_set_long_mode(settings_row_1, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(settings_row_1, font_20, 0);
        lv_obj_set_style_text_color(settings_row_1, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(settings_row_1, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * settings_row_2 = lv_label_create(lv_obj_0);
        lv_obj_set_name(settings_row_2, "settings_row_2");
        lv_label_set_text(settings_row_2, "Home  full");
        lv_obj_set_align(settings_row_2, LV_ALIGN_CENTER);
        lv_obj_set_y(settings_row_2, 0);
        lv_obj_set_width(settings_row_2, 170);
        lv_obj_set_height(settings_row_2, 24);
        lv_label_set_long_mode(settings_row_2, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(settings_row_2, font_20, 0);
        lv_obj_set_style_text_color(settings_row_2, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(settings_row_2, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * settings_row_3 = lv_label_create(lv_obj_0);
        lv_obj_set_name(settings_row_3, "settings_row_3");
        lv_label_set_text(settings_row_3, "Timeout  30 s");
        lv_obj_set_align(settings_row_3, LV_ALIGN_CENTER);
        lv_obj_set_y(settings_row_3, 32);
        lv_obj_set_width(settings_row_3, 170);
        lv_obj_set_height(settings_row_3, 24);
        lv_label_set_long_mode(settings_row_3, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(settings_row_3, font_20, 0);
        lv_obj_set_style_text_color(settings_row_3, lv_color_hex(0x4C8DFF), 0);
        lv_obj_set_style_text_align(settings_row_3, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * settings_row_4 = lv_label_create(lv_obj_0);
        lv_obj_set_name(settings_row_4, "settings_row_4");
        lv_label_set_text(settings_row_4, "Standby  logo");
        lv_obj_set_align(settings_row_4, LV_ALIGN_CENTER);
        lv_obj_set_y(settings_row_4, 64);
        lv_obj_set_width(settings_row_4, 170);
        lv_obj_set_height(settings_row_4, 24);
        lv_label_set_long_mode(settings_row_4, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(settings_row_4, font_20, 0);
        lv_obj_set_style_text_color(settings_row_4, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(settings_row_4, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

