/**
 * @file heat_cell_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "heat_cell_gen.h"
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

lv_obj_t * heat_cell_create(lv_obj_t * parent, const char * heat_text, lv_color_t heat_color)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(parent);
        lv_obj_set_name_static(lv_obj_0, "heat_cell_#");
        lv_obj_set_width(lv_obj_0, 52);
        lv_obj_set_height(lv_obj_0, 36);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_radius(lv_obj_0, 8, 0);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);
        lv_obj_set_style_border_width(lv_obj_0, 0, 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_style_bg_color(lv_obj_0, heat_color, 0);

        lv_obj_t * heat_label = lv_label_create(lv_obj_0);
        lv_obj_set_name(heat_label, "heat_label");
        lv_label_set_text(heat_label, heat_text);
        lv_obj_set_align(heat_label, LV_ALIGN_CENTER);
        lv_obj_set_style_text_font(heat_label, font_14, 0);
        lv_obj_set_style_text_color(heat_label, lv_color_hex(0xFFFFFF), 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

