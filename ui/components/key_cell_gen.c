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

        lv_obj_t * cell_number = lv_label_create(lv_obj_0);
        lv_obj_set_name(cell_number, "cell_number");
        lv_label_set_text(cell_number, key_number);
        lv_obj_set_align(cell_number, LV_ALIGN_CENTER);
        lv_obj_set_x(cell_number, -21);
        lv_obj_set_y(cell_number, -14);
        lv_obj_set_style_text_font(cell_number, font_10, 0);
        lv_obj_set_style_text_color(cell_number, lv_color_hex(0x5A5A5A), 0);

        lv_obj_t * cell_extras = lv_label_create(lv_obj_0);
        lv_obj_set_name(cell_extras, "cell_extras");
        lv_label_set_text(cell_extras, "H23+");
        lv_obj_set_align(cell_extras, LV_ALIGN_CENTER);
        lv_obj_set_x(cell_extras, 12);
        lv_obj_set_y(cell_extras, -14);
        lv_obj_set_width(cell_extras, 30);
        lv_obj_set_height(cell_extras, 12);
        lv_label_set_long_mode(cell_extras, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(cell_extras, font_10, 0);
        lv_obj_set_style_text_color(cell_extras, lv_color_hex(0x5A5A5A), 0);
        lv_obj_set_style_text_align(cell_extras, LV_TEXT_ALIGN_RIGHT, 0);

        lv_obj_t * cell_label = lv_label_create(lv_obj_0);
        lv_obj_set_name(cell_label, "cell_label");
        lv_label_set_text(cell_label, key_label);
        lv_obj_set_align(cell_label, LV_ALIGN_CENTER);
        lv_obj_set_y(cell_label, 5);
        lv_obj_set_width(cell_label, 58);
        lv_obj_set_height(cell_label, 32);
        lv_label_set_long_mode(cell_label, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(cell_label, font_14, 0);
        lv_obj_set_style_text_color(cell_label, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(cell_label, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * cell_icon_slot = lv_obj_create(lv_obj_0);
        lv_obj_set_name(cell_icon_slot, "cell_icon_slot");
        lv_obj_set_width(cell_icon_slot, 22);
        lv_obj_set_height(cell_icon_slot, 22);
        lv_obj_set_align(cell_icon_slot, LV_ALIGN_CENTER);
        lv_obj_set_y(cell_icon_slot, -5);
        lv_obj_set_scrollable(cell_icon_slot, false);
        lv_obj_set_style_bg_opa(cell_icon_slot, 0, 0);
        lv_obj_set_style_border_width(cell_icon_slot, 0, 0);
        lv_obj_set_style_pad_all(cell_icon_slot, 0, 0);
        lv_obj_set_hidden(cell_icon_slot, true);

        lv_obj_t * cell_label_small = lv_label_create(lv_obj_0);
        lv_obj_set_name(cell_label_small, "cell_label_small");
        lv_label_set_text(cell_label_small, "");
        lv_obj_set_align(cell_label_small, LV_ALIGN_CENTER);
        lv_obj_set_y(cell_label_small, 15);
        lv_obj_set_width(cell_label_small, 58);
        lv_obj_set_height(cell_label_small, 14);
        lv_label_set_long_mode(cell_label_small, LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_font(cell_label_small, font_12, 0);
        lv_obj_set_style_text_color(cell_label_small, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_align(cell_label_small, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_hidden(cell_label_small, true);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

