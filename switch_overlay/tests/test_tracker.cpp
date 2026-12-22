#include "json_lite.hpp"
#include "ram_tracker.hpp"
#include "tracker_model.hpp"

#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>

static sshd::FlagDefinition make_def(uint8_t index, uint8_t shift, uint8_t width) {
    return sshd::FlagDefinition{index, static_cast<uint8_t>((shift << 4) | (width & 0x0F))};
}

int main(int argc, char **argv) {
    if (argc < 2) {
        std::cerr << "Usage: test_tracker <path/to/tracker_seed.json>\n";
        return 2;
    }

    // 1. Load real exported tracker_seed.json
    sshd::TrackerModel model;
    assert(model.load_from_file(argv[1]));
    assert(model.is_loaded());
    assert(!model.meta().seed.empty());
    assert(!model.areas().empty());
    assert(!model.locations().empty());

    // 2. Verify initial area counts (Root should have progression checks)
    int logic_before = 0, unchecked_before = 0, total = 0;
    model.get_area_counts("Root", logic_before, unchecked_before, total);
    assert(total > 100);
    assert(unchecked_before == total);
    assert(logic_before > 0);

    // 3. Verify wallet capacity & crystal math
    assert(model.wallet_capacity() == 300);
    model.set_manual_item_count("Progressive Wallet", 2);
    model.set_manual_item_count("Extra Wallet", 1);
    assert(model.wallet_capacity() == 1300);

    model.set_manual_item_count("Gratitude Crystal", 3);
    model.set_manual_item_count("Gratitude Crystal Pack", 2);
    assert(model.total_gratitude_crystals() == 13);

    // 4. Verify giving major progression items increases in-logic checks
    model.set_manual_item_count("Progressive Sword", 2);
    model.set_manual_item_count("Sailcloth", 1);
    model.set_manual_item_count("Clawshots", 1);
    model.set_manual_item_count("Bomb Bag", 1);
    int logic_after = 0, unchecked_after = 0, total_after = 0;
    model.get_area_counts("Root", logic_after, unchecked_after, total_after);
    assert(logic_after >= logic_before);

    // 5. Verify manual check toggling + persistence
    const int first_loc_id = model.locations().front().id;
    assert(!model.is_location_checked(first_loc_id));
    model.toggle_manual_location(first_loc_id);
    assert(model.is_location_checked(first_loc_id));
    assert(model.save_manual_state("/tmp/sshd_test_state.txt"));

    sshd::TrackerModel model2;
    assert(model2.load_from_file(argv[1]));
    assert(model2.load_manual_state("/tmp/sshd_test_state.txt"));
    assert(model2.is_location_checked(first_loc_id));
    assert(model2.wallet_capacity() == 1300);
    std::remove("/tmp/sshd_test_state.txt");

    // 6. Verify RAM buffer decoding (storyflags, dungeonflags, small keys, custom sceneflag, live override)
    sshd::RawRamBuffers raw;
    raw.valid = true;
    raw.current_stage = "F000";
    raw.storyflag_defs.assign(1000, sshd::FlagDefinition{0, 0});
    // Goddess's Harp = storyflag 9 -> word 1, bit 2
    raw.storyflag_defs[9] = make_def(1, 2, 1);
    raw.storyflags[1] |= (1u << 2);
    // Group of Tadtones = storyflag counter 953 -> word 0x53, shift 0, width 7
    raw.storyflag_defs[953] = make_def(0x53, 0, 7);
    raw.has_live_storyflags = true;
    std::copy(std::begin(raw.storyflags), std::end(raw.storyflags), std::begin(raw.live_storyflags));
    raw.live_storyflags[0x53] = 12;  // 12 tadtones uncommitted in FlagSpace

    // Skyview Temple (scene 11): Map (flag 2 -> bit 1), Boss Key (flag 12 -> bit 7), Small Keys (high nibble of [1])
    raw.dungeonflags[11][0] |= (1u << 1) | (1u << 7);
    raw.dungeonflags[11][1] = (2u << 4) | 1u;  // 2 obtained, 1 currently held

    // Find a location with a custom_flag and set its bit in raw.sceneflags/dungeonflags
    const sshd::LocationDef *custom_loc = nullptr;
    for (const auto &l : model2.locations()) {
        if (l.custom_flag.valid) {
            custom_loc = &l;
            break;
        }
    }
    assert(custom_loc != nullptr);
    const int upper = (custom_loc->custom_flag.flag & 0xF0) >> 4;
    const int lower = custom_loc->custom_flag.flag & 0x0F;
    if (custom_loc->custom_flag.is_dungeon_space) {
        raw.dungeonflags[custom_loc->custom_flag.scene_index][upper] |= (1u << lower);
    } else {
        raw.sceneflags[custom_loc->custom_flag.scene_index][upper] |= (1u << lower);
    }

    sshd::RamSnapshotState snap = sshd::decode_ram_buffers(model2, raw);
    assert(snap.connected);
    assert(snap.item_counts["Goddess's Harp"] == 1);
    assert(snap.item_counts["Group of Tadtones"] == 12);
    assert(snap.item_counts["Skyview Temple Map"] == 1);
    assert(snap.item_counts["Skyview Temple Boss Key"] == 1);
    assert(snap.item_counts["Skyview Temple Small Key"] == 2);
    assert(snap.checked_location_ids[custom_loc->id]);

    model2.apply_ram_snapshot(snap);
    assert(model2.get_item_count("Goddess's Harp") == 1);
    assert(model2.get_item_count("Group of Tadtones") == 12);
    assert(model2.get_item_count("Skyview Temple Small Key") == 2);
    assert(model2.is_location_checked(custom_loc->id));

    std::cout << "All C++ tracker tests passed! ("
              << model.locations().size() << " locations, "
              << "initial in-logic=" << logic_before << ", "
              << "after-items in-logic=" << logic_after << ")\n";
    return 0;
}
