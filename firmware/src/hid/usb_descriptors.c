/**
 * @file usb_descriptors.c
 * @brief USB device, configuration, HID report and string descriptors.
 *
 * Interfaces: 0 = HID (report IDs: 1 keyboard, 2 consumer control, 3 mouse),
 *             1+2 = CDC serial (web app protocol).
 *
 * WHERE TO TOUCH:
 *  - VID/PID or product name -> the defines below. 0x1209:0x0001 is the shared
 *    pid.codes test pair: fine for personal use, not for selling (SPEC.md 6.2).
 *  - Report IDs -> must match hid/usb_hid_sink.cpp.
 */
#include "pico/unique_id.h"
#include "tusb.h"

#define USB_VID 0x1209
#define USB_PID 0x0001
#define USB_BCD 0x0100

enum { REPORT_ID_KEYBOARD = 1, REPORT_ID_CONSUMER = 2, REPORT_ID_MOUSE = 3 };
enum { ITF_HID = 0, ITF_CDC = 1, ITF_CDC_DATA = 2, ITF_COUNT };

#define EPNUM_HID       0x81
#define EPNUM_CDC_NOTIF 0x82
#define EPNUM_CDC_OUT   0x03
#define EPNUM_CDC_IN    0x83

static const tusb_desc_device_t desc_device = {.bLength            = sizeof(tusb_desc_device_t),
                                               .bDescriptorType    = TUSB_DESC_DEVICE,
                                               .bcdUSB             = 0x0200,
                                               .bDeviceClass       = TUSB_CLASS_MISC,
                                               .bDeviceSubClass    = MISC_SUBCLASS_COMMON,
                                               .bDeviceProtocol    = MISC_PROTOCOL_IAD,
                                               .bMaxPacketSize0    = CFG_TUD_ENDPOINT0_SIZE,
                                               .idVendor           = USB_VID,
                                               .idProduct          = USB_PID,
                                               .bcdDevice          = USB_BCD,
                                               .iManufacturer      = 0x01,
                                               .iProduct           = 0x02,
                                               .iSerialNumber      = 0x03,
                                               .bNumConfigurations = 0x01};

const uint8_t* tud_descriptor_device_cb(void) {
    return (const uint8_t*)&desc_device;
}

// HID report descriptor: three top-level collections, selected by report ID. Add a report type here AND in usb_hid_sink.cpp.
static const uint8_t desc_hid_report[] = {
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(REPORT_ID_KEYBOARD)),
    TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(REPORT_ID_CONSUMER)),
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(REPORT_ID_MOUSE)),
};

const uint8_t* tud_hid_descriptor_report_cb(uint8_t instance) {
    (void)instance;
    return desc_hid_report;
}

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + TUD_HID_DESC_LEN + TUD_CDC_DESC_LEN)

static const uint8_t desc_configuration[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_COUNT, 0, CONFIG_TOTAL_LEN, TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_HID_DESCRIPTOR(ITF_HID, 0, HID_ITF_PROTOCOL_NONE, sizeof(desc_hid_report), EPNUM_HID, CFG_TUD_HID_EP_BUFSIZE,
                       1),
    TUD_CDC_DESCRIPTOR(ITF_CDC, 4, EPNUM_CDC_NOTIF, 8, EPNUM_CDC_OUT, EPNUM_CDC_IN, 64),
};

const uint8_t* tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return desc_configuration;
}

static const char* const string_desc[] = {
    (const char[]){0x09, 0x04},  // 0: English (US)
    "Macropad project",          // 1: manufacturer
    "Macropad",                  // 2: product
    NULL,                        // 3: serial (from the chip id)
    "Macropad serial",           // 4: CDC interface
};

const uint16_t* tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    static uint16_t buf[33];
    uint8_t         len;
    if (index == 0) {
        buf[1] = 0x0409;
        len    = 1;
    } else {
        char        serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
        const char* text;
        if (index == 3) {
            pico_get_unique_board_id_string(serial, sizeof(serial));
            text = serial;
        } else if (index < sizeof(string_desc) / sizeof(string_desc[0])) {
            text = string_desc[index];
        } else {
            return NULL;
        }
        len = (uint8_t)strlen(text);
        if (len > 32) len = 32;
        for (uint8_t char_index = 0; char_index < len; ++char_index)
            buf[1 + char_index] = (uint16_t)text[char_index];
    }
    buf[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * len + 2));
    return buf;
}

// HID: we do not support GET_REPORT / SET_REPORT (keyboard LEDs are ignored).
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer,
                               uint16_t reqlen) {
    (void)instance;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)reqlen;
    return 0;
}

void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, const uint8_t* buffer,
                           uint16_t bufsize) {
    (void)instance;
    (void)report_id;
    (void)report_type;
    (void)buffer;
    (void)bufsize;
}
