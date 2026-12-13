#pragma once

#include "json_lite.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace sshd {

enum class ReqOp : uint8_t {
    True,
    False,
    And,
    Or,
    Item,
    Wallet,
    Crystals,
    Note,
};

struct ReqNode {
    ReqOp op = ReqOp::False;
    std::string text;  // item name or note label
    int count = 0;     // item count, wallet capacity, or crystal count
    std::vector<ReqNode> children;
};

struct RamCounterDef {
    bool valid = false;
    int id = 0;
    int step = 1;
    int max_count = 0;
    bool is_small_key = false;
};

struct RamDungeonFlagDef {
    bool valid = false;
    int scene_index = 0;
    int flag = 0;
};

struct ItemDef {
    std::string name;
    std::string pretty_name;
    int starting_count = 0;
    std::vector<int> itemflags;
    std::vector<int> storyflags;
    RamDungeonFlagDef dungeonflag;
    RamCounterDef counter;
};

struct CustomFlagDef {
    bool valid = false;
    bool is_dungeon_space = false;
    int scene_index = 0;
    int flag = 0;
};

struct LocationDef {
    int id = 0;
    std::string name;
    std::vector<std::string> areas;
    std::vector<std::string> types;
    bool excluded = false;
    bool progression = true;
    ReqNode requirement;
    std::string requirement_text;
    std::vector<std::string> patch_paths;
    CustomFlagDef custom_flag;
    std::string spoiler_item;
};

struct AreaDef {
    std::string name;
    std::string parent;
    std::vector<std::string> children;
    std::string type;
    std::string entrance;
};

struct EntranceDef {
    std::string name;
    std::string alias;
    std::string type;
    bool decoupled = false;
    ReqNode requirement;
    std::string replaces;
};

struct SymbolsV101 {
    uint64_t file_mgr = 0x2BFDCC0;
    uint64_t storyflag_mgr = 0x18321F0;
    uint64_t itemflag_mgr = 0x1832168;
    uint64_t sceneflag_mgr = 0x1831EF8;
    uint64_t dungeonflag_mgr = 0x1832120;
    uint64_t current_stage_name = 0x2BFD8D8;
    uint64_t storyflag_definitions = 0x164DBD0;
    uint32_t save_fa_offset = 0x10;
    uint32_t save_fa_storyflags_offset = 0x08E4;
    uint32_t save_fa_itemflags_offset = 0x09E4;
    uint32_t save_fa_dungeonflags_offset = 0x0A64;
    uint32_t save_fa_sceneflags_offset = 0x1A64;
    uint32_t save_fa_tboxflags_offset = 0x2A64;
};

struct SeedMeta {
    std::string rando_version;
    std::string seed;
    std::string hash;
    std::string setting_string;
    std::string language;
    std::vector<std::string> required_dungeons;
    bool empty_unrequired_dungeons = false;
    bool spoiler_included = false;
    SymbolsV101 symbols;
};

struct RamSnapshotState {
    bool connected = false;
    bool game_running = false;
    std::string current_stage;
    std::unordered_map<std::string, int> item_counts;
    int total_gratitude_crystals = -1;
    std::unordered_map<int, bool> checked_location_ids;
};

class TrackerModel {
public:
    bool load_from_json(std::string_view json_text);
    bool load_from_file(const char *path);

    bool save_manual_state(const char *path) const;
    bool load_manual_state(const char *path);

    void reset_manual_state();
    void apply_ram_snapshot(const RamSnapshotState &snap);

    bool is_loaded() const { return loaded_; }
    const SeedMeta &meta() const { return meta_; }
    const std::vector<ItemDef> &items() const { return items_; }
    const std::vector<AreaDef> &areas() const { return areas_; }
    const std::vector<LocationDef> &locations() const { return locations_; }
    const std::vector<EntranceDef> &entrances() const { return entrances_; }

    int get_item_count(const std::string &name) const;
    void set_manual_item_count(const std::string &name, int count);
    void cycle_manual_item(const std::string &name, int max_count = 1);

    bool is_location_checked(int loc_id) const;
    void toggle_manual_location(int loc_id);
    void set_manual_location(int loc_id, bool checked);

    bool is_location_in_logic(const LocationDef &loc) const;
    bool is_entrance_in_logic(const EntranceDef &ent) const;
    bool eval_requirement(const ReqNode &req) const;

    int wallet_capacity() const;
    int total_gratitude_crystals() const;

    // Counts locations directly belonging to `area_name` (or its descendants).
    void get_area_counts(const std::string &area_name,
                         int &out_available_in_logic,
                         int &out_unchecked_total,
                         int &out_total,
                         bool include_excluded = false) const;

    std::vector<const LocationDef *> get_area_locations(const std::string &area_name,
                                                        bool include_children = false) const;

    const AreaDef *find_area(const std::string &name) const;

private:
    bool loaded_ = false;
    SeedMeta meta_;
    std::vector<ItemDef> items_;
    std::vector<AreaDef> areas_;
    std::vector<LocationDef> locations_;
    std::vector<EntranceDef> entrances_;
    std::unordered_map<std::string, size_t> area_index_;

    // Tracked state
    std::unordered_map<std::string, int> manual_items_;
    std::unordered_map<std::string, int> ram_items_;
    int ram_total_crystals_ = -1;
    std::unordered_map<int, bool> manual_checked_;
    std::unordered_map<int, bool> ram_checked_;

    void collect_descendant_areas(const std::string &area_name,
                                  std::vector<std::string> &out) const;
};

}  // namespace sshd
