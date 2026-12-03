/**
 * @file macropad_ui_gen.h
 */

#ifndef LVGL_PRO_MACROPAD_UI_GEN_H
#define LVGL_PRO_MACROPAD_UI_GEN_H

#ifndef UI_SUBJECT_STRING_LENGTH
#define UI_SUBJECT_STRING_LENGTH 256
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
    #include "lvgl.h"
#else
    #include "lvgl/lvgl.h"
#endif

#if defined(LV_USE_XML) && LV_USE_XML
    #include "lv_xml/lv_xml.h"
#endif



/* Prototypes for target functions, needed by responsive const definitions */

void macropad_ui_set_target(uint32_t target);
uint32_t macropad_ui_get_target(void);
bool macropad_ui_check_target(uint32_t target);

/*********************
 *      DEFINES
 *********************/

#define MACROPAD_UI_TARGET_UNDEFINED  (0 << 1)
#define MACROPAD_UI_TARGET_PAD        (1 << 1)
#define MACROPAD_UI_TARGET_ALL        0x0FFFFFFF

/* By default compile for all targets, allowing to switch to any targets at runtime */
#ifndef MACROPAD_UI_COMPILE_TARGET
#define MACROPAD_UI_COMPILE_TARGET MACROPAD_UI_TARGET_ALL
#endif

#define MACROPAD_UI_CHECK_COMPILE_TARGET(target) (MACROPAD_UI_COMPILE_TARGET & (target) ? 1 : 0)

#define COLOR_BG (lv_color_hex(0x000000))
#define COLOR_TEXT (lv_color_hex(0xFFFFFF))
#define COLOR_DIM (lv_color_hex(0x7A7A7A))
#define COLOR_CELL (lv_color_hex(0x1C1C1C))
#define COLOR_OK (lv_color_hex(0x2EB67D))
#define COLOR_WARN (lv_color_hex(0xF2A93B))
#define COLOR_BAD (lv_color_hex(0xE5484D))
#define COLOR_PROFILE (lv_color_hex(0x4C8DFF))


#ifndef LV_XML_EVAL_STRING_BUF_SIZE
    #define LV_XML_EVAL_STRING_BUF_SIZE 256
#endif

/**
 * Animation path of a style transition with a `bezier(…)` easing. The control
 * points come from the transition descriptor's `user_data`, as a transition
 * descriptor cannot store animation parameters itself.
 */
static inline int32_t macropad_ui_style_transition_bezier_path_helper(const lv_anim_t * a)
{
    const lv_anim_bezier3_para_t * para = (const lv_anim_bezier3_para_t *)lv_anim_get_user_data(a);
    if(para == NULL) return lv_anim_path_linear(a);

    lv_anim_t a_tmp = *a;
    lv_anim_set_bezier3_param(&a_tmp, para->x1, para->y1, para->x2, para->y2);
    return lv_anim_path_custom_bezier3(&a_tmp);
}

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL VARIABLES
 **********************/

/*-------------------
 * Permanent screens
 *------------------*/

/*----------------
 * Global styles
 *----------------*/

extern lv_style_t style_screen;
extern lv_style_t style_label;
extern lv_style_t style_label_dim;

/*----------------
 * Fonts
 *----------------*/

/* Targets: any */
extern lv_font_t * font_10;
extern lv_font_t * font_12;
extern lv_font_t * font_14;
extern lv_font_t * font_20;
extern lv_font_t * font_28;
extern lv_font_t * font_40;


/*----------------
 * Images
 *----------------*/



/*----------------
 * Subjects
 *----------------*/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/*----------------
 * Event Callbacks
 *----------------*/

/*----------------
 * Easing Callbacks
 *----------------*/

/**
 * Initialize the component library
 */

void macropad_ui_init_gen(const char * asset_path);

/**********************
 *      MACROS
 **********************/

/**********************
 *   POST INCLUDES
 **********************/

/*Include all the widgets, components and screens of this library*/
#include "components/heat_cell_gen.h"
#include "components/home_overlay_gen.h"
#include "components/key_cell_gen.h"
#include "components/ring_gen.h"
#include "components/ring_thin_gen.h"
#include "components/stats_row_gen.h"
#include "components/timer_arc_gen.h"
#include "screens/screen_home_gen.h"
#include "screens/screen_home_icon_gen.h"
#include "screens/screen_home_map_gen.h"
#include "screens/screen_home_name_gen.h"
#include "screens/screen_map_fn_gen.h"
#include "screens/screen_map_gen.h"
#include "screens/screen_menu_gen.h"
#include "screens/screen_release_cancelled_gen.h"
#include "screens/screen_release_preview_gen.h"
#include "screens/screen_selector_gen.h"
#include "screens/screen_settings_gen.h"
#include "screens/screen_standby_gen.h"
#include "screens/screen_standby_icon_gen.h"
#include "screens/screen_standby_text_gen.h"
#include "screens/screen_stats_gen.h"
#include "screens/screen_stats_keys_gen.h"
#include "screens/screen_test_gen.h"
#include "screens/screen_test_idle_gen.h"
#include "screens/screen_timer_gen.h"

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LVGL_PRO_MACROPAD_UI_GEN_H*/