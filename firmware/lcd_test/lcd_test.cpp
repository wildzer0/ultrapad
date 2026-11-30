/**
 * @file lcd_test.cpp
 * @brief Stand-alone firmware to test the GC9A01 round display on its own: no keys, no USB HID, no LVGL.
 *
 * Wire only the display (pins in src/config.h, table in lcd_test/README.md), flash lcd_test.uf2 and it starts
 * cycling test patterns by itself. Over the USB serial port (any baud rate) you can drive it: next pattern,
 * faster or slower SPI, colour inversion, scan direction, colour order, display on/off, and reboot into the
 * bootloader so you can flash again without touching BOOTSEL. The encoder button (GP22), if wired, also
 * goes to the next pattern.
 *
 * It reuses the real driver (src/ui/gc9a01.cpp), so what works here works in the macropad firmware.
 */
#include <cstdio>
#include <cstring>

#include "config.h"
#include "hardware/gpio.h"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "ui/gc9a01.h"

namespace {

constexpr int      kSize            = gc9a01::kWidth;  // 240 x 240, the visible area is the circle inside it
constexpr int      kCenter          = kSize / 2;
constexpr uint32_t kStartHz         = 4 * 1000 * 1000;  // safe on flying wires; step up with '+'
constexpr uint32_t kAutoCycleMs     = 3000;
constexpr uint8_t  kMadctlBgrBit    = 0x08;
constexpr uint8_t  kOrientations[4] = {0x48, 0x08, 0x88, 0xC8};  // MADCTL values: MX, none, MY, MX+MY (BGR set)
constexpr uint32_t kSpeedsHz[]      = {1000000,  2000000,  4000000,  8000000,  10000000,
                                       16000000, 20000000, 32000000, 40000000, 50000000};
constexpr int      kSpeedCount      = sizeof(kSpeedsHz) / sizeof(kSpeedsHz[0]);

// ---- Frame buffer and drawing --------------------------------------------------------------------------------------

uint16_t      g_frame[kSize * kSize];  // 112 KiB: the whole picture is drawn here, then sent in one go
volatile bool g_flush_done = true;

constexpr uint16_t rgb(uint8_t red, uint8_t green, uint8_t blue) {
    return static_cast<uint16_t>(((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3));
}
constexpr uint16_t kBlack  = 0x0000;
constexpr uint16_t kWhite  = 0xFFFF;
constexpr uint16_t kRed    = rgb(255, 0, 0);
constexpr uint16_t kGreen  = rgb(0, 255, 0);
constexpr uint16_t kBlue   = rgb(0, 0, 255);
constexpr uint16_t kYellow = rgb(255, 255, 0);
constexpr uint16_t kGrey   = rgb(90, 90, 90);

void on_flush_done() {
    g_flush_done = true;
}

// Send the whole frame (blocks until the DMA transfer has finished).
void present() {
    g_flush_done = false;
    gc9a01::flush(0, 0, kSize - 1, kSize - 1, g_frame, on_flush_done);
    while (!g_flush_done)
        tight_loop_contents();
}

void fill(uint16_t color) {
    for (uint16_t& pixel : g_frame)
        pixel = color;
}

void put_pixel(int x, int y, uint16_t color) {
    if (x >= 0 && x < kSize && y >= 0 && y < kSize) g_frame[y * kSize + x] = color;
}

void fill_rect(int left, int top, int width, int height, uint16_t color) {
    for (int y = top; y < top + height; ++y)
        for (int x = left; x < left + width; ++x)
            put_pixel(x, y, color);
}

void line_h(int x, int y, int length, uint16_t color) {
    fill_rect(x, y, length, 1, color);
}

void line_v(int x, int y, int length, uint16_t color) {
    fill_rect(x, y, 1, length, color);
}

// Circle outline (midpoint algorithm), `thickness` pixels wide towards the inside.
void circle(int center_x, int center_y, int radius, int thickness, uint16_t color) {
    for (int ring = 0; ring < thickness; ++ring) {
        int x = radius - ring, y = 0, error = 1 - x;
        while (x >= y) {
            const int dx[8] = {x, y, -y, -x, -x, -y, y, x};
            const int dy[8] = {y, x, x, y, -y, -x, -x, -y};
            for (int octant = 0; octant < 8; ++octant)
                put_pixel(center_x + dx[octant], center_y + dy[octant], color);
            ++y;
            if (error < 0) {
                error += 2 * y + 1;
            } else {
                --x;
                error += 2 * (y - x) + 1;
            }
        }
    }
}

// ---- Text: classic 5x7 font (columns, bit 0 = top row), enough for the labels we draw -------------------------------

struct Glyph {
    char    character;
    uint8_t columns[5];
};
constexpr Glyph kFont[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00}}, {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}}, {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}}, {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}}, {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}},
    {'5', {0x27, 0x45, 0x45, 0x45, 0x39}}, {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}}, {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}}, {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}}, {':', {0x00, 0x36, 0x36, 0x00, 0x00}},
    {'.', {0x00, 0x60, 0x60, 0x00, 0x00}}, {'-', {0x08, 0x08, 0x08, 0x08, 0x08}}, {'+', {0x08, 0x08, 0x3E, 0x08, 0x08}},
    {'/', {0x20, 0x10, 0x08, 0x04, 0x02}}, {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}}, {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}},
    {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}}, {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}}, {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}}, {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}}, {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}}, {'J', {0x20, 0x40, 0x41, 0x3F, 0x01}}, {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}},
    {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}}, {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}}, {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}},
    {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}}, {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}}, {'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}},
    {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}}, {'S', {0x46, 0x49, 0x49, 0x49, 0x31}}, {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}}, {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}}, {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}},
    {'X', {0x63, 0x14, 0x08, 0x14, 0x63}}, {'Y', {0x07, 0x08, 0x70, 0x08, 0x07}}, {'Z', {0x61, 0x51, 0x49, 0x45, 0x43}},
};

const uint8_t* glyph_columns(char character) {
    for (const Glyph& glyph : kFont)
        if (glyph.character == character) return glyph.columns;
    return kFont[0].columns;  // unknown characters print as a space
}

int text_width(const char* text, int scale) {
    return static_cast<int>(std::strlen(text)) * 6 * scale - scale;
}

void draw_text(int left, int top, int scale, uint16_t color, const char* text) {
    for (; *text; ++text, left += 6 * scale) {
        const uint8_t* columns = glyph_columns(*text);
        for (int column = 0; column < 5; ++column)
            for (int row = 0; row < 7; ++row)
                if (columns[column] & (1 << row))
                    fill_rect(left + column * scale, top + row * scale, scale, scale, color);
    }
}

void draw_text_centered(int center_x, int top, int scale, uint16_t color, const char* text) {
    draw_text(center_x - text_width(text, scale) / 2, top, scale, color, text);
}

// ---- Test state ---------------------------------------------------------------------------------------------------

struct State {
    int      pattern     = 0;
    bool     auto_cycle  = true;
    int      speed_index = 2;  // kStartHz
    uint32_t real_hz     = kStartHz;
    uint8_t  madctl      = 0x48;
    bool     inverted    = true;  // the init sequence turns inversion on
    bool     display_on  = true;
} g_state;

// ---- Patterns -----------------------------------------------------------------------------------------------------

// Colour bands: wrong colours or a missing band point to the colour order (b) or inversion (i).
void pattern_bands() {
    constexpr uint16_t kBands[4] = {kRed, kGreen, kBlue, kWhite};
    for (int y = 0; y < kSize; ++y)
        line_h(0, y, kSize, kBands[y * 4 / kSize]);
    circle(kCenter, kCenter, kCenter - 1, 2, kBlack);
}

void pattern_solid_red() {
    fill(kRed);
}
void pattern_solid_green() {
    fill(kGreen);
}
void pattern_solid_blue() {
    fill(kBlue);
}
void pattern_solid_white() {
    fill(kWhite);
}
void pattern_solid_black() {
    fill(kBlack);
}

// Grey, red, green and blue ramps: banding or a stuck colour channel shows up here.
void pattern_gradient() {
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const uint8_t level = static_cast<uint8_t>(x * 255 / (kSize - 1));
            uint16_t      color;
            switch (y * 4 / kSize) {
                case 0: color = rgb(level, level, level); break;
                case 1: color = rgb(level, 0, 0); break;
                case 2: color = rgb(0, level, 0); break;
                default: color = rgb(0, 0, level); break;
            }
            put_pixel(x, y, color);
        }
    }
}

void pattern_checker() {
    for (int y = 0; y < kSize; ++y)
        for (int x = 0; x < kSize; ++x)
            put_pixel(x, y, ((x / 8 + y / 8) & 1) ? kWhite : kBlack);
}

// One-pixel columns: the classic way to see SPI data corruption (coloured vertical lines, noise) at high speed.
void pattern_columns() {
    for (int x = 0; x < kSize; ++x)
        line_v(x, 0, kSize, (x & 1) ? kWhite : kBlack);
}

void pattern_rows() {
    for (int y = 0; y < kSize; ++y)
        line_h(0, y, kSize, (y & 1) ? kWhite : kBlack);
}

// Circles and a crosshair: shows the true visible area and any dead strip or cut-off edge (the old module had one).
void pattern_geometry() {
    fill(kBlack);
    circle(kCenter, kCenter, kCenter - 1, 3, kGreen);
    for (int radius = 30; radius < kCenter - 3; radius += 30)
        circle(kCenter, kCenter, radius, 1, kGrey);
    line_h(0, kCenter, kSize, kWhite);
    line_v(kCenter, 0, kSize, kWhite);
    fill_rect(kCenter - 2, 2, 5, 5, kYellow);  // top, bottom, left, right ticks
    fill_rect(kCenter - 2, kSize - 7, 5, 5, kYellow);
    fill_rect(2, kCenter - 2, 5, 5, kYellow);
    fill_rect(kSize - 7, kCenter - 2, 5, 5, kYellow);
}

// A big F with TOP / L / R: tells mirrored or rotated output (press m) from the correct picture.
void pattern_orientation() {
    fill(kBlack);
    circle(kCenter, kCenter, kCenter - 1, 2, kGrey);
    draw_text_centered(kCenter, 22, 3, kYellow, "TOP");
    draw_text(24, kCenter - 10, 3, kWhite, "L");
    draw_text(kSize - 24 - 15, kCenter - 10, 3, kWhite, "R");
    draw_text_centered(kCenter, 100, 10, kWhite, "F");
}

// R on red, G on green, B on blue: if a letter does not match its colour, red and blue are swapped (press b).
void pattern_color_order() {
    const int third = kSize / 3;
    fill_rect(0, 0, third, kSize, kRed);
    fill_rect(third, 0, third, kSize, kGreen);
    fill_rect(2 * third, 0, kSize - 2 * third, kSize, kBlue);
    draw_text_centered(third / 2, 100, 5, kBlack, "R");
    draw_text_centered(kCenter, 100, 5, kBlack, "G");
    draw_text_centered(kSize - third / 2, 100, 5, kBlack, "B");
    circle(kCenter, kCenter, kCenter - 1, 2, kBlack);
}

// Current settings, so a photo of the display documents the test.
void pattern_info();

struct Pattern {
    const char* name;
    void (*draw)();
};
const Pattern kPatterns[] = {
    {"colour bands", pattern_bands},       {"solid red", pattern_solid_red},
    {"solid green", pattern_solid_green},  {"solid blue", pattern_solid_blue},
    {"solid white", pattern_solid_white},  {"solid black", pattern_solid_black},
    {"gradients", pattern_gradient},       {"checkerboard 8px", pattern_checker},
    {"1px columns", pattern_columns},      {"1px rows", pattern_rows},
    {"geometry", pattern_geometry},        {"orientation", pattern_orientation},
    {"colour order", pattern_color_order}, {"info", pattern_info},
};
constexpr int kPatternCount = sizeof(kPatterns) / sizeof(kPatterns[0]);

void pattern_info() {
    fill(kBlack);
    circle(kCenter, kCenter, kCenter - 1, 2, kGrey);
    char line[24];
    draw_text_centered(kCenter, 40, 2, kYellow, "GC9A01 TEST");
    std::snprintf(line, sizeof(line), "SPI %lu MHZ", static_cast<unsigned long>((g_state.real_hz + 500000) / 1000000));
    draw_text_centered(kCenter, 80, 2, kWhite, line);
    std::snprintf(line, sizeof(line), "MADCTL %02X", g_state.madctl);
    draw_text_centered(kCenter, 105, 2, kWhite, line);
    draw_text_centered(kCenter, 130, 2, kWhite, g_state.inverted ? "INVERT ON" : "INVERT OFF");
    std::snprintf(line, sizeof(line), "PATTERN %d/%d", g_state.pattern + 1, kPatternCount);
    draw_text_centered(kCenter, 155, 2, kWhite, line);
    draw_text_centered(kCenter, 190, 1, kGrey, "N P A + - I M B D U");
}

void show_pattern() {
    kPatterns[g_state.pattern].draw();
    present();
    std::printf("pattern %d/%d: %s | SPI %lu Hz | MADCTL 0x%02X | invert %s\n", g_state.pattern + 1, kPatternCount,
                kPatterns[g_state.pattern].name, static_cast<unsigned long>(g_state.real_hz), g_state.madctl,
                g_state.inverted ? "on" : "off");
}

// ---- Commands -----------------------------------------------------------------------------------------------------

void send_madctl() {
    gc9a01::raw_command(0x36, &g_state.madctl, 1);  // MADCTL only changes how RAM is WRITTEN: redraw afterwards
}

void print_help() {
    std::printf(
        "\nGC9A01 LCD test. Keys (send them from a serial terminal):\n"
        "  n / space  next pattern (stops the automatic cycle)    p  previous pattern    a  automatic cycle on/off\n"
        "  +  -       faster / slower SPI (starts at 4 MHz)\n"
        "  i  invert colours      m  scan direction (4 values)     b  swap red/blue (BGR bit)\n"
        "  d  display off/on      r  redraw                        u  reboot into the USB bootloader\n"
        "  h  this help\n"
        "Pins: DC=GP%d CS=GP%d SCK=GP%d MOSI=GP%d RST=GP%d (src/config.h)\n\n",
        cfg::kLcdPinDc, cfg::kLcdPinCs, cfg::kLcdPinSck, cfg::kLcdPinMosi, cfg::kLcdPinRst);
}

void change_speed(int step) {
    int next = g_state.speed_index + step;
    if (next < 0) next = 0;
    if (next >= kSpeedCount) next = kSpeedCount - 1;
    g_state.speed_index = next;
    g_state.real_hz     = gc9a01::set_spi_hz(kSpeedsHz[next]);
    show_pattern();  // redraw at the new speed: corruption (coloured lines, noise) means "too fast for these wires"
}

void handle_key(int key) {
    switch (key) {
        case 'n':
        case ' ':
            g_state.auto_cycle = false;
            g_state.pattern    = (g_state.pattern + 1) % kPatternCount;
            show_pattern();
            break;
        case 'p':
            g_state.auto_cycle = false;
            g_state.pattern    = (g_state.pattern + kPatternCount - 1) % kPatternCount;
            show_pattern();
            break;
        case 'a':
            g_state.auto_cycle = !g_state.auto_cycle;
            std::printf("automatic cycle %s\n", g_state.auto_cycle ? "on" : "off");
            break;
        case '+':
        case '=': change_speed(+1); break;
        case '-':
        case '_': change_speed(-1); break;
        case 'i':
            g_state.inverted = !g_state.inverted;
            gc9a01::raw_command(g_state.inverted ? 0x21 : 0x20);
            show_pattern();
            break;
        case 'm': {
            int index = 0;
            for (int orientation = 0; orientation < 4; ++orientation)
                if ((kOrientations[orientation] & ~kMadctlBgrBit) == (g_state.madctl & ~kMadctlBgrBit))
                    index = orientation;
            const uint8_t next = kOrientations[(index + 1) % 4];
            g_state.madctl     = static_cast<uint8_t>((next & ~kMadctlBgrBit) | (g_state.madctl & kMadctlBgrBit));
            send_madctl();
            show_pattern();
            break;
        }
        case 'b':
            g_state.madctl ^= kMadctlBgrBit;
            send_madctl();
            show_pattern();
            break;
        case 'd':
            g_state.display_on = !g_state.display_on;
            gc9a01::raw_command(g_state.display_on ? 0x29 : 0x28);
            std::printf("display %s\n", g_state.display_on ? "on" : "off");
            break;
        case 'r': show_pattern(); break;
        case 'u':
            std::printf("rebooting into the bootloader: the RPI-RP2 drive appears\n");
            sleep_ms(100);
            reset_usb_boot(0, 0);
            break;
        case 'h':
        case '?': print_help(); break;
        default: break;
    }
}

}  // namespace

int main() {
    stdio_init_all();  // USB serial; nothing waits for a terminal to be attached

    gpio_init(cfg::kHeartbeatLedPin);
    gpio_set_dir(cfg::kHeartbeatLedPin, GPIO_OUT);
    gpio_init(cfg::kEncoderPinSw);  // optional: the encoder button also goes to the next pattern
    gpio_set_dir(cfg::kEncoderPinSw, GPIO_IN);
    gpio_pull_up(cfg::kEncoderPinSw);

    gc9a01::init();
    g_state.real_hz = gc9a01::set_spi_hz(kStartHz);
    gc9a01::set_rotation(0);     // MADCTL 0x48, the value g_state.madctl starts with
    gc9a01::set_backlight(100);  // no BL pin on this module: this switches the panel on
    show_pattern();

    uint32_t next_cycle      = to_ms_since_boot(get_absolute_time()) + kAutoCycleMs;
    uint32_t next_blink      = 0;
    bool     led             = false;
    bool     button_was_down = false;
    for (;;) {
        const uint32_t now = to_ms_since_boot(get_absolute_time());

        const int key = getchar_timeout_us(0);
        if (key != PICO_ERROR_TIMEOUT) handle_key(key);

        const bool button_down = !gpio_get(cfg::kEncoderPinSw);
        if (button_down && !button_was_down) handle_key('n');
        button_was_down = button_down;

        if (g_state.auto_cycle && static_cast<int32_t>(now - next_cycle) >= 0) {
            next_cycle      = now + kAutoCycleMs;
            g_state.pattern = (g_state.pattern + 1) % kPatternCount;
            show_pattern();
        }
        if (static_cast<int32_t>(now - next_blink) >= 0) {  // alive indicator
            next_blink = now + 500;
            led        = !led;
            gpio_put(cfg::kHeartbeatLedPin, led);
        }
        sleep_ms(2);
    }
}
