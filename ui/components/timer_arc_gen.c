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

        lv_obj_t * timer_arc_indicator = lv_arc_create(lv_obj_0);
        lv_obj_set_name(timer_arc_indicator, "timer_arc_indicator");
        lv_obj_set_width(timer_arc_indicator, 240);
        lv_obj_set_height(timer_arc_indicator, 240);
        lv_obj_set_align(timer_arc_indicator, LV_ALIGN_CENTER);
        lv_arc_set_rotation(timer_arc_indicator, 270);
        lv_arc_set_bg_start_angle(timer_arc_indicator, 0);
        lv_arc_set_bg_end_angle(timer_arc_indicator, 360);
        lv_arc_set_start_angle(timer_arc_indicator, 144);
        lv_arc_set_end_angle(timer_arc_indicator, 360);
        lv_obj_set_style_arc_width(timer_arc_indicator, 7, 0);
        lv_obj_set_style_arc_opa(timer_arc_indicator, 0, 0);
        lv_obj_set_style_arc_width(timer_arc_indicator, 7, LV_PART_INDICATOR);
        lv_obj_set_style_arc_color(timer_arc_indicator, arc_color, LV_PART_INDICATOR);
        lv_obj_set_style_arc_rounded(timer_arc_indicator, false, LV_PART_INDICATOR);
        lv_obj_set_style_bg_opa(timer_arc_indicator, 0, LV_PART_KNOB);
        lv_obj_set_style_pad_all(timer_arc_indicator, 0, LV_PART_KNOB);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

