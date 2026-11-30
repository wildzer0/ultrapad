/**
 * @file gc9a01.cpp
 * @brief See gc9a01.h.
 *
 * The init sequence is the widely used vendor sequence for 1.28" GC9A01 modules.
 * If colours look inverted or swapped on your module, adjust kMadctl / the INVON (0x21)
 * command below (see docs/test-hardware.md, display section).
 */
#include "ui/gc9a01.h"

#include "config.h"
#include <initializer_list>

#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

namespace gc9a01 {

namespace {

spi_inst_t* const kSpi = spi1;
// MADCTL bits: 0x80 MY, 0x40 MX, 0x08 BGR. Verified on the real panel: 0x08 came out mirrored
// horizontally, so rotation 0 sets MX; 180 degrees is MY instead.
constexpr uint8_t kMadctl0   = 0x48;
constexpr uint8_t kMadctl180 = 0x88;

int       g_dma  = -1;
FlushDone g_done = nullptr;
// True while a DMA pixel transfer owns the SPI bus. Any command sent in that window would be
// interleaved with the pixel data and corrupt it (or be lost), so cmd() waits for it to clear.
volatile bool g_busy = false;

inline void cs(bool level) {
    gpio_put(cfg::kLcdPinCs, level);
}
inline void dc(bool level) {
    gpio_put(cfg::kLcdPinDc, level);
}

// Command byte: DC low. SPI is switched to 8-bit frames for commands and parameters.
void write_cmd(uint8_t command) {
    spi_set_format(kSpi, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    cs(false);
    dc(false);
    spi_write_blocking(kSpi, &command, 1);
    cs(true);
}

// Parameter / small data bytes: DC high.
void write_data(const uint8_t* bytes, size_t length) {
    if (length == 0) return;
    cs(false);
    dc(true);
    spi_write_blocking(kSpi, bytes, length);
    cs(true);
}

void cmd(uint8_t command, std::initializer_list<uint8_t> data = {}) {
    while (g_busy)
        tight_loop_contents();  // never touch the bus during a pixel transfer
    write_cmd(command);
    if (data.size()) write_data(data.begin(), data.size());
}

// DMA finished: wait until the SPI FIFO really emptied, release CS, restore 8-bit frames, free the bus.
void dma_irq_handler() {
    dma_channel_acknowledge_irq0(g_dma);
    while (spi_is_busy(kSpi)) {
    }  // last bits still shifting out
    cs(true);
    spi_set_format(kSpi, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    g_busy = false;
    if (g_done) g_done();
}

// Column / row address window (CASET / RASET) that the next pixel data fills.
void set_window(int left, int top, int right, int bottom) {
    cmd(0x2A, {static_cast<uint8_t>(left >> 8), static_cast<uint8_t>(left), static_cast<uint8_t>(right >> 8),
               static_cast<uint8_t>(right)});
    cmd(0x2B, {static_cast<uint8_t>(top >> 8), static_cast<uint8_t>(top), static_cast<uint8_t>(bottom >> 8),
               static_cast<uint8_t>(bottom)});
}

}  // namespace

// Pins, SPI, backlight (if any), hardware reset, the vendor init sequence below, then DMA setup.
// The init sequence matches Adafruit_GC9A01A (minus the undocumented 0x70 line, which causes
// artefacts). If colours look wrong tweak kMadctl0 / the 0x21 inversion before anything else.
void init() {
    gpio_init(cfg::kLcdPinCs);
    gpio_set_dir(cfg::kLcdPinCs, GPIO_OUT);
    cs(true);
    gpio_init(cfg::kLcdPinDc);
    gpio_set_dir(cfg::kLcdPinDc, GPIO_OUT);
    gpio_init(cfg::kLcdPinRst);
    gpio_set_dir(cfg::kLcdPinRst, GPIO_OUT);

    spi_init(kSpi, cfg::kLcdSpiHz);
    gpio_set_function(cfg::kLcdPinSck, GPIO_FUNC_SPI);
    gpio_set_function(cfg::kLcdPinMosi, GPIO_FUNC_SPI);

    // Backlight PWM (off until the first frame is drawn). Skipped on modules without a BL pin.
    if (cfg::kLcdHasBacklightPin) {
        gpio_set_function(cfg::kLcdPinBacklight, GPIO_FUNC_PWM);
        const uint slice = pwm_gpio_to_slice_num(cfg::kLcdPinBacklight);
        pwm_set_wrap(slice, 999);
        pwm_set_gpio_level(cfg::kLcdPinBacklight, 0);
        pwm_set_enabled(slice, true);
    }

    // Hardware reset.
    gpio_put(cfg::kLcdPinRst, 1);
    sleep_ms(10);
    gpio_put(cfg::kLcdPinRst, 0);
    sleep_ms(10);
    gpio_put(cfg::kLcdPinRst, 1);
    sleep_ms(120);

    // Vendor init sequence.
    cmd(0xEF);
    cmd(0xEB, {0x14});
    cmd(0xFE);
    cmd(0xEF);
    cmd(0xEB, {0x14});
    cmd(0x84, {0x40});
    cmd(0x85, {0xFF});
    cmd(0x86, {0xFF});
    cmd(0x87, {0xFF});
    cmd(0x88, {0x0A});
    cmd(0x89, {0x21});
    cmd(0x8A, {0x00});
    cmd(0x8B, {0x80});
    cmd(0x8C, {0x01});
    cmd(0x8D, {0x01});
    cmd(0x8E, {0xFF});
    cmd(0x8F, {0xFF});
    cmd(0xB6, {0x00, 0x00});
    cmd(0x36, {kMadctl0});
    cmd(0x3A, {0x05});  // 16 bits per pixel
    cmd(0x90, {0x08, 0x08, 0x08, 0x08});
    cmd(0xBD, {0x06});
    cmd(0xBC, {0x00});
    cmd(0xFF, {0x60, 0x01, 0x04});
    cmd(0xC3, {0x13});
    cmd(0xC4, {0x13});
    cmd(0xC9, {0x22});
    cmd(0xBE, {0x11});
    cmd(0xE1, {0x10, 0x0E});
    cmd(0xDF, {0x21, 0x0C, 0x02});
    cmd(0xF0, {0x45, 0x09, 0x08, 0x08, 0x26, 0x2A});
    cmd(0xF1, {0x43, 0x70, 0x72, 0x36, 0x37, 0x6F});
    cmd(0xF2, {0x45, 0x09, 0x08, 0x08, 0x26, 0x2A});
    cmd(0xF3, {0x43, 0x70, 0x72, 0x36, 0x37, 0x6F});
    cmd(0xED, {0x1B, 0x0B});
    cmd(0xAE, {0x77});
    cmd(0xCD, {0x63});
    // 0x70 (vendor boilerplate) removed: Adafruit_GC9A01A drops it because users reported artefacts.
    cmd(0xE8, {0x34});
    cmd(0x62, {0x18, 0x0D, 0x71, 0xED, 0x70, 0x70, 0x18, 0x0F, 0x71, 0xEF, 0x70, 0x70});
    cmd(0x63, {0x18, 0x11, 0x71, 0xF1, 0x70, 0x70, 0x18, 0x13, 0x71, 0xF3, 0x70, 0x70});
    cmd(0x64, {0x28, 0x29, 0xF1, 0x01, 0xF1, 0x00, 0x07});
    cmd(0x66, {0x3C, 0x00, 0xCD, 0x67, 0x45, 0x45, 0x10, 0x00, 0x00, 0x00});
    cmd(0x67, {0x00, 0x3C, 0x00, 0x00, 0x00, 0x01, 0x54, 0x10, 0x32, 0x98});
    cmd(0x74, {0x10, 0x85, 0x80, 0x00, 0x00, 0x4E, 0x00});
    cmd(0x98, {0x3E, 0x07});
    cmd(0x35);  // tearing effect line on
    cmd(0x21);  // display inversion on (this panel is "inverted" by default)
    cmd(0x11);  // sleep out
    sleep_ms(120);
    // Display stays off until the first frame is drawn (set_backlight > 0 switches it on):
    // without a BL pin the backlight is always lit, so this hides the RAM garbage at power-up.
    if (cfg::kLcdHasBacklightPin) cmd(0x29);
    sleep_ms(20);

    // DMA channel for pixel data.
    g_dma                         = dma_claim_unused_channel(true);
    dma_channel_config dma_config = dma_channel_get_default_config(g_dma);
    channel_config_set_transfer_data_size(&dma_config, DMA_SIZE_16);
    channel_config_set_dreq(&dma_config, spi_get_dreq(kSpi, true));
    channel_config_set_read_increment(&dma_config, true);
    channel_config_set_write_increment(&dma_config, false);
    dma_channel_configure(g_dma, &dma_config, &spi_get_hw(kSpi)->dr, nullptr, 0, false);
    dma_channel_set_irq0_enabled(g_dma, true);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_irq_handler);
    irq_set_enabled(DMA_IRQ_0, true);
}

uint32_t set_spi_hz(uint32_t hz) {
    while (g_busy)
        tight_loop_contents();  // never change the clock in the middle of a pixel transfer
    return spi_set_baudrate(kSpi, hz);
}

void raw_command(uint8_t command, const uint8_t* params, size_t count) {
    while (g_busy)
        tight_loop_contents();
    write_cmd(command);
    write_data(params, count);
}

// MADCTL: scan direction. NOTE it only changes how data is WRITTEN: after a change the screen must be redrawn.
void set_rotation(uint16_t degrees) {
    cmd(0x36, {degrees == 180 ? kMadctl180 : kMadctl0});
}

void set_backlight(uint8_t percent) {
    if (!cfg::kLcdHasBacklightPin) {
        // No BL pin: the only "off" is blanking the panel (the glow of the backlight remains).
        static int8_t is_on = -1;  // unknown until the first call
        const int8_t  want  = percent > 0 ? 1 : 0;
        if (want != is_on) {
            is_on = want;
            cmd(want ? 0x29 : 0x28);  // display on / display off
        }
        return;
    }
    if (percent > 100) percent = 100;
    // Quadratic curve: perceived brightness is closer to linear.
    const uint32_t level = static_cast<uint32_t>(percent) * percent * 1000 / 10000;
    pwm_set_gpio_level(cfg::kLcdPinBacklight, level > 999 ? 999 : level);
}

/** Draws the diagnostic pattern into display RAM using the current MADCTL scan direction. */
static void draw_test_pattern() {
    static uint16_t    row[kWidth];
    constexpr uint16_t kBands[4] = {0xF800, 0x07E0, 0x001F, 0xFFFF};  // R, G, B, white (RGB565)
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            uint16_t color = kBands[y * 4 / kHeight];
            if (x == 0 || y == 0 || x == kWidth - 1 || y == kHeight - 1) color = 0xFFFF;  // border
            if (x < 24 && y < 24) color = 0xFFFF;                                         // corner marker
            row[x] = color;
        }
        flush(0, y, kWidth - 1, y, row, nullptr);
        while (g_busy)
            tight_loop_contents();
    }
}

void self_test() {
    set_backlight(100);  // sends "display on"
    // Cycle the scan direction every 3 s and redraw (MADCTL only changes how RAM is WRITTEN, so
    // the picture must be redrawn): the corner marker jumps to another corner. A defect that
    // follows the picture is a firmware/RAM problem; one that stays on the same physical spot of
    // the glass is a panel/flex problem.
    constexpr uint8_t kOrient[4] = {0x48, 0x08, 0x88, 0xC8};
    for (int band_index = 0;; band_index = (band_index + 1) % 4) {
        cmd(0x36, {kOrient[band_index]});
        draw_test_pattern();
        sleep_ms(3000);
    }
}

// Send an RGB565 strip by DMA in 16-bit SPI frames (so no byte swapping is needed). Returns at once;
// `done` is called from the DMA interrupt. Commands wait for g_busy so they never interleave.
void flush(int left, int top, int right, int bottom, const uint16_t* pixels, FlushDone done) {
    g_done = done;
    set_window(left, top, right, bottom);
    write_cmd(0x2C);  // memory write
    g_busy               = true;
    const uint32_t count = static_cast<uint32_t>(right - left + 1) * static_cast<uint32_t>(bottom - top + 1);
    spi_set_format(kSpi, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    cs(false);
    dc(true);
    dma_channel_set_read_addr(g_dma, pixels, false);
    dma_channel_set_trans_count(g_dma, count, true);  // starts the transfer
}

}  // namespace gc9a01
