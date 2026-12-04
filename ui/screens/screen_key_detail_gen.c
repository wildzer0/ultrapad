/**
 * @file screen_key_detail_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "screen_key_detail_gen.h"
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

lv_obj_t * screen_key_detail_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "screen_key_detail_#");
        lv_obj_set_style_bg_color(lv_obj_0, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(lv_obj_0, 255, 0);
        lv_obj_set_scrollable(lv_obj_0, false);
        lv_obj_set_style_pad_all(lv_obj_0, 0, 0);

        lv_obj_t * detail_ring = lv_obj_create(lv_obj_0);
        lv_obj_set_name(detail_ring, "detail_ring");
        lv_obj_set_width(detail_ring, 240);
        lv_obj_set_height(detail_ring, 240);
        lv_obj_set_align(detail_ring, LV_ALIGN_CENTER);
        lv_obj_set_scrollable(detail_ring, false);
        lv_obj_set_style_bg_opa(detail_ring, 0, 0);
        lv_obj_set_style_radius(detail_ring, 32767, 0);
        lv_obj_set_style_pad_all(detail_ring, 0, 0);
        lv_obj_set_style_border_width(detail_ring, 7, 0);
        lv_obj_set_style_border_color(detail_ring, lv_color_hex(0x4C8DFF), 0);

        lv_obj_t * detail_title = lv_label_create(lv_obj_0);
        lv_obj_set_name(detail_title, "detail_title");
        lv_label_set_text(detail_title, "K5 Over");
        lv_obj_set_align(detail_title, LV_ALIGN_CENTER);
        lv_obj_set_y(detail_title, -80);
        lv_obj_set_width(detail_title, 150);
        lv_label_set_long_mode(detail_title, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(detail_title, font_20, 0);
        lv_obj_set_style_text_color(detail_title, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(detail_title, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * detail_line_0 = lv_label_create(lv_obj_0);
        lv_obj_set_name(detail_line_0, "detail_line_0");
        lv_label_set_text(detail_line_0, "tap F10");
        lv_obj_set_align(detail_line_0, LV_ALIGN_CENTER);
        lv_obj_set_y(detail_line_0, -46);
        lv_obj_set_width(detail_line_0, 150);
        lv_label_set_long_mode(detail_line_0, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(detail_line_0, font_14, 0);
        lv_obj_set_style_text_color(detail_line_0, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(detail_line_0, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * detail_line_1 = lv_label_create(lv_obj_0);
        lv_obj_set_name(detail_line_1, "detail_line_1");
        lv_label_set_text(detail_line_1, "hold Pause");
        lv_obj_set_align(detail_line_1, LV_ALIGN_CENTER);
        lv_obj_set_y(detail_line_1, -22);
        lv_obj_set_width(detail_line_1, 150);
        lv_label_set_long_mode(detail_line_1, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(detail_line_1, font_14, 0);
        lv_obj_set_style_text_color(detail_line_1, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(detail_line_1, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * detail_line_2 = lv_label_create(lv_obj_0);
        lv_obj_set_name(detail_line_2, "detail_line_2");
        lv_label_set_text(detail_line_2, "x2 Step");
        lv_obj_set_align(detail_line_2, LV_ALIGN_CENTER);
        lv_obj_set_y(detail_line_2, 2);
        lv_obj_set_width(detail_line_2, 150);
        lv_label_set_long_mode(detail_line_2, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(detail_line_2, font_14, 0);
        lv_obj_set_style_text_color(detail_line_2, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(detail_line_2, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * detail_line_3 = lv_label_create(lv_obj_0);
        lv_obj_set_name(detail_line_3, "detail_line_3");
        lv_label_set_text(detail_line_3, "x3 Stop");
        lv_obj_set_align(detail_line_3, LV_ALIGN_CENTER);
        lv_obj_set_y(detail_line_3, 26);
        lv_obj_set_width(detail_line_3, 150);
        lv_label_set_long_mode(detail_line_3, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(detail_line_3, font_14, 0);
        lv_obj_set_style_text_color(detail_line_3, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(detail_line_3, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * detail_line_4 = lv_label_create(lv_obj_0);
        lv_obj_set_name(detail_line_4, "detail_line_4");
        lv_label_set_text(detail_line_4, "fn Next");
        lv_obj_set_align(detail_line_4, LV_ALIGN_CENTER);
        lv_obj_set_y(detail_line_4, 50);
        lv_obj_set_width(detail_line_4, 140);
        lv_label_set_long_mode(detail_line_4, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(detail_line_4, font_14, 0);
        lv_obj_set_style_text_color(detail_line_4, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(detail_line_4, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * detail_line_5 = lv_label_create(lv_obj_0);
        lv_obj_set_name(detail_line_5, "detail_line_5");
        lv_label_set_text(detail_line_5, "+K3 Mute");
        lv_obj_set_align(detail_line_5, LV_ALIGN_CENTER);
        lv_obj_set_y(detail_line_5, 74);
        lv_obj_set_width(detail_line_5, 120);
        lv_label_set_long_mode(detail_line_5, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(detail_line_5, font_14, 0);
        lv_obj_set_style_text_color(detail_line_5, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(detail_line_5, LV_TEXT_ALIGN_CENTER, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

