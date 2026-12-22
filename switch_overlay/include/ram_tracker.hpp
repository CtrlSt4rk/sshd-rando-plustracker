#pragma once

#include "tracker_model.hpp"

#include <cstdint>
#include <vector>

namespace sshd {

static constexpr uint64_t kSshdTitleId = 0x01002DA013484000ULL;

struct FlagDefinition {
    uint8_t index;
    uint8_t shift_mask;
};

struct RawRamBuffers {
    bool valid = false;
    std::string current_stage;

    // Committed save arrays from FILE_MGR.FA
    uint16_t storyflags[128]{};
    uint16_t itemflags[64]{};
    uint16_t dungeonflags[26][8]{};
    uint16_t sceneflags[26][8]{};
    uint8_t tboxflags[26][4]{};

    // Live uncommitted overrides from FlagMgrs if available
    bool has_live_storyflags = false;
    uint16_t live_storyflags[128]{};
    bool has_live_itemflags = false;
    uint16_t live_itemflags[64]{};
    bool has_live_sceneflags = false;
    uint16_t live_sceneflags_scene = 0xFFFF;
    uint16_t live_sceneflags[8]{};

    // Flag definition tables: FlagDefinition { index, shift_mask }
    std::vector<FlagDefinition> storyflag_defs;
    std::vector<FlagDefinition> itemflag_defs;
};

// Pure decoder (unit-testable on host without libnx/dmntcht).
RamSnapshotState decode_ram_buffers(const TrackerModel &model, const RawRamBuffers &raw);

// Reads SSHD v1.0.1 process memory via Atmosphere dmnt:cht when running on Switch.
class RamTracker {
public:
    bool init();
    void exit();

    // Polls dmnt:cht if SSHD is running; returns false if unavailable/not running.
    bool poll(const TrackerModel &model, RamSnapshotState &out_snapshot);

    bool is_service_ready() const { return dmnt_ready_; }
    const std::string &last_status() const { return status_; }

private:
    bool dmnt_ready_ = false;
#ifdef __SWITCH__
    uint64_t cached_main_base_ = 0;
    int64_t discovered_flagdefs_offset_ = -1;
    std::vector<FlagDefinition> cached_storyflag_defs_;
    std::vector<FlagDefinition> cached_itemflag_defs_;
#endif
    std::string status_ = "Not initialized";

    bool ensure_flag_definitions(const SymbolsV101 &sym, uint64_t main_base);
};

}  // namespace sshd
