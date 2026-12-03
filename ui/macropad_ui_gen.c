/**
 * @file macropad_ui_gen.c
 */

/*********************
 *      INCLUDES
 *********************/

#include "macropad_ui.h"

#if defined(LV_USE_XML) && LV_USE_XML
#endif /* LV_USE_XML */

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void check_font(lv_font_t ** font, const char * name);

/**********************
 *  STATIC VARIABLES
 **********************/

static uint32_t macropad_ui_target = MACROPAD_UI_COMPILE_TARGET;

/*----------------
 * Translations
 *----------------*/

/**********************
 *  GLOBAL VARIABLES
 **********************/

/*--------------------
 *  Permanent screens
 *-------------------*/

/*----------------
 * Fonts
 *----------------*/

lv_font_t * font_10;
extern lv_font_t font_10_data;
lv_font_t * font_12;
extern lv_font_t font_12_data;
lv_font_t * font_14;
extern lv_font_t font_14_data;
lv_font_t * font_20;
extern lv_font_t font_20_data;
lv_font_t * font_28;
extern lv_font_t font_28_data;
lv_font_t * font_40;
extern lv_font_t font_40_data;

/*----------------
 * Images
 *----------------*/



/*----------------
 * Global styles
 *----------------*/

lv_style_t style_screen;
lv_style_t style_label;
lv_style_t style_label_dim;

/*----------------
 * Subjects
 *----------------*/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void macropad_ui_init_gen(const char * asset_path)
{

    /*----------------
     * Fonts
     *----------------*/

    /* Targets: any */

    #if MACROPAD_UI_CHECK_COMPILE_TARGET(MACROPAD_UI_TARGET_ALL)
    if (macropad_ui_check_target(MACROPAD_UI_TARGET_ALL)) {
        if (!font_10) {
            /* font_10 */
            /* get font 'font_10' from a C array */
            font_10 = &font_10_data;

        }
        if (!font_12) {
            /* font_12 */
            /* get font 'font_12' from a C array */
            font_12 = &font_12_data;

        }
        if (!font_14) {
            /* font_14 */
            /* get font 'font_14' from a C array */
            font_14 = &font_14_data;

        }
        if (!font_20) {
            /* font_20 */
            /* get font 'font_20' from a C array */
            font_20 = &font_20_data;

        }
        if (!font_28) {
            /* font_28 */
            /* get font 'font_28' from a C array */
            font_28 = &font_28_data;

        }
        if (!font_40) {
            /* font_40 */
            /* get font 'font_40' from a C array */
            font_40 = &font_40_data;

        }
    }
    #endif

    /*----------------
     * Images
     *----------------*/



    /*----------------
     * Global styles
     *----------------*/

    static bool style_inited = false;

    if (!style_inited) {
        /*Init all styles*/
        lv_style_init(&style_screen);
        lv_style_init(&style_label);
        lv_style_init(&style_label_dim);

        lv_style_set_bg_color(&style_screen, lv_color_hex(0x000000));
        lv_style_set_bg_opa(&style_screen, 255);
        lv_style_set_pad_all(&style_screen, 0);
        lv_style_set_border_width(&style_screen, 0);
        lv_style_set_text_color(&style_label, lv_color_hex(0xFFFFFF));
        lv_style_set_text_align(&style_label, LV_TEXT_ALIGN_CENTER);
        lv_style_set_text_color(&style_label_dim, lv_color_hex(0x7A7A7A));
        lv_style_set_text_align(&style_label_dim, LV_TEXT_ALIGN_CENTER);

        style_inited = true;
    }

    /*----------------
     * Subjects
     *----------------*/
    /*----------------
     * Translations
     *----------------*/

#if defined(LV_USE_XML) && LV_USE_XML
    /* Register widgets */

    /* Check all fonts / default if needed. This prevents fonts that are used in one target but
       defined in another from causing assertion failures during rendering of the Preview. */
    check_font(&font_10, "font_10");
    check_font(&font_12, "font_12");
    check_font(&font_14, "font_14");
    check_font(&font_20, "font_20");
    check_font(&font_28, "font_28");
    check_font(&font_40, "font_40");

    /* Register fonts */
    lv_xml_register_font(NULL, "font_10", font_10);
    lv_xml_register_font(NULL, "font_12", font_12);
    lv_xml_register_font(NULL, "font_14", font_14);
    lv_xml_register_font(NULL, "font_20", font_20);
    lv_xml_register_font(NULL, "font_28", font_28);
    lv_xml_register_font(NULL, "font_40", font_40);

    /* Register subjects */

    /* Register callbacks */

    /* Register easing callbacks */
#endif

    /* Register all the global assets so that they won't be created again when globals.xml is parsed.
     * While running in the editor skip this step to update the preview when the XML changes */
#if defined(LV_USE_XML) && LV_USE_XML && !defined(LV_EDITOR_PREVIEW)
    /* Register images */
#endif

#if !defined(LV_USE_XML) || LV_USE_XML == 0
    /*--------------------
     *  Permanent screens
     *-------------------*/
    /* If XML is enabled it's assumed that the permanent screens are created
     * manually from XML using lv_xml_create() */
#endif
}

void macropad_ui_set_target(uint32_t target)
{
    macropad_ui_target = target;
}

uint32_t macropad_ui_get_target(void)
{
    return macropad_ui_target;
}

bool macropad_ui_check_target(uint32_t target)
{
    return (macropad_ui_target & target) ? true : false;
}

/* Callbacks */

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void check_font(lv_font_t ** font, const char * name)
{
    if (!(*font)) {
        *font = (lv_font_t *)LV_FONT_DEFAULT;
        LV_LOG_WARN("font `%s` was not set. Using `LV_FONT_DEFAULT` instead", name);
    }
}