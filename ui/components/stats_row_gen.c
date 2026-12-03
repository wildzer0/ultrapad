/**
 * @file stats_row_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "stats_row_gen.h"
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

lv_obj_t * stats_row_create(lv_obj_t * parent, const char * label_text, const char * value_text)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(parent);
        lv_obj_set_name_static(lv_obj_0, "stats_row_#");
        lv_obj_set_width(lv_obj_0, 156);
        lv_obj_set_height(lv_obj_0, 24);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_bg_opa(lv_obj_0, 0, 0);
        lv_obj_set_style_border_width(lv_obj_0, 0, 0);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * row_label = lv_label_create(lv_obj_0);
        lv_obj_set_name(row_label, "row_label");
        lv_label_set_text(row_label, label_text);
        lv_obj_set_align(row_label, LV_ALIGN_LEFT_MID);
        lv_obj_set_style_text_font(row_label, font_14, 0);
        lv_obj_set_style_text_color(row_label, lv_color_hex(0x7A7A7A), 0);

        lv_obj_t * row_value = lv_label_create(lv_obj_0);
        lv_obj_set_name(row_value, "row_value");
        lv_label_set_text(row_value, value_text);
        lv_obj_set_align(row_value, LV_ALIGN_RIGHT_MID);
        lv_obj_set_style_text_font(row_value, font_14, 0);
        lv_obj_set_style_text_color(row_value, lv_color_hex(0xFFFFFF), 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

