/**
 * @file screen_home_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_home_gen.h"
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

lv_obj_t * screen_home_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_home_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * home_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(home_ring, "home_ring");
        lv_obj_set_width(home_ring, 240);
        lv_obj_set_height(home_ring, 240);
        lv_obj_set_align(home_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(home_ring, false);
        lv_obj_set_style_bg_opa(home_ring, 0, 0);
        lv_obj_set_style_radius(home_ring, 32767, 0);
        lv_obj_set_style_pad_all(home_ring, 0, 0);
        lv_obj_set_style_border_width(home_ring, 7, 0);
        lv_obj_set_style_border_color(home_ring, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * home_dots = lv_obj_create(lv_obj_0);
        lv_obj_set_name(home_dots, "home_dots");
        lv_obj_set_width(home_dots, 140);
        lv_obj_set_height(home_dots, 12);
        lv_obj_set_align(home_dots, LV_ALIGN_CENTER);
        lv_obj_set_y(home_dots, -82);
        lv_obj_set_scrollable(home_dots, false);
        lv_obj_set_style_bg_opa(home_dots, 0, 0);
        lv_obj_set_style_border_width(home_dots, 0, 0);
        lv_obj_set_style_pad_all(home_dots, 0, 0);

        lv_obj_t * icon_slot = lv_obj_create(lv_obj_0);
        lv_obj_set_name(icon_slot, "icon_slot");
        lv_obj_set_width(icon_slot, 40);
        lv_obj_set_height(icon_slot, 40);
        lv_obj_set_align(icon_slot, LV_ALIGN_CENTER);
        lv_obj_set_y(icon_slot, -28);
        lv_obj_set_scrollable(icon_slot, false);
        lv_obj_set_style_bg_opa(icon_slot, 0, 0);
        lv_obj_set_style_border_width(icon_slot, 0, 0);
        lv_obj_set_style_pad_all(icon_slot, 0, 0);

        lv_obj_t * home_name = lv_label_create(lv_obj_0);
        lv_obj_set_name(home_name, "home_name");
        lv_label_set_text(home_name, "Debug");
        lv_obj_set_align(home_name, LV_ALIGN_CENTER);
        lv_obj_set_y(home_name, 24);
        lv_obj_set_width(home_name, 170);
        lv_obj_set_height(home_name, 50);
        lv_label_set_long_mode(home_name, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(home_name, font_28, 0);
        lv_obj_set_style_text_color(home_name, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(home_name, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * home_enc_label = lv_label_create(lv_obj_0);
        lv_obj_set_name(home_enc_label, "home_enc_label");
        lv_label_set_text(home_enc_label, "Volume");
        lv_obj_set_align(home_enc_label, LV_ALIGN_CENTER);
        lv_obj_set_y(home_enc_label, 62);
        lv_obj_set_width(home_enc_label, 150);
        lv_label_set_long_mode(home_enc_label, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(home_enc_label, font_14, 0);
        lv_obj_set_style_text_color(home_enc_label, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(home_enc_label, LV_TEXT_ALIGN_CENTER, 0);

        home_overlay_create(lv_obj_0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

