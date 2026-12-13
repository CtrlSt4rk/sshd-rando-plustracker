#include "tracker_model.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace sshd {

namespace {

ReqNode parse_req_node(const json::Value *v) {
    ReqNode node;
    if (!v || !v->is_object()) {
        return node;
    }
    const auto *op_val = v->get("op");
    if (!op_val || !op_val->is_string()) {
        return node;
    }
    const std::string &op = op_val->as_string();
    if (op == "true") {
        node.op = ReqOp::True;
    } else if (op == "false") {
        node.op = ReqOp::False;
    } else if (op == "and" || op == "or") {
        node.op = (op == "and") ? ReqOp::And : ReqOp::Or;
        if (const auto *args = v->get("args"); args && args->is_array()) {
            node.children.reserve(args->arr_val.size());
            for (const auto &child : args->arr_val) {
                node.children.push_back(parse_req_node(&child));
            }
        }
    } else if (op == "item") {
        node.op = ReqOp::Item;
        if (const auto *item = v->get("item"); item) {
            node.text = item->as_string();
        }
        if (const auto *cnt = v->get("count"); cnt) {
            node.count = static_cast<int>(cnt->as_int(1));
        } else {
            node.count = 1;
        }
    } else if (op == "wallet") {
        node.op = ReqOp::Wallet;
        if (const auto *cap = v->get("capacity"); cap) {
            node.count = static_cast<int>(cap->as_int(300));
        }
    } else if (op == "crystals") {
        node.op = ReqOp::Crystals;
        if (const auto *cnt = v->get("count"); cnt) {
            node.count = static_cast<int>(cnt->as_int(0));
        }
    } else if (op == "note") {
        node.op = ReqOp::Note;
        if (const auto *nm = v->get("name"); nm) {
            node.text = nm->as_string();
        }
        if (const auto *sub = v->get("req"); sub) {
            node.children.push_back(parse_req_node(sub));
        }
    }
    return node;
}

void read_string_array(const json::Value *arr, std::vector<std::string> &out) {
    if (!arr || !arr->is_array()) {
        return;
    }
    out.reserve(arr->arr_val.size());
    for (const auto &elem : arr->arr_val) {
        if (elem.is_string()) {
            out.push_back(elem.as_string());
        }
    }
}

void read_int_array(const json::Value *arr, std::vector<int> &out) {
    if (!arr || !arr->is_array()) {
        return;
    }
    out.reserve(arr->arr_val.size());
    for (const auto &elem : arr->arr_val) {
        if (elem.is_number()) {
            out.push_back(static_cast<int>(elem.as_int()));
        }
    }
}

}  // namespace

bool TrackerModel::load_from_file(const char *path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    return load_from_json(ss.str());
}

bool TrackerModel::load_from_json(std::string_view json_text) {
    json::Value root;
    if (!json::parse(json_text, root) || !root.is_object()) {
        return false;
    }

    const auto *meta_obj = root.get("meta");
    if (!meta_obj || !meta_obj->is_object()) {
        return false;
    }

    SeedMeta new_meta;
    if (const auto *v = meta_obj->get("rando_version")) new_meta.rando_version = v->as_string();
    if (const auto *v = meta_obj->get("seed")) new_meta.seed = v->as_string();
    if (const auto *v = meta_obj->get("hash")) new_meta.hash = v->as_string();
    if (const auto *v = meta_obj->get("setting_string")) new_meta.setting_string = v->as_string();
    if (const auto *v = meta_obj->get("language")) new_meta.language = v->as_string();
    if (const auto *v = meta_obj->get("empty_unrequired_dungeons")) {
        new_meta.empty_unrequired_dungeons = v->as_bool();
    }
    if (const auto *v = meta_obj->get("spoiler_included")) {
        new_meta.spoiler_included = v->as_bool();
    }
    read_string_array(meta_obj->get("required_dungeons"), new_meta.required_dungeons);

    if (const auto *sym = meta_obj->get("symbols_v101"); sym && sym->is_object()) {
        if (const auto *v = sym->get("file_mgr")) new_meta.symbols.file_mgr = v->as_u64(new_meta.symbols.file_mgr);
        if (const auto *v = sym->get("storyflag_mgr")) new_meta.symbols.storyflag_mgr = v->as_u64(new_meta.symbols.storyflag_mgr);
        if (const auto *v = sym->get("itemflag_mgr")) new_meta.symbols.itemflag_mgr = v->as_u64(new_meta.symbols.itemflag_mgr);
        if (const auto *v = sym->get("sceneflag_mgr")) new_meta.symbols.sceneflag_mgr = v->as_u64(new_meta.symbols.sceneflag_mgr);
        if (const auto *v = sym->get("dungeonflag_mgr")) new_meta.symbols.dungeonflag_mgr = v->as_u64(new_meta.symbols.dungeonflag_mgr);
        if (const auto *v = sym->get("current_stage_name")) new_meta.symbols.current_stage_name = v->as_u64(new_meta.symbols.current_stage_name);
        if (const auto *v = sym->get("storyflag_definitions")) new_meta.symbols.storyflag_definitions = v->as_u64(new_meta.symbols.storyflag_definitions);
        if (const auto *v = sym->get("save_fa_offset")) new_meta.symbols.save_fa_offset = static_cast<uint32_t>(v->as_u64(new_meta.symbols.save_fa_offset));
        if (const auto *v = sym->get("save_fa_storyflags_offset")) new_meta.symbols.save_fa_storyflags_offset = static_cast<uint32_t>(v->as_u64(new_meta.symbols.save_fa_storyflags_offset));
        if (const auto *v = sym->get("save_fa_itemflags_offset")) new_meta.symbols.save_fa_itemflags_offset = static_cast<uint32_t>(v->as_u64(new_meta.symbols.save_fa_itemflags_offset));
        if (const auto *v = sym->get("save_fa_dungeonflags_offset")) new_meta.symbols.save_fa_dungeonflags_offset = static_cast<uint32_t>(v->as_u64(new_meta.symbols.save_fa_dungeonflags_offset));
        if (const auto *v = sym->get("save_fa_sceneflags_offset")) new_meta.symbols.save_fa_sceneflags_offset = static_cast<uint32_t>(v->as_u64(new_meta.symbols.save_fa_sceneflags_offset));
        if (const auto *v = sym->get("save_fa_tboxflags_offset")) new_meta.symbols.save_fa_tboxflags_offset = static_cast<uint32_t>(v->as_u64(new_meta.symbols.save_fa_tboxflags_offset));
    }

    std::vector<ItemDef> new_items;
    if (const auto *items_arr = root.get("items"); items_arr && items_arr->is_array()) {
        new_items.reserve(items_arr->arr_val.size());
        for (const auto &entry : items_arr->arr_val) {
            if (!entry.is_object()) continue;
            ItemDef item;
            if (const auto *v = entry.get("name")) item.name = v->as_string();
            if (const auto *v = entry.get("pretty_name")) item.pretty_name = v->as_string();
            if (const auto *v = entry.get("starting_count")) item.starting_count = static_cast<int>(v->as_int(0));
            if (const auto *ram = entry.get("ram"); ram && ram->is_object()) {
                read_int_array(ram->get("itemflags"), item.itemflags);
                read_int_array(ram->get("storyflags"), item.storyflags);
                if (const auto *df = ram->get("dungeonflag"); df && df->is_object()) {
                    item.dungeonflag.valid = true;
                    if (const auto *si = df->get("scene_index")) item.dungeonflag.scene_index = static_cast<int>(si->as_int());
                    if (const auto *fl = df->get("flag")) item.dungeonflag.flag = static_cast<int>(fl->as_int());
                }
                if (const auto *cnt = ram->get("counter"); cnt && cnt->is_object()) {
                    item.counter.valid = true;
                    if (const auto *id = cnt->get("id")) item.counter.id = static_cast<int>(id->as_int());
                    if (const auto *st = cnt->get("step")) item.counter.step = static_cast<int>(st->as_int(1));
                    if (const auto *mx = cnt->get("max")) item.counter.max_count = static_cast<int>(mx->as_int(0));
                    if (const auto *sk = cnt->get("is_small_key")) item.counter.is_small_key = sk->as_bool();
                }
            }
            new_items.push_back(std::move(item));
        }
    }

    std::vector<AreaDef> new_areas;
    std::unordered_map<std::string, size_t> new_area_index;
    if (const auto *areas_arr = root.get("areas"); areas_arr && areas_arr->is_array()) {
        new_areas.reserve(areas_arr->arr_val.size());
        for (const auto &entry : areas_arr->arr_val) {
            if (!entry.is_object()) continue;
            AreaDef area;
            if (const auto *v = entry.get("name")) area.name = v->as_string();
            if (const auto *v = entry.get("parent"); v && v->is_string()) area.parent = v->as_string();
            if (const auto *v = entry.get("type"); v && v->is_string()) area.type = v->as_string();
            if (const auto *v = entry.get("entrance"); v && v->is_string()) area.entrance = v->as_string();
            read_string_array(entry.get("children"), area.children);
            new_area_index[area.name] = new_areas.size();
            new_areas.push_back(std::move(area));
        }
    }

    std::vector<LocationDef> new_locations;
    if (const auto *locs_arr = root.get("locations"); locs_arr && locs_arr->is_array()) {
        new_locations.reserve(locs_arr->arr_val.size());
        for (const auto &entry : locs_arr->arr_val) {
            if (!entry.is_object()) continue;
            LocationDef loc;
            if (const auto *v = entry.get("id")) loc.id = static_cast<int>(v->as_int());
            if (const auto *v = entry.get("name")) loc.name = v->as_string();
            read_string_array(entry.get("areas"), loc.areas);
            read_string_array(entry.get("types"), loc.types);
            if (const auto *v = entry.get("excluded")) loc.excluded = v->as_bool();
            if (const auto *v = entry.get("progression")) loc.progression = v->as_bool(true);
            loc.requirement = parse_req_node(entry.get("requirement"));
            if (const auto *v = entry.get("requirement_text")) loc.requirement_text = v->as_string();
            read_string_array(entry.get("patch_paths"), loc.patch_paths);
            if (const auto *cf = entry.get("custom_flag"); cf && cf->is_object()) {
                loc.custom_flag.valid = true;
                if (const auto *sp = cf->get("space")) loc.custom_flag.is_dungeon_space = (sp->as_string() == "dungeon");
                if (const auto *si = cf->get("scene_index")) loc.custom_flag.scene_index = static_cast<int>(si->as_int());
                if (const auto *fl = cf->get("flag")) loc.custom_flag.flag = static_cast<int>(fl->as_int());
            }
            if (const auto *v = entry.get("spoiler_item"); v && v->is_string()) {
                loc.spoiler_item = v->as_string();
            }
            new_locations.push_back(std::move(loc));
        }
    }

    std::vector<EntranceDef> new_entrances;
    if (const auto *ents_arr = root.get("entrances"); ents_arr && ents_arr->is_array()) {
        new_entrances.reserve(ents_arr->arr_val.size());
        for (const auto &entry : ents_arr->arr_val) {
            if (!entry.is_object()) continue;
            EntranceDef ent;
            if (const auto *v = entry.get("name")) ent.name = v->as_string();
            if (const auto *v = entry.get("alias")) ent.alias = v->as_string();
            if (const auto *v = entry.get("type")) ent.type = v->as_string();
            if (const auto *v = entry.get("decoupled")) ent.decoupled = v->as_bool();
            ent.requirement = parse_req_node(entry.get("requirement"));
            if (const auto *v = entry.get("replaces"); v && v->is_string()) ent.replaces = v->as_string();
            new_entrances.push_back(std::move(ent));
        }
    }

    meta_ = std::move(new_meta);
    items_ = std::move(new_items);
    areas_ = std::move(new_areas);
    area_index_ = std::move(new_area_index);
    locations_ = std::move(new_locations);
    entrances_ = std::move(new_entrances);
    loaded_ = true;

    reset_manual_state();
    return true;
}

void TrackerModel::reset_manual_state() {
    manual_items_.clear();
    ram_items_.clear();
    ram_total_crystals_ = -1;
    manual_checked_.clear();
    ram_checked_.clear();

    for (const auto &item : items_) {
        if (item.starting_count > 0) {
            manual_items_[item.name] = item.starting_count;
        }
    }
}

void TrackerModel::apply_ram_snapshot(const RamSnapshotState &snap) {
    if (!snap.connected) {
        return;
    }
    ram_items_ = snap.item_counts;
    ram_total_crystals_ = snap.total_gratitude_crystals;
    ram_checked_ = snap.checked_location_ids;
}

int TrackerModel::get_item_count(const std::string &name) const {
    int m = 0;
    if (auto it = manual_items_.find(name); it != manual_items_.end()) {
        m = it->second;
    }
    int r = 0;
    if (auto it = ram_items_.find(name); it != ram_items_.end()) {
        r = it->second;
    }
    return std::max(m, r);
}

void TrackerModel::set_manual_item_count(const std::string &name, int count) {
    manual_items_[name] = std::max(0, count);
}

void TrackerModel::cycle_manual_item(const std::string &name, int max_count) {
    int cur = get_item_count(name);
    int next = (cur >= max_count) ? 0 : (cur + 1);
    manual_items_[name] = next;
}

bool TrackerModel::is_location_checked(int loc_id) const {
    if (auto it = manual_checked_.find(loc_id); it != manual_checked_.end() && it->second) {
        return true;
    }
    if (auto it = ram_checked_.find(loc_id); it != ram_checked_.end() && it->second) {
        return true;
    }
    return false;
}

void TrackerModel::toggle_manual_location(int loc_id) {
    manual_checked_[loc_id] = !is_location_checked(loc_id);
}

void TrackerModel::set_manual_location(int loc_id, bool checked) {
    manual_checked_[loc_id] = checked;
}

int TrackerModel::wallet_capacity() const {
    int prog = get_item_count("Progressive Wallet");
    int extra = get_item_count("Extra Wallet");
    int base = 300;
    switch (prog) {
        case 0: base = 300; break;
        case 1: base = 500; break;
        case 2: base = 1000; break;
        case 3: base = 5000; break;
        default: base = 9000; break;
    }
    return base + extra * 300;
}

int TrackerModel::total_gratitude_crystals() const {
    int manual_total = get_item_count("Gratitude Crystal") + (get_item_count("Gratitude Crystal Pack") * 5);
    return std::max(manual_total, ram_total_crystals_);
}

bool TrackerModel::eval_requirement(const ReqNode &req) const {
    switch (req.op) {
        case ReqOp::True:
            return true;
        case ReqOp::False:
            return false;
        case ReqOp::And:
            for (const auto &child : req.children) {
                if (!eval_requirement(child)) {
                    return false;
                }
            }
            return true;
        case ReqOp::Or:
            for (const auto &child : req.children) {
                if (eval_requirement(child)) {
                    return true;
                }
            }
            return false;
        case ReqOp::Item:
            return get_item_count(req.text) >= req.count;
        case ReqOp::Wallet:
            return wallet_capacity() >= req.count;
        case ReqOp::Crystals:
            return total_gratitude_crystals() >= req.count;
        case ReqOp::Note:
            return req.children.empty() ? false : eval_requirement(req.children[0]);
    }
    return false;
}

bool TrackerModel::is_location_in_logic(const LocationDef &loc) const {
    return eval_requirement(loc.requirement);
}

bool TrackerModel::is_entrance_in_logic(const EntranceDef &ent) const {
    return eval_requirement(ent.requirement);
}

const AreaDef *TrackerModel::find_area(const std::string &name) const {
    auto it = area_index_.find(name);
    if (it == area_index_.end()) {
        return nullptr;
    }
    return &areas_[it->second];
}

void TrackerModel::collect_descendant_areas(const std::string &area_name,
                                            std::vector<std::string> &out) const {
    out.push_back(area_name);
    const AreaDef *area = find_area(area_name);
    if (!area) {
        return;
    }
    for (const auto &child : area->children) {
        collect_descendant_areas(child, out);
    }
}

void TrackerModel::get_area_counts(const std::string &area_name,
                                   int &out_available_in_logic,
                                   int &out_unchecked_total,
                                   int &out_total,
                                   bool include_excluded) const {
    out_available_in_logic = 0;
    out_unchecked_total = 0;
    out_total = 0;

    std::vector<std::string> target_areas;
    collect_descendant_areas(area_name, target_areas);

    for (const auto &loc : locations_) {
        if (!loc.progression || (!include_excluded && loc.excluded)) {
            continue;
        }
        bool matches = false;
        for (const auto &la : loc.areas) {
            if (std::find(target_areas.begin(), target_areas.end(), la) != target_areas.end()) {
                matches = true;
                break;
            }
        }
        if (!matches) {
            continue;
        }
        out_total++;
        if (!is_location_checked(loc.id)) {
            out_unchecked_total++;
            if (is_location_in_logic(loc)) {
                out_available_in_logic++;
            }
        }
    }
}

std::vector<const LocationDef *> TrackerModel::get_area_locations(const std::string &area_name,
                                                                  bool include_children) const {
    std::vector<std::string> target_areas;
    if (include_children) {
        collect_descendant_areas(area_name, target_areas);
    } else {
        target_areas.push_back(area_name);
    }

    std::vector<const LocationDef *> result;
    for (const auto &loc : locations_) {
        if (!loc.progression) {
            continue;
        }
        for (const auto &la : loc.areas) {
            if (std::find(target_areas.begin(), target_areas.end(), la) != target_areas.end()) {
                result.push_back(&loc);
                break;
            }
        }
    }
    return result;
}

bool TrackerModel::save_manual_state(const char *path) const {
    std::ofstream ofs(path, std::ios::trunc);
    if (!ofs.is_open()) {
        return false;
    }
    ofs << "seed=" << meta_.seed << "\n";
    for (const auto &[name, count] : manual_items_) {
        if (count > 0) {
            ofs << "I\t" << name << "\t" << count << "\n";
        }
    }
    for (const auto &[loc_id, checked] : manual_checked_) {
        if (checked) {
            ofs << "L\t" << loc_id << "\n";
        }
    }
    return true;
}

bool TrackerModel::load_manual_state(const char *path) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        return false;
    }
    std::string line;
    if (!std::getline(ifs, line)) {
        return false;
    }
    if (line != ("seed=" + meta_.seed)) {
        return false;
    }
    manual_items_.clear();
    manual_checked_.clear();
    while (std::getline(ifs, line)) {
        if (line.size() < 3) continue;
        if (line[0] == 'I' && line[1] == '\t') {
            auto tab2 = line.find('\t', 2);
            if (tab2 == std::string::npos) continue;
            std::string name = line.substr(2, tab2 - 2);
            int count = std::atoi(line.substr(tab2 + 1).c_str());
            if (count > 0) {
                manual_items_[name] = count;
            }
        } else if (line[0] == 'L' && line[1] == '\t') {
            int loc_id = std::atoi(line.substr(2).c_str());
            manual_checked_[loc_id] = true;
        }
    }
    return true;
}

}  // namespace sshd
