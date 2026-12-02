// Unit tests for storage/icon_store (slots, replace, remove, power-loss behaviour) and protocol/base64.
#include <cstring>
#include <string>
#include <vector>

#include "protocol/base64.h"
#include "ram_icon_flash.h"
#include "storage/icon_store.h"
#include "test_util.h"

using namespace icons;

static std::vector<uint8_t> pixels(size_t count, uint8_t seed) {
    std::vector<uint8_t> out(count);
    for (size_t index = 0; index < count; ++index)
        out[index] = static_cast<uint8_t>(seed + index * 7);
    return out;
}

static void put_and_find_round_trip() {
    RamFlash  flash;
    IconStore store(flash);
    CHECK_EQ(store.free_slots(), 32);
    const auto data = pixels(48 * 48, 1);
    CHECK(store.put("logo", Format::Mask, 48, 48, data.data(), data.size()));
    View view;
    CHECK(store.find("logo", &view));
    CHECK(std::strcmp(view.id, "logo") == 0);
    CHECK(view.format == Format::Mask);
    CHECK_EQ(view.width, 48);
    CHECK_EQ(view.height, 48);
    CHECK_EQ(view.size, 2304);
    CHECK(std::memcmp(view.data, data.data(), data.size()) == 0);
    CHECK_EQ(store.free_slots(), 31);
    CHECK(!store.find("other", &view));
}

static void color_icons_hold_three_bytes_per_pixel() {
    RamFlash   flash;
    IconStore  store(flash);
    const auto data = pixels(48 * 48 * 3, 9);
    CHECK(store.put("pic", Format::Color, 48, 48, data.data(), data.size()));
    View view;
    CHECK(store.find("pic", &view));
    CHECK_EQ(view.size, 6912);
    CHECK(std::memcmp(view.data, data.data(), data.size()) == 0);
    CHECK(reinterpret_cast<uintptr_t>(view.data) % 4 == 0);  // LVGL wants aligned pixel data
}

static void sizes_ids_and_formats_are_validated() {
    RamFlash   flash;
    IconStore  store(flash);
    const auto data = pixels(48 * 48 * 3, 0);
    CHECK(!store.put("a", Format::Mask, 48, 48, data.data(), 100));      // wrong size
    CHECK(!store.put("a", Format::Color, 48, 48, data.data(), 2304));    // wrong size for Color
    CHECK(!store.put("a", Format::Mask, 49, 48, data.data(), 49 * 48));  // too large
    CHECK(!store.put("a", Format::Mask, 0, 48, data.data(), 0));
    CHECK(!store.put("A", Format::Mask, 8, 8, data.data(), 64));  // uppercase
    CHECK(!store.put("", Format::Mask, 8, 8, data.data(), 64));
    CHECK(!store.put("thirteen_char", Format::Mask, 8, 8, data.data(), 64));
    CHECK(!store.put("a b", Format::Mask, 8, 8, data.data(), 64));
    CHECK(!store.put("a", static_cast<Format>(9), 8, 8, data.data(), 64));
    CHECK(store.put("a-b_9", Format::Mask, 8, 8, data.data(), 64));
    CHECK(store.put("twelve_chars", Format::Mask, 8, 8, data.data(), 64));
    CHECK(is_valid_id("x", 1));
    CHECK(!is_valid_id("x!", 2));
}

static void replacing_keeps_one_icon_per_id() {
    RamFlash   flash;
    IconStore  store(flash);
    const auto first  = pixels(64, 1);
    const auto second = pixels(64, 50);
    CHECK(store.put("x", Format::Mask, 8, 8, first.data(), 64));
    CHECK(store.put("x", Format::Mask, 8, 8, second.data(), 64));
    CHECK_EQ(store.free_slots(), 31);
    View view;
    CHECK(store.find("x", &view));
    CHECK(std::memcmp(view.data, second.data(), 64) == 0);
    View all[4];
    CHECK_EQ(store.list(all, 4), 1);
}

static void remove_frees_the_slot() {
    RamFlash   flash;
    IconStore  store(flash);
    const auto data = pixels(64, 1);
    CHECK(store.put("x", Format::Mask, 8, 8, data.data(), 64));
    CHECK(store.remove("x"));
    CHECK(!store.remove("x"));
    View view;
    CHECK(!store.find("x", &view));
    CHECK_EQ(store.free_slots(), 32);
    CHECK(store.put("y", Format::Mask, 8, 8, data.data(), 64));  // the freed slot is reusable (erased first)
    CHECK(store.find("y", &view));
}

static void a_full_store_refuses_new_ids_but_replaces_existing_ones() {
    RamFlash   flash;
    IconStore  store(flash);
    const auto data = pixels(64, 3);
    for (int icon = 0; icon < 32; ++icon) {
        const std::string id = "i" + std::to_string(icon);
        CHECK(store.put(id.c_str(), Format::Mask, 8, 8, data.data(), 64));
    }
    CHECK_EQ(store.free_slots(), 0);
    CHECK(!store.put("new", Format::Mask, 8, 8, data.data(), 64));
    const auto other = pixels(64, 77);
    CHECK(store.put("i5", Format::Mask, 8, 8, other.data(), 64));  // in place
    View view;
    CHECK(store.find("i5", &view));
    CHECK(std::memcmp(view.data, other.data(), 64) == 0);
    CHECK_EQ(store.free_slots(), 0);
}

// A write cut anywhere leaves either no icon or the previous one, never a broken one.
static void power_loss_never_leaves_a_half_icon() {
    const auto old_data = pixels(48 * 48, 1);
    const auto new_data = pixels(48 * 48, 90);
    for (int cut = 0; cut < 14; ++cut) {
        RamFlash  flash;
        IconStore store(flash);
        CHECK(store.put("x", Format::Mask, 48, 48, old_data.data(), old_data.size()));
        flash.programs_left = cut;
        store.put("x", Format::Mask, 48, 48, new_data.data(), new_data.size());
        flash.programs_left = -1;
        IconStore after(flash);
        View      view;
        if (after.find("x", &view)) {
            const bool is_old = std::memcmp(view.data, old_data.data(), old_data.size()) == 0;
            const bool is_new = std::memcmp(view.data, new_data.data(), new_data.size()) == 0;
            CHECK(is_old || is_new);
        }
    }
    // a first write cut at any point leaves no icon at all, or a complete one
    for (int cut = 0; cut < 14; ++cut) {
        RamFlash  flash;
        IconStore store(flash);
        flash.programs_left = cut;
        const bool done     = store.put("x", Format::Mask, 48, 48, new_data.data(), new_data.size());
        flash.programs_left = -1;
        View       view;
        const bool found = IconStore(flash).find("x", &view);
        CHECK_EQ(found, done);
        if (found) CHECK(std::memcmp(view.data, new_data.data(), new_data.size()) == 0);
    }
}

static void generation_counts_changes() {
    RamFlash       flash;
    IconStore      store(flash);
    const auto     data  = pixels(64, 1);
    const uint32_t start = store.generation();
    store.put("x", Format::Mask, 8, 8, data.data(), 64);
    CHECK_EQ(store.generation(), start + 1);
    store.remove("x");
    CHECK_EQ(store.generation(), start + 2);
    store.put("bad id", Format::Mask, 8, 8, data.data(), 64);  // refused: no change
    CHECK_EQ(store.generation(), start + 2);
}

static void base64_round_trip_and_errors() {
    const uint8_t input[] = {0, 1, 2, 3, 250, 251, 252, 253, 254, 255};
    for (size_t length = 0; length <= sizeof(input); ++length) {
        char         text[32];
        const size_t chars = base64::encode(input, length, text, sizeof(text));
        CHECK_EQ(chars, base64::encoded_length(length));
        uint8_t out[16];
        CHECK_EQ(base64::decode(text, chars, out, sizeof(out)), static_cast<int>(length));
        CHECK(std::memcmp(out, input, length) == 0);
    }
    uint8_t out[8];
    CHECK_EQ(base64::decode("TWFu", 4, out, sizeof(out)), 3);  // "Man"
    CHECK(std::memcmp(out, "Man", 3) == 0);
    CHECK_EQ(base64::decode("TQ==", 4, out, sizeof(out)), 1);
    CHECK_EQ(base64::decode("TQ=", 3, out, sizeof(out)), -1);   // length
    CHECK_EQ(base64::decode("T!==", 4, out, sizeof(out)), -1);  // alphabet
    CHECK_EQ(base64::decode("=QQQ", 4, out, sizeof(out)), -1);  // padding in front
    CHECK_EQ(base64::decode("TQ=Q", 4, out, sizeof(out)), -1);  // data after padding
    CHECK_EQ(base64::decode("TWFuTWFu", 8, out, 4), -1);        // does not fit
    char small[3];
    CHECK_EQ(base64::encode(input, 4, small, sizeof(small)), 0u);
}

int main() {
    put_and_find_round_trip();
    color_icons_hold_three_bytes_per_pixel();
    sizes_ids_and_formats_are_validated();
    replacing_keeps_one_icon_per_id();
    remove_frees_the_slot();
    a_full_store_refuses_new_ids_but_replaces_existing_ones();
    power_loss_never_leaves_a_half_icon();
    generation_counts_changes();
    base64_round_trip_and_errors();
    return test_failures();
}
