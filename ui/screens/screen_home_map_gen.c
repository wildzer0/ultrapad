/**
 * @file screen_home_map_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_home_map_gen.h"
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

lv_obj_t * screen_home_map_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_home_map_#");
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

        lv_obj_t * peek_title = lv_label_create(lv_obj_0);
        lv_obj_set_name(peek_title, "peek_title");
        lv_label_set_text(peek_title, "VS Debug");
        lv_obj_set_align(peek_title, LV_ALIGN_CENTER);
        lv_obj_set_y(peek_title, -86);
        lv_obj_set_width(peek_title, 150);
        lv_label_set_long_mode(peek_title, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(peek_title, font_14, 0);
        lv_obj_set_style_text_color(peek_title, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(peek_title, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * map_key_0 = key_cell_create(lv_obj_0, "1", "Run", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_0, "map_key_0");
        lv_obj_set_align(map_key_0, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_0, -58);
        lv_obj_set_y(map_key_0, -44);
        lv_obj_set_width(map_key_0, 56);
        lv_obj_set_height(map_key_0, 42);

        lv_obj_t * map_key_1 = key_cell_create(lv_obj_0, "2", "Pause", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_1, "map_key_1");
        lv_obj_set_align(map_key_1, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_1, 0);
        lv_obj_set_y(map_key_1, -44);
        lv_obj_set_width(map_key_1, 56);
        lv_obj_set_height(map_key_1, 42);

        lv_obj_t * map_key_2 = key_cell_create(lv_obj_0, "3", "Stop", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_2, "map_key_2");
        lv_obj_set_align(map_key_2, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_2, 58);
        lv_obj_set_y(map_key_2, -44);
        lv_obj_set_width(map_key_2, 56);
        lv_obj_set_height(map_key_2, 42);

        lv_obj_t * map_key_3 = key_cell_create(lv_obj_0, "4", "Over", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_3, "map_key_3");
        lv_obj_set_align(map_key_3, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_3, -58);
        lv_obj_set_y(map_key_3, 0);
        lv_obj_set_width(map_key_3, 56);
        lv_obj_set_height(map_key_3, 42);

        lv_obj_t * map_key_4 = key_cell_create(lv_obj_0, "5", "Into", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_4, "map_key_4");
        lv_obj_set_align(map_key_4, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_4, 0);
        lv_obj_set_y(map_key_4, 0);
        lv_obj_set_width(map_key_4, 56);
        lv_obj_set_height(map_key_4, 42);

        lv_obj_t * map_key_5 = key_cell_create(lv_obj_0, "6", "Out", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_5, "map_key_5");
        lv_obj_set_align(map_key_5, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_5, 58);
        lv_obj_set_y(map_key_5, 0);
        lv_obj_set_width(map_key_5, 56);
        lv_obj_set_height(map_key_5, 42);

        lv_obj_t * map_key_6 = key_cell_create(lv_obj_0, "7", "Break", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_6, "map_key_6");
        lv_obj_set_align(map_key_6, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_6, -58);
        lv_obj_set_y(map_key_6, 44);
        lv_obj_set_width(map_key_6, 56);
        lv_obj_set_height(map_key_6, 42);

        lv_obj_t * map_key_7 = key_cell_create(lv_obj_0, "8", "Cont.", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_7, "map_key_7");
        lv_obj_set_align(map_key_7, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_7, 0);
        lv_obj_set_y(map_key_7, 44);
        lv_obj_set_width(map_key_7, 56);
        lv_obj_set_height(map_key_7, 42);

        lv_obj_t * map_key_8 = key_cell_create(lv_obj_0, "9", "-", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(map_key_8, "map_key_8");
        lv_obj_set_align(map_key_8, LV_ALIGN_CENTER);
        lv_obj_set_x(map_key_8, 58);
        lv_obj_set_y(map_key_8, 44);
        lv_obj_set_width(map_key_8, 56);
        lv_obj_set_height(map_key_8, 42);

        lv_obj_t * map_knob_label = lv_label_create(lv_obj_0);
        lv_obj_set_name(map_knob_label, "map_knob_label");
        lv_label_set_text(map_knob_label, "knob: Volume");
        lv_obj_set_align(map_knob_label, LV_ALIGN_CENTER);
        lv_obj_set_y(map_knob_label, 90);
        lv_obj_set_width(map_knob_label, 150);
        lv_label_set_long_mode(map_knob_label, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(map_knob_label, font_12, 0);
        lv_obj_set_style_text_color(map_knob_label, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(map_knob_label, LV_TEXT_ALIGN_CENTER, 0);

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

