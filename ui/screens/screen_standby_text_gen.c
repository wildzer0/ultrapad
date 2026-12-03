/**
 * @file screen_standby_text_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_standby_text_gen.h"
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

lv_obj_t * screen_standby_text_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_standby_text_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * standby_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_ring, "standby_ring");
        lv_obj_set_width(standby_ring, 240);
        lv_obj_set_height(standby_ring, 240);
        lv_obj_set_align(standby_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(standby_ring, false);
        lv_obj_set_style_bg_opa(standby_ring, 0, 0);
        lv_obj_set_style_radius(standby_ring, 32767, 0);
        lv_obj_set_style_pad_all(standby_ring, 0, 0);
        lv_obj_set_style_border_width(standby_ring, 2, 0);
        lv_obj_set_style_border_color(standby_ring, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_text = lv_label_create(lv_obj_0);
        lv_obj_set_name(standby_text, "standby_text");
        lv_label_set_text(standby_text, "Hello");
        lv_obj_set_align(standby_text, LV_ALIGN_CENTER);
        lv_obj_set_width(standby_text, 170);
        lv_obj_set_height(standby_text, 90);
        lv_label_set_long_mode(standby_text, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(standby_text, font_28, 0);
        lv_obj_set_style_text_color(standby_text, lv_color_hex(0x14263F), 0);
        lv_obj_set_style_text_align(standby_text, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

