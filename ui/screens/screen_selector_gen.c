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

        lv_obj_t * selector_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(selector_ring, "selector_ring");
        lv_obj_set_width(selector_ring, 240);
        lv_obj_set_height(selector_ring, 240);
        lv_obj_set_align(selector_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(selector_ring, false);
        lv_obj_set_style_bg_opa(selector_ring, 0, 0);
        lv_obj_set_style_radius(selector_ring, 32767, 0);
        lv_obj_set_style_pad_all(selector_ring, 0, 0);
        lv_obj_set_style_border_width(selector_ring, 7, 0);
        lv_obj_set_style_border_color(selector_ring, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * selector_orbit = lv_obj_create(lv_obj_0);
        lv_obj_set_name(selector_orbit, "selector_orbit");
        lv_obj_set_width(selector_orbit, 240);
        lv_obj_set_height(selector_orbit, 240);
        lv_obj_set_align(selector_orbit, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(selector_orbit, false);
        lv_obj_set_style_bg_opa(selector_orbit, 0, 0);
        lv_obj_set_style_border_width(selector_orbit, 0, 0);
        lv_obj_set_style_pad_all(selector_orbit, 0, 0);

        lv_obj_t * icon_slot = lv_obj_create(lv_obj_0);
        lv_obj_set_name(icon_slot, "icon_slot");
        lv_obj_set_width(icon_slot, 40);
        lv_obj_set_height(icon_slot, 40);
        lv_obj_set_align(icon_slot, LV_ALIGN_CENTER);
        lv_obj_set_y(icon_slot, -14);
        lv_obj_set_scrollable(icon_slot, false);
        lv_obj_set_style_bg_opa(icon_slot, 0, 0);
        lv_obj_set_style_border_width(icon_slot, 0, 0);
        lv_obj_set_style_pad_all(icon_slot, 0, 0);

        lv_obj_t * selector_name = lv_label_create(lv_obj_0);
        lv_obj_set_name(selector_name, "selector_name");
        lv_label_set_text(selector_name, "Debug");
        lv_obj_set_align(selector_name, LV_ALIGN_CENTER);
        lv_obj_set_y(selector_name, 34);
        lv_obj_set_width(selector_name, 130);
        lv_obj_set_height(selector_name, 40);
        lv_label_set_long_mode(selector_name, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(selector_name, font_20, 0);
        lv_obj_set_style_text_color(selector_name, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(selector_name, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * selector_hint = lv_label_create(lv_obj_0);
        lv_obj_set_name(selector_hint, "selector_hint");
        lv_label_set_text(selector_hint, "click: select   hold: back");
        lv_obj_set_align(selector_hint, LV_ALIGN_CENTER);
        lv_obj_set_y(selector_hint, 13);
        lv_obj_set_width(selector_hint, 150);
        lv_label_set_long_mode(selector_hint, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(selector_hint, font_10, 0);
        lv_obj_set_style_text_color(selector_hint, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(selector_hint, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

