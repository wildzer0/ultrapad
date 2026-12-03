/**
 * @file screen_stats_keys_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_stats_keys_gen.h"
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

lv_obj_t * screen_stats_keys_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_stats_keys_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * stats_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(stats_ring, "stats_ring");
        lv_obj_set_width(stats_ring, 240);
        lv_obj_set_height(stats_ring, 240);
        lv_obj_set_align(stats_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(stats_ring, false);
        lv_obj_set_style_bg_opa(stats_ring, 0, 0);
        lv_obj_set_style_radius(stats_ring, 32767, 0);
        lv_obj_set_style_pad_all(stats_ring, 0, 0);
        lv_obj_set_style_border_width(stats_ring, 3, 0);
        lv_obj_set_style_border_color(stats_ring, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * stats_title = lv_label_create(lv_obj_0);
        lv_obj_set_name(stats_title, "stats_title");
        lv_label_set_text(stats_title, "Keys");
        lv_obj_set_align(stats_title, LV_ALIGN_CENTER);
        lv_obj_set_y(stats_title, -86);
        lv_obj_set_style_text_font(stats_title, font_20, 0);
        lv_obj_set_style_text_color(stats_title, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * heat_cell_0 = heat_cell_create(lv_obj_0, "0", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_0, "heat_cell_0");
        lv_obj_set_align(heat_cell_0, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_0, -56);
        lv_obj_set_y(heat_cell_0, -42);

        lv_obj_t * heat_cell_1 = heat_cell_create(lv_obj_0, "12", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_1, "heat_cell_1");
        lv_obj_set_align(heat_cell_1, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_1, 0);
        lv_obj_set_y(heat_cell_1, -42);

        lv_obj_t * heat_cell_2 = heat_cell_create(lv_obj_0, "40", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_2, "heat_cell_2");
        lv_obj_set_align(heat_cell_2, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_2, 56);
        lv_obj_set_y(heat_cell_2, -42);

        lv_obj_t * heat_cell_3 = heat_cell_create(lv_obj_0, "66", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_3, "heat_cell_3");
        lv_obj_set_align(heat_cell_3, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_3, -56);
        lv_obj_set_y(heat_cell_3, -2);

        lv_obj_t * heat_cell_4 = heat_cell_create(lv_obj_0, "100", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_4, "heat_cell_4");
        lv_obj_set_align(heat_cell_4, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_4, 0);
        lv_obj_set_y(heat_cell_4, -2);

        lv_obj_t * heat_cell_5 = heat_cell_create(lv_obj_0, "23", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_5, "heat_cell_5");
        lv_obj_set_align(heat_cell_5, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_5, 56);
        lv_obj_set_y(heat_cell_5, -2);

        lv_obj_t * heat_cell_6 = heat_cell_create(lv_obj_0, "5", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_6, "heat_cell_6");
        lv_obj_set_align(heat_cell_6, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_6, -56);
        lv_obj_set_y(heat_cell_6, 38);

        lv_obj_t * heat_cell_7 = heat_cell_create(lv_obj_0, "0", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_7, "heat_cell_7");
        lv_obj_set_align(heat_cell_7, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_7, 0);
        lv_obj_set_y(heat_cell_7, 38);

        lv_obj_t * heat_cell_8 = heat_cell_create(lv_obj_0, "81", lv_color_hex(0x1C1C1C));
        lv_obj_set_name(heat_cell_8, "heat_cell_8");
        lv_obj_set_align(heat_cell_8, LV_ALIGN_CENTER);
        lv_obj_set_x(heat_cell_8, 56);
        lv_obj_set_y(heat_cell_8, 38);

        lv_obj_t * stats_dot_0 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(stats_dot_0, "stats_dot_0");
        lv_obj_set_width(stats_dot_0, 7);
        lv_obj_set_height(stats_dot_0, 7);
        lv_obj_set_align(stats_dot_0, LV_ALIGN_CENTER);
        lv_obj_set_x(stats_dot_0, -14);
        lv_obj_set_y(stats_dot_0, 96);
        lv_obj_set_scrollable(stats_dot_0, false);
        lv_obj_set_style_radius(stats_dot_0, 32767, 0);
        lv_obj_set_style_border_width(stats_dot_0, 0, 0);
        lv_obj_set_style_bg_opa(stats_dot_0, 255, 0);
        lv_obj_set_style_bg_color(stats_dot_0, lv_color_hex(0x1C1C1C), 0);

        lv_obj_t * stats_dot_1 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(stats_dot_1, "stats_dot_1");
        lv_obj_set_width(stats_dot_1, 7);
        lv_obj_set_height(stats_dot_1, 7);
        lv_obj_set_align(stats_dot_1, LV_ALIGN_CENTER);
        lv_obj_set_x(stats_dot_1, 0);
        lv_obj_set_y(stats_dot_1, 96);
        lv_obj_set_scrollable(stats_dot_1, false);
        lv_obj_set_style_radius(stats_dot_1, 32767, 0);
        lv_obj_set_style_border_width(stats_dot_1, 0, 0);
        lv_obj_set_style_bg_opa(stats_dot_1, 255, 0);
        lv_obj_set_style_bg_color(stats_dot_1, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * stats_dot_2 = lv_obj_create(lv_obj_0);
        lv_obj_set_name(stats_dot_2, "stats_dot_2");
        lv_obj_set_width(stats_dot_2, 7);
        lv_obj_set_height(stats_dot_2, 7);
        lv_obj_set_align(stats_dot_2, LV_ALIGN_CENTER);
        lv_obj_set_x(stats_dot_2, 14);
        lv_obj_set_y(stats_dot_2, 96);
        lv_obj_set_scrollable(stats_dot_2, false);
        lv_obj_set_style_radius(stats_dot_2, 32767, 0);
        lv_obj_set_style_border_width(stats_dot_2, 0, 0);
        lv_obj_set_style_bg_opa(stats_dot_2, 255, 0);
        lv_obj_set_style_bg_color(stats_dot_2, lv_color_hex(0x1C1C1C), 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

