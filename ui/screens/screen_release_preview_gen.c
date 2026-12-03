/**
 * @file screen_release_preview_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_release_preview_gen.h"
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

lv_obj_t * screen_release_preview_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_release_preview_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * preview_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(preview_ring, "preview_ring");
        lv_obj_set_width(preview_ring, 240);
        lv_obj_set_height(preview_ring, 240);
        lv_obj_set_align(preview_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(preview_ring, false);
        lv_obj_set_style_bg_opa(preview_ring, 0, 0);
        lv_obj_set_style_radius(preview_ring, 32767, 0);
        lv_obj_set_style_pad_all(preview_ring, 0, 0);
        lv_obj_set_style_border_width(preview_ring, 7, 0);
        lv_obj_set_style_border_color(preview_ring, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_0, "RELEASE TO SEND");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_0, -70);
        lv_obj_set_style_text_font(lv_label_0, font_12, 0);
        lv_obj_set_style_text_color(lv_label_0, lv_color_hex(0x7A7A7A), 0);

        lv_obj_t * preview_title = lv_label_create(lv_obj_0);
        lv_obj_set_name(preview_title, "preview_title");
        lv_label_set_text(preview_title, "K5 - Step Over");
        lv_obj_set_align(preview_title, LV_ALIGN_CENTER);
        lv_obj_set_y(preview_title, -34);
        lv_obj_set_width(preview_title, 170);
        lv_obj_set_height(preview_title, 40);
        lv_label_set_long_mode(preview_title, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(preview_title, font_20, 0);
        lv_obj_set_style_text_color(preview_title, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(preview_title, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * preview_action = lv_label_create(lv_obj_0);
        lv_obj_set_name(preview_action, "preview_action");
        lv_label_set_text(preview_action, "F10");
        lv_obj_set_align(preview_action, LV_ALIGN_CENTER);
        lv_obj_set_y(preview_action, 22);
        lv_obj_set_width(preview_action, 170);
        lv_obj_set_height(preview_action, 64);
        lv_label_set_long_mode(preview_action, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(preview_action, font_28, 0);
        lv_obj_set_style_text_color(preview_action, lv_color_hex(0x4C8DFF), 0);
        lv_obj_set_style_text_align(preview_action, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "turn the knob to cancel");
        lv_obj_set_align(lv_label_1, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_1, 78);
        lv_obj_set_width(lv_label_1, 150);
        lv_obj_set_style_text_font(lv_label_1, font_12, 0);
        lv_obj_set_style_text_color(lv_label_1, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(lv_label_1, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

