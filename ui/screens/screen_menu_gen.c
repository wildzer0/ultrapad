/**
 * @file screen_menu_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_menu_gen.h"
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

lv_obj_t * screen_menu_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_menu_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * menu_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(menu_ring, "menu_ring");
        lv_obj_set_width(menu_ring, 240);
        lv_obj_set_height(menu_ring, 240);
        lv_obj_set_align(menu_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(menu_ring, false);
        lv_obj_set_style_bg_opa(menu_ring, 0, 0);
        lv_obj_set_style_radius(menu_ring, 32767, 0);
        lv_obj_set_style_pad_all(menu_ring, 0, 0);
        lv_obj_set_style_border_width(menu_ring, 7, 0);
        lv_obj_set_style_border_color(menu_ring, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * menu_item_0 = lv_label_create(lv_obj_0);
        lv_obj_set_name(menu_item_0, "menu_item_0");
        lv_label_set_text(menu_item_0, "Profiles");
        lv_obj_set_align(menu_item_0, LV_ALIGN_CENTER);
        lv_obj_set_y(menu_item_0, -80);
        lv_obj_set_width(menu_item_0, 170);
        lv_label_set_long_mode(menu_item_0, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(menu_item_0, font_20, 0);
        lv_obj_set_style_text_color(menu_item_0, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(menu_item_0, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * menu_item_1 = lv_label_create(lv_obj_0);
        lv_obj_set_name(menu_item_1, "menu_item_1");
        lv_label_set_text(menu_item_1, "Map");
        lv_obj_set_align(menu_item_1, LV_ALIGN_CENTER);
        lv_obj_set_y(menu_item_1, -48);
        lv_obj_set_width(menu_item_1, 170);
        lv_label_set_long_mode(menu_item_1, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(menu_item_1, font_20, 0);
        lv_obj_set_style_text_color(menu_item_1, lv_color_hex(0x4C8DFF), 0);
        lv_obj_set_style_text_align(menu_item_1, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * menu_item_2 = lv_label_create(lv_obj_0);
        lv_obj_set_name(menu_item_2, "menu_item_2");
        lv_label_set_text(menu_item_2, "Test");
        lv_obj_set_align(menu_item_2, LV_ALIGN_CENTER);
        lv_obj_set_y(menu_item_2, -16);
        lv_obj_set_width(menu_item_2, 170);
        lv_label_set_long_mode(menu_item_2, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(menu_item_2, font_20, 0);
        lv_obj_set_style_text_color(menu_item_2, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(menu_item_2, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * menu_item_3 = lv_label_create(lv_obj_0);
        lv_obj_set_name(menu_item_3, "menu_item_3");
        lv_label_set_text(menu_item_3, "Timer");
        lv_obj_set_align(menu_item_3, LV_ALIGN_CENTER);
        lv_obj_set_y(menu_item_3, 16);
        lv_obj_set_width(menu_item_3, 170);
        lv_label_set_long_mode(menu_item_3, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(menu_item_3, font_20, 0);
        lv_obj_set_style_text_color(menu_item_3, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(menu_item_3, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * menu_item_4 = lv_label_create(lv_obj_0);
        lv_obj_set_name(menu_item_4, "menu_item_4");
        lv_label_set_text(menu_item_4, "Settings");
        lv_obj_set_align(menu_item_4, LV_ALIGN_CENTER);
        lv_obj_set_y(menu_item_4, 48);
        lv_obj_set_width(menu_item_4, 170);
        lv_label_set_long_mode(menu_item_4, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(menu_item_4, font_20, 0);
        lv_obj_set_style_text_color(menu_item_4, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(menu_item_4, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * menu_item_5 = lv_label_create(lv_obj_0);
        lv_obj_set_name(menu_item_5, "menu_item_5");
        lv_label_set_text(menu_item_5, "Exit");
        lv_obj_set_align(menu_item_5, LV_ALIGN_CENTER);
        lv_obj_set_y(menu_item_5, 80);
        lv_obj_set_width(menu_item_5, 170);
        lv_label_set_long_mode(menu_item_5, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(menu_item_5, font_20, 0);
        lv_obj_set_style_text_color(menu_item_5, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(menu_item_5, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

