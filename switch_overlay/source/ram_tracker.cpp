#include "ram_tracker.hpp"

#include <algorithm>
#include <cstring>

#ifdef __SWITCH__
#include "dmntcht.h"
#endif

namespace sshd {

namespace {

#ifdef __SWITCH__
constexpr size_t kMaxStoryflagDefs = 1200;
constexpr size_t kMaxItemflagDefs = 600;
#endif

uint32_t read_flag_with_def(const uint16_t *words,
                            size_t word_count,
                            const std::vector<FlagDefinition> &defs,
                            int flag_id) {
    if (flag_id < 0 || static_cast<size_t>(flag_id) >= defs.size()) {
        return 0;
    }
    const FlagDefinition def = defs[static_cast<size_t>(flag_id)];
    if (def.index >= word_count) {
        return 0;
    }
    const uint8_t shift = def.shift_mask >> 4;
    const uint8_t width = def.shift_mask & 0x0F;
    if (width == 0 || shift >= 16) {
        return 0;
    }
    const uint32_t mask = (width >= 16) ? 0xFFFFu : ((1u << width) - 1u);
    return (words[def.index] >> shift) & mask;
}

bool read_global_sceneflag(const RawRamBuffers &raw, int scene_index, int flag) {
    if (scene_index < 0 || scene_index >= 26 || flag < 0 || flag >= 128) {
        return false;
    }
    const int upper = (flag & 0xF0) >> 4;
    const int lower = flag & 0x0F;
    if (upper >= 8) {
        return false;
    }
    if (raw.has_live_sceneflags && raw.live_sceneflags_scene == static_cast<uint16_t>(scene_index)) {
        if (((raw.live_sceneflags[upper] >> lower) & 1u) != 0) {
            return true;
        }
    }
    return ((raw.sceneflags[scene_index][upper] >> lower) & 1u) != 0;
}

bool read_global_dungeonflag(const RawRamBuffers &raw, int scene_index, int flag) {
    if (scene_index < 0 || scene_index >= 26 || flag < 0 || flag >= 128) {
        return false;
    }
    // Mirror handle_startflags() dungeonflag normalization in flag.rs:682-689
    int normalized = flag;
    if (normalized == 2 || normalized == 3 || normalized == 4) {
        normalized -= 1;
    } else if (normalized == 12) {
        normalized = 7;
    } else if (normalized == 16) {
        normalized = 8;
    }
    const int upper = (normalized & 0xF0) >> 4;
    const int lower = normalized & 0x0F;
    if (upper >= 8) {
        return false;
    }
    return ((raw.dungeonflags[scene_index][upper] >> lower) & 1u) != 0;
}

}  // namespace

RamSnapshotState decode_ram_buffers(const TrackerModel &model, const RawRamBuffers &raw) {
    RamSnapshotState out;
    if (!raw.valid) {
        return out;
    }
    out.connected = true;
    out.game_running = true;
    out.current_stage = raw.current_stage;

    const uint16_t *story_words = raw.has_live_storyflags ? raw.live_storyflags : raw.storyflags;
    const uint16_t *item_words = raw.has_live_itemflags ? raw.live_itemflags : raw.itemflags;

    for (const auto &item : model.items()) {
        int count = 0;

        // 1. Progressive / boolean storyflags (most reliable across items)
        if (!item.storyflags.empty() && !raw.storyflag_defs.empty()) {
            int sf_count = 0;
            for (int sf : item.storyflags) {
                if (read_flag_with_def(story_words, 128, raw.storyflag_defs, sf) != 0) {
                    sf_count++;
                }
            }
            // Note: tuple items like Goddess Harp / Scrapper / SoT set multiple storyflags for 1 item
            if (item.name == "Goddess's Harp" || item.name == "Stone of Trials" || item.name == "Scrapper") {
                if (sf_count > 0) count = std::max(count, 1);
            } else {
                count = std::max(count, sf_count);
            }
        }

        // 2. Itemflags (if ITEMFLAG_DEFINITIONS were resolved)
        if (!item.itemflags.empty() && !raw.itemflag_defs.empty()) {
            int if_count = 0;
            for (int fl : item.itemflags) {
                if (read_flag_with_def(item_words, 64, raw.itemflag_defs, fl) != 0) {
                    if_count++;
                }
            }
            if (item.name == "Life Tree Seedling") {
                if (if_count > 0) count = std::max(count, 1);
            } else {
                count = std::max(count, if_count);
            }
        }

        // 3. Dungeon Map / Boss Key dungeonflags
        if (item.dungeonflag.valid) {
            if (read_global_dungeonflag(raw, item.dungeonflag.scene_index, item.dungeonflag.flag)) {
                count = std::max(count, 1);
            }
        }

        // 4. Counters (Small Keys, Tadtones, Gratitude Crystals, Extra Wallets, Key Pieces, etc.)
        if (item.counter.valid) {
            int counter_val = 0;
            if (item.counter.is_small_key && item.counter.id >= 0 && item.counter.id < 26) {
                // High nibble of dungeonflags[scene][1] stores total obtained small keys.
                counter_val = static_cast<int>((raw.dungeonflags[item.counter.id][1] >> 4) & 0x0F);
            } else if (item.counter.id > 511 && !raw.storyflag_defs.empty()) {
                counter_val = static_cast<int>(
                    read_flag_with_def(story_words, 128, raw.storyflag_defs, item.counter.id));
            } else if (item.counter.id >= 0 && item.counter.id < 512 && !raw.itemflag_defs.empty()) {
                counter_val = static_cast<int>(
                    read_flag_with_def(item_words, 64, raw.itemflag_defs, item.counter.id));
            }

            if (item.name == "Gratitude Crystal" || item.name == "Gratitude Crystal Pack") {
                out.total_gratitude_crystals = std::max(out.total_gratitude_crystals, counter_val);
            } else if (item.counter.step > 0) {
                int derived = counter_val / item.counter.step;
                if (item.counter.max_count > 0) {
                    derived = std::min(derived, item.counter.max_count);
                }
                count = std::max(count, derived);
            }
        }

        if (count > 0) {
            out.item_counts[item.name] = count;
        }
    }

    // Check custom-flag locations directly against sceneflags/dungeonflags.
    for (const auto &loc : model.locations()) {
        if (!loc.custom_flag.valid) {
            continue;
        }
        bool set = loc.custom_flag.is_dungeon_space
                       ? read_global_dungeonflag(raw, loc.custom_flag.scene_index, loc.custom_flag.flag)
                       : read_global_sceneflag(raw, loc.custom_flag.scene_index, loc.custom_flag.flag);
        if (set) {
            out.checked_location_ids[loc.id] = true;
        }
    }

    return out;
}

bool RamTracker::init() {
#ifdef __SWITCH__
    Result rc = dmntchtInitialize();
    if (R_FAILED(rc)) {
        dmnt_ready_ = false;
        status_ = "dmnt:cht unavailable (manual mode)";
        return false;
    }
    dmnt_ready_ = true;
    status_ = "dmnt:cht ready";
    return true;
#else
    dmnt_ready_ = false;
    status_ = "Host build (no dmnt:cht)";
    return false;
#endif
}

void RamTracker::exit() {
#ifdef __SWITCH__
    if (dmnt_ready_) {
        dmntchtExit();
        dmnt_ready_ = false;
    }
#endif
}

bool RamTracker::ensure_flag_definitions(const SymbolsV101 &sym, uint64_t main_base) {
#ifdef __SWITCH__
    if (cached_main_base_ == main_base && !cached_storyflag_defs_.empty()) {
        return true;
    }
    cached_main_base_ = main_base;
    cached_storyflag_defs_.assign(kMaxStoryflagDefs, FlagDefinition{0, 0});
    cached_itemflag_defs_.clear();
    discovered_flagdefs_offset_ = -1;

    const uint64_t story_defs_addr = main_base + sym.storyflag_definitions;
    Result rc = dmntchtReadCheatProcessMemory(
        cached_storyflag_defs_.data(),
        story_defs_addr,
        cached_storyflag_defs_.size() * sizeof(FlagDefinition));
    if (R_FAILED(rc)) {
        cached_storyflag_defs_.clear();
        return false;
    }

    // Probe STORYFLAG_MGR (+0x18..+0x48) for `story_defs_addr` to locate the
    // FlagDefinition* field shared by ItemflagMgr.
    uint64_t mgr_words[10]{};
    if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(
            mgr_words, main_base + sym.storyflag_mgr, sizeof(mgr_words)))) {
        for (size_t i = 3; i < 10; i++) {
            if (mgr_words[i] == story_defs_addr) {
                discovered_flagdefs_offset_ = static_cast<int64_t>(i * sizeof(uint64_t));
                break;
            }
        }
    }

    if (discovered_flagdefs_offset_ >= 0) {
        uint64_t item_defs_addr = 0;
        if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(
                &item_defs_addr,
                main_base + sym.itemflag_mgr + static_cast<uint64_t>(discovered_flagdefs_offset_),
                sizeof(item_defs_addr))) &&
            item_defs_addr > main_base) {
            cached_itemflag_defs_.assign(kMaxItemflagDefs, FlagDefinition{0, 0});
            if (R_FAILED(dmntchtReadCheatProcessMemory(
                    cached_itemflag_defs_.data(),
                    item_defs_addr,
                    cached_itemflag_defs_.size() * sizeof(FlagDefinition)))) {
                cached_itemflag_defs_.clear();
            }
        }
    }
    return true;
#else
    (void)sym;
    (void)main_base;
    return false;
#endif
}

bool RamTracker::poll(const TrackerModel &model, RamSnapshotState &out_snapshot) {
#ifdef __SWITCH__
    if (!dmnt_ready_) {
        status_ = "dmnt:cht not initialized";
        return false;
    }

    bool has_proc = false;
    if (R_FAILED(dmntchtHasCheatProcess(&has_proc)) || !has_proc) {
        if (R_FAILED(dmntchtForceOpenCheatProcess())) {
            status_ = "Waiting for game process";
            return false;
        }
    }

    DmntCheatProcessMetadata meta{};
    if (R_FAILED(dmntchtGetCheatProcessMetadata(&meta))) {
        status_ = "Failed to read process metadata";
        return false;
    }

    if (meta.title_id != kSshdTitleId) {
        status_ = "SSHD not running (manual mode)";
        return false;
    }

    const uint64_t main_base = meta.main_nso_extents.base;
    const SymbolsV101 &sym = model.meta().symbols;
    ensure_flag_definitions(sym, main_base);

    RawRamBuffers raw;
    raw.storyflag_defs = cached_storyflag_defs_;
    raw.itemflag_defs = cached_itemflag_defs_;

    // Read current stage name (up to 16 chars)
    char stage_buf[16]{};
    if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(
            stage_buf, main_base + sym.current_stage_name, sizeof(stage_buf) - 1))) {
        stage_buf[15] = '\0';
        raw.current_stage = stage_buf;
    }

    const uint64_t fa_base = main_base + sym.file_mgr + sym.save_fa_offset;
    if (R_FAILED(dmntchtReadCheatProcessMemory(
            raw.storyflags, fa_base + sym.save_fa_storyflags_offset, sizeof(raw.storyflags)))) {
        status_ = "Failed reading SaveFile.storyflags";
        return false;
    }
    if (R_FAILED(dmntchtReadCheatProcessMemory(
            raw.itemflags, fa_base + sym.save_fa_itemflags_offset, sizeof(raw.itemflags)))) {
        status_ = "Failed reading SaveFile.itemflags";
        return false;
    }
    if (R_FAILED(dmntchtReadCheatProcessMemory(
            raw.dungeonflags, fa_base + sym.save_fa_dungeonflags_offset, sizeof(raw.dungeonflags)))) {
        status_ = "Failed reading SaveFile.dungeonflags";
        return false;
    }
    if (R_FAILED(dmntchtReadCheatProcessMemory(
            raw.sceneflags, fa_base + sym.save_fa_sceneflags_offset, sizeof(raw.sceneflags)))) {
        status_ = "Failed reading SaveFile.sceneflags";
        return false;
    }
    dmntchtReadCheatProcessMemory(
        raw.tboxflags, fa_base + sym.save_fa_tboxflags_offset, sizeof(raw.tboxflags));

    // Read live uncommitted FlagSpace arrays if pointers are populated.
    struct {
        uint64_t funcs;
        uint32_t sz1;
        uint32_t sz2;
        uint64_t flag_space_ptr;
    } flag_mgr{};
    struct {
        uint64_t flag_ptr;
        uint64_t static_flag_ptr;
        uint16_t flag_space_size;
        uint8_t pad[6];
    } flag_space{};

    if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(&flag_mgr, main_base + sym.storyflag_mgr, sizeof(flag_mgr))) &&
        flag_mgr.flag_space_ptr != 0 &&
        R_SUCCEEDED(dmntchtReadCheatProcessMemory(&flag_space, flag_mgr.flag_space_ptr, sizeof(flag_space))) &&
        flag_space.flag_ptr != 0) {
        if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(
                raw.live_storyflags, flag_space.flag_ptr, sizeof(raw.live_storyflags)))) {
            raw.has_live_storyflags = true;
        }
    }

    if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(&flag_mgr, main_base + sym.itemflag_mgr, sizeof(flag_mgr))) &&
        flag_mgr.flag_space_ptr != 0 &&
        R_SUCCEEDED(dmntchtReadCheatProcessMemory(&flag_space, flag_mgr.flag_space_ptr, sizeof(flag_space))) &&
        flag_space.flag_ptr != 0) {
        if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(
                raw.live_itemflags, flag_space.flag_ptr, sizeof(raw.live_itemflags)))) {
            raw.has_live_itemflags = true;
        }
    }

    struct {
        uint64_t sceneflags_flag_ptr;
        uint64_t sceneflags_static_ptr;
        uint16_t sceneflags_size;
        uint8_t pad0[6];
        uint8_t rest[0x28];
        uint16_t unk0;
        uint16_t sceneindex;
    } sceneflag_mgr{};
    if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(&sceneflag_mgr, main_base + sym.sceneflag_mgr, sizeof(sceneflag_mgr))) &&
        sceneflag_mgr.sceneflags_flag_ptr != 0) {
        if (R_SUCCEEDED(dmntchtReadCheatProcessMemory(
                raw.live_sceneflags, sceneflag_mgr.sceneflags_flag_ptr, sizeof(raw.live_sceneflags)))) {
            raw.has_live_sceneflags = true;
            raw.live_sceneflags_scene = sceneflag_mgr.sceneindex;
        }
    }

    raw.valid = true;
    out_snapshot = decode_ram_buffers(model, raw);
    status_ = raw.current_stage.empty()
                  ? "Connected to SSHD"
                  : ("Live RAM (" + raw.current_stage + ")");
    return true;
#else
    (void)model;
    (void)out_snapshot;
    status_ = "Host build";
    return false;
#endif
}

}  // namespace sshd
