/**
 * @file screen_map_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_map_gen.h"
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

lv_obj_t * screen_map_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_map_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        ring_thin_create(lv_obj_0, lv_color_hex(0x4C8DFF));

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_0, "MAP");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_0, -90);
        lv_obj_set_style_text_font(lv_label_0, font_12, 0);
        lv_obj_set_style_text_color(lv_label_0, lv_color_hex(0x7A7A7A), 0);

        lv_obj_t * key_cell_0 = key_cell_create(lv_obj_0, "1", "Run", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_0, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_0, -63);
        lv_obj_set_y(key_cell_0, -49);

        lv_obj_t * key_cell_1 = key_cell_create(lv_obj_0, "2", "Pause", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_1, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_1, 0);
        lv_obj_set_y(key_cell_1, -49);

        lv_obj_t * key_cell_2 = key_cell_create(lv_obj_0, "3", "Stop", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_2, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_2, 63);
        lv_obj_set_y(key_cell_2, -49);

        lv_obj_t * key_cell_3 = key_cell_create(lv_obj_0, "4", "Over", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_3, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_3, -63);
        lv_obj_set_y(key_cell_3, 0);

        lv_obj_t * key_cell_4 = key_cell_create(lv_obj_0, "5", "Into", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_4, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_4, 0);
        lv_obj_set_y(key_cell_4, 0);

        lv_obj_t * key_cell_5 = key_cell_create(lv_obj_0, "6", "Out", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_5, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_5, 63);
        lv_obj_set_y(key_cell_5, 0);

        lv_obj_t * key_cell_6 = key_cell_create(lv_obj_0, "7", "Break", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_6, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_6, -63);
        lv_obj_set_y(key_cell_6, 49);

        lv_obj_t * key_cell_7 = key_cell_create(lv_obj_0, "8", "Cont.", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_7, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_7, 0);
        lv_obj_set_y(key_cell_7, 49);

        lv_obj_t * key_cell_8 = key_cell_create(lv_obj_0, "9", "-", lv_color_hex(0x1C1C1C));
        lv_obj_set_align(key_cell_8, LV_ALIGN_CENTER);
        lv_obj_set_x(key_cell_8, 63);
        lv_obj_set_y(key_cell_8, 49);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "knob: Volume");
        lv_obj_set_align(lv_label_1, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_1, 85);
        lv_obj_set_width(lv_label_1, 150);
        lv_obj_set_style_text_font(lv_label_1, font_12, 0);
        lv_obj_set_style_text_color(lv_label_1, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(lv_label_1, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "hold: Fn   click: back");
        lv_obj_set_align(lv_label_2, LV_ALIGN_CENTER);
        lv_obj_set_y(lv_label_2, 99);
        lv_obj_set_width(lv_label_2, 150);
        lv_obj_set_style_text_font(lv_label_2, font_10, 0);
        lv_obj_set_style_text_color(lv_label_2, lv_color_hex(0x7A7A7A), 0);
        lv_obj_set_style_text_align(lv_label_2, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

