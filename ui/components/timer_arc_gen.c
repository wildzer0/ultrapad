/**
 * @file timer_arc_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "timer_arc_gen.h"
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

lv_obj_t * timer_arc_create(lv_obj_t * parent, lv_color_t arc_color)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(parent);
        lv_obj_set_name_static(lv_obj_0, "timer_arc_#");
        lv_obj_set_width(lv_obj_0, 240);
        lv_obj_set_height(lv_obj_0, 240);
        lv_obj_set_align(lv_obj_0, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_bg_opa(lv_obj_0, 0, 0);
        lv_obj_set_style_border_width(lv_obj_0, 0, 0);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * lv_arc_0 = lv_arc_create(lv_obj_0);
        lv_obj_set_width(lv_arc_0, 240);
        lv_obj_set_height(lv_arc_0, 240);
        lv_obj_set_align(lv_arc_0, LV_ALIGN_CENTER);
        lv_arc_set_rotation(lv_arc_0, 270);
        lv_arc_set_bg_start_angle(lv_arc_0, 0);
        lv_arc_set_bg_end_angle(lv_arc_0, 360);
        lv_arc_set_start_angle(lv_arc_0, 144);
        lv_arc_set_end_angle(lv_arc_0, 360);
        lv_obj_set_style_arc_width(lv_arc_0, 7, 0);
        lv_obj_set_style_arc_opa(lv_arc_0, 0, 0);
        lv_obj_set_style_arc_width(lv_arc_0, 7, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(lv_arc_0, arc_color, LV_PART_INDICATOR);
        lv_obj_set_style_arc_rounded(lv_arc_0, false, LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(lv_arc_0, 0, LV_PART_KNOB);
        lv_obj_set_style_pad_all(lv_arc_0, 0, LV_PART_KNOB);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

