/**
 * @file macropad_ui.h
 */

#ifndef LVGL_PRO_MACROPAD_UI_H
#define LVGL_PRO_MACROPAD_UI_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      DEFINES
 *********************/

/* Target(s) select at startup: one or more MACROPAD_UI_TARGET_* values OR-ed together. */
#ifndef MACROPAD_UI_COMPILE_TARGET
#define MACROPAD_UI_COMPILE_TARGET MACROPAD_UI_TARGET_ALL
#endif

/*********************
 *      INCLUDES
 *********************/

#include "macropad_ui_gen.h"

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL VARIABLES
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize the component library
 */
void macropad_ui_init(const char * asset_path);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LVGL_PRO_MACROPAD_UI_H*/