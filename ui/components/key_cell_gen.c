/**
 * @file key_cell_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "key_cell_gen.h"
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

lv_obj_t * key_cell_create(lv_obj_t * parent, const char * key_number, const char * key_label, lv_color_t cell_color)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(parent);
        lv_obj_set_name_static(lv_obj_0, "key_cell_#");
        lv_obj_set_width(lv_obj_0, 60);
        lv_obj_set_height(lv_obj_0, 46);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_radius(lv_obj_0, 9, 0);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);
        lv_obj_set_style_border_width(lv_obj_0, 0, 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_style_bg_color(lv_obj_0, cell_color, 0);

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_0, key_number);
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_0, -21);
        lv_obj_set_y(lv_label_0, -14);
        lv_obj_set_style_text_font(lv_label_0, font_10, 0);
        lv_obj_set_style_text_color(lv_label_0, lv_color_hex(0x5A5A5A), 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, key_label);
        lv_obj_set_align(lv_label_1, LV_ALIGN_CENTER);
        lv_obj_set_x(lv_label_1, 0);
        lv_obj_set_y(lv_label_1, 5);
        lv_obj_set_width(lv_label_1, 58);
        lv_label_set_long_mode(lv_label_1, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(lv_label_1, font_14, 0);
        lv_obj_set_style_text_color(lv_label_1, lv_color_hex(0xFFFFFF), 0);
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

