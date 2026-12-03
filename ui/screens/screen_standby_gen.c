/**
 * @file screen_standby_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_standby_gen.h"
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

lv_obj_t * screen_standby_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_standby_#");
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

        lv_obj_t * standby_key_0 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_0, "standby_key_0");
        lv_obj_set_width(standby_key_0, 20);
        lv_obj_set_height(standby_key_0, 20);
        lv_obj_set_align(standby_key_0, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_0, -28);
        lv_obj_set_y(standby_key_0, -38);
        lv_obj_set_scrollable(standby_key_0, false);
        lv_obj_set_style_radius(standby_key_0, 5, 0);
        lv_obj_set_style_border_width(standby_key_0, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_0, 255, 0);
        lv_obj_set_style_bg_color(standby_key_0, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_key_1 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_1, "standby_key_1");
        lv_obj_set_width(standby_key_1, 20);
        lv_obj_set_height(standby_key_1, 20);
        lv_obj_set_align(standby_key_1, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_1, 0);
        lv_obj_set_y(standby_key_1, -38);
        lv_obj_set_scrollable(standby_key_1, false);
        lv_obj_set_style_radius(standby_key_1, 5, 0);
        lv_obj_set_style_border_width(standby_key_1, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_1, 255, 0);
        lv_obj_set_style_bg_color(standby_key_1, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_key_2 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_2, "standby_key_2");
        lv_obj_set_width(standby_key_2, 20);
        lv_obj_set_height(standby_key_2, 20);
        lv_obj_set_align(standby_key_2, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_2, 28);
        lv_obj_set_y(standby_key_2, -38);
        lv_obj_set_scrollable(standby_key_2, false);
        lv_obj_set_style_radius(standby_key_2, 5, 0);
        lv_obj_set_style_border_width(standby_key_2, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_2, 255, 0);
        lv_obj_set_style_bg_color(standby_key_2, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_key_3 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_3, "standby_key_3");
        lv_obj_set_width(standby_key_3, 20);
        lv_obj_set_height(standby_key_3, 20);
        lv_obj_set_align(standby_key_3, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_3, -28);
        lv_obj_set_y(standby_key_3, -10);
        lv_obj_set_scrollable(standby_key_3, false);
        lv_obj_set_style_radius(standby_key_3, 5, 0);
        lv_obj_set_style_border_width(standby_key_3, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_3, 255, 0);
        lv_obj_set_style_bg_color(standby_key_3, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_key_4 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_4, "standby_key_4");
        lv_obj_set_width(standby_key_4, 20);
        lv_obj_set_height(standby_key_4, 20);
        lv_obj_set_align(standby_key_4, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_4, 0);
        lv_obj_set_y(standby_key_4, -10);
        lv_obj_set_scrollable(standby_key_4, false);
        lv_obj_set_style_radius(standby_key_4, 32767, 0);
        lv_obj_set_style_border_width(standby_key_4, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_4, 255, 0);
        lv_obj_set_style_bg_color(standby_key_4, lv_color_hex(0x223C5E), 0);

        lv_obj_t * standby_key_5 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_5, "standby_key_5");
        lv_obj_set_width(standby_key_5, 20);
        lv_obj_set_height(standby_key_5, 20);
        lv_obj_set_align(standby_key_5, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_5, 28);
        lv_obj_set_y(standby_key_5, -10);
        lv_obj_set_scrollable(standby_key_5, false);
        lv_obj_set_style_radius(standby_key_5, 5, 0);
        lv_obj_set_style_border_width(standby_key_5, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_5, 255, 0);
        lv_obj_set_style_bg_color(standby_key_5, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_key_6 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_6, "standby_key_6");
        lv_obj_set_width(standby_key_6, 20);
        lv_obj_set_height(standby_key_6, 20);
        lv_obj_set_align(standby_key_6, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_6, -28);
        lv_obj_set_y(standby_key_6, 18);
        lv_obj_set_scrollable(standby_key_6, false);
        lv_obj_set_style_radius(standby_key_6, 5, 0);
        lv_obj_set_style_border_width(standby_key_6, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_6, 255, 0);
        lv_obj_set_style_bg_color(standby_key_6, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_key_7 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_7, "standby_key_7");
        lv_obj_set_width(standby_key_7, 20);
        lv_obj_set_height(standby_key_7, 20);
        lv_obj_set_align(standby_key_7, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_7, 0);
        lv_obj_set_y(standby_key_7, 18);
        lv_obj_set_scrollable(standby_key_7, false);
        lv_obj_set_style_radius(standby_key_7, 5, 0);
        lv_obj_set_style_border_width(standby_key_7, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_7, 255, 0);
        lv_obj_set_style_bg_color(standby_key_7, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_key_8 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(standby_key_8, "standby_key_8");
        lv_obj_set_width(standby_key_8, 20);
        lv_obj_set_height(standby_key_8, 20);
        lv_obj_set_align(standby_key_8, LV_ALIGN_CENTER);
        lv_obj_set_x(standby_key_8, 28);
        lv_obj_set_y(standby_key_8, 18);
        lv_obj_set_scrollable(standby_key_8, false);
        lv_obj_set_style_radius(standby_key_8, 5, 0);
        lv_obj_set_style_border_width(standby_key_8, 0, 0);
        lv_obj_set_style_bg_opa(standby_key_8, 255, 0);
        lv_obj_set_style_bg_color(standby_key_8, lv_color_hex(0x14263F), 0);

        lv_obj_t * standby_text = lv_label_create(lv_obj_0);
        lv_obj_set_name(standby_text, "standby_text");
        lv_label_set_text(standby_text, "UltraPad");
        lv_obj_set_align(standby_text, LV_ALIGN_CENTER);
        lv_obj_set_y(standby_text, 62);
        lv_obj_set_style_text_font(standby_text, font_14, 0);
        lv_obj_set_style_text_color(standby_text, lv_color_hex(0x14263F), 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

