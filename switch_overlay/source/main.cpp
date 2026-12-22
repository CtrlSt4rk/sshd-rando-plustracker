#include <tesla.hpp>

#include "ram_tracker.hpp"
#include "tracker_model.hpp"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr const char *kSeedPathPrimary = "sdmc:/switch/sshd-rando/tracker_seed.json";
constexpr const char *kSeedPathFallback = "sdmc:/atmosphere/contents/01002DA013484000/tracker_seed.json";
constexpr const char *kStatePath = "sdmc:/switch/sshd-rando/tracker_state.txt";

struct TrackerContext {
    sshd::TrackerModel model;
    sshd::RamTracker ram;
    bool visible = false;
    bool ram_auto_sync = true;
    uint32_t frame_counter = 0;
    std::string loaded_path;

    void reload_seed() {
        loaded_path.clear();
        if (model.load_from_file(kSeedPathPrimary)) {
            loaded_path = kSeedPathPrimary;
        } else if (model.load_from_file(kSeedPathFallback)) {
            loaded_path = kSeedPathFallback;
        }
        if (model.is_loaded()) {
            model.load_manual_state(kStatePath);
            sync_ram_once();
        }
    }

    void sync_ram_once() {
        if (!model.is_loaded() || !ram_auto_sync) {
            return;
        }
        sshd::RamSnapshotState snap;
        if (ram.poll(model, snap)) {
            model.apply_ram_snapshot(snap);
        }
    }
};

std::string format_counts(int in_logic, int unchecked, int total) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%d/%d (%d)", in_logic, unchecked, total);
    return std::string(buf);
}

class LocationDetailGui : public tsl::Gui {
public:
    LocationDetailGui(std::shared_ptr<TrackerContext> ctx, int loc_id)
        : ctx_(std::move(ctx)), loc_id_(loc_id) {}

    tsl::elm::Element *createUi() override {
        const sshd::LocationDef *loc = find_loc();
        auto *frame = new tsl::elm::OverlayFrame(
            loc ? loc->name : "Location",
            loc && !loc->areas.empty() ? loc->areas[0] : "Check Details");
        auto *list = new tsl::elm::List();

        if (!loc) {
            list->addItem(new tsl::elm::ListItem("Location not found"));
            frame->setContent(list);
            return frame;
        }

        const bool checked = ctx_->model.is_location_checked(loc->id);
        const bool in_logic = ctx_->model.is_location_in_logic(*loc);

        auto *toggle_item = new tsl::elm::ListItem(
            "Status",
            checked ? "Checked" : (in_logic ? "In Logic" : "Out of Logic"));
        toggle_item->setClickListener([this, toggle_item](u64 keys) {
            if (keys & HidNpadButton_A) {
                ctx_->model.toggle_manual_location(loc_id_);
                ctx_->model.save_manual_state(kStatePath);
                const sshd::LocationDef *cur = find_loc();
                const bool now_checked = ctx_->model.is_location_checked(loc_id_);
                const bool now_logic = cur ? ctx_->model.is_location_in_logic(*cur) : false;
                toggle_item->setValue(now_checked ? "Checked" : (now_logic ? "In Logic" : "Out of Logic"));
                return true;
            }
            return false;
        });
        list->addItem(toggle_item);

        list->addItem(new tsl::elm::CategoryHeader("Requirements"));
        list->addItem(new tsl::elm::ListItem(
            loc->requirement_text.empty() ? "Nothing" : loc->requirement_text));

        if (!loc->spoiler_item.empty()) {
            list->addItem(new tsl::elm::CategoryHeader("Spoiler"));
            list->addItem(new tsl::elm::ListItem("Contains", loc->spoiler_item));
        }

        frame->setContent(list);
        return frame;
    }

private:
    std::shared_ptr<TrackerContext> ctx_;
    int loc_id_;

    const sshd::LocationDef *find_loc() const {
        for (const auto &l : ctx_->model.locations()) {
            if (l.id == loc_id_) return &l;
        }
        return nullptr;
    }
};

class LocationsGui : public tsl::Gui {
public:
    enum class Filter { Unchecked, InLogicOnly, All };

    LocationsGui(std::shared_ptr<TrackerContext> ctx, std::string area_name, bool include_children)
        : ctx_(std::move(ctx)), area_name_(std::move(area_name)), include_children_(include_children) {}

    tsl::elm::Element *createUi() override {
        auto *frame = new tsl::elm::OverlayFrame(area_name_, filter_label());
        list_ = new tsl::elm::List();
        rebuild_list();
        frame->setContent(list_);
        return frame;
    }

    bool handleInput(u64 keysDown,
                     u64 keysHeld,
                     const HidTouchState &touchPos,
                     HidAnalogStickState joyStickPosLeft,
                     HidAnalogStickState joyStickPosRight) override {
        if (keysDown & HidNpadButton_X) {
            switch (filter_) {
                case Filter::Unchecked: filter_ = Filter::InLogicOnly; break;
                case Filter::InLogicOnly: filter_ = Filter::All; break;
                case Filter::All: filter_ = Filter::Unchecked; break;
            }
            rebuild_list();
            return true;
        }
        return tsl::Gui::handleInput(keysDown, keysHeld, touchPos, joyStickPosLeft, joyStickPosRight);
    }

private:
    std::shared_ptr<TrackerContext> ctx_;
    std::string area_name_;
    bool include_children_;
    Filter filter_ = Filter::Unchecked;
    tsl::elm::List *list_ = nullptr;

    const char *filter_label() const {
        switch (filter_) {
            case Filter::Unchecked: return "Unchecked (X: Filter)";
            case Filter::InLogicOnly: return "In Logic Only (X: Filter)";
            case Filter::All: return "All Checks (X: Filter)";
        }
        return "";
    }

    void rebuild_list() {
        if (!list_) return;
        list_->clear();

        auto locs = ctx_->model.get_area_locations(area_name_, include_children_);
        int shown = 0;
        for (const auto *loc : locs) {
            const bool checked = ctx_->model.is_location_checked(loc->id);
            const bool in_logic = ctx_->model.is_location_in_logic(*loc);
            if (filter_ == Filter::Unchecked && checked) continue;
            if (filter_ == Filter::InLogicOnly && (checked || !in_logic)) continue;

            std::string badge = checked ? "DONE" : (in_logic ? "LOGIC" : "OUT");
            if (loc->excluded && !checked) badge += "*";

            auto *row = new tsl::elm::ListItem(loc->name, badge);
            const int loc_id = loc->id;
            row->setClickListener([this, row, loc_id](u64 keys) {
                if (keys & HidNpadButton_A) {
                    ctx_->model.toggle_manual_location(loc_id);
                    ctx_->model.save_manual_state(kStatePath);
                    const bool now_checked = ctx_->model.is_location_checked(loc_id);
                    bool now_logic = false;
                    for (const auto &l : ctx_->model.locations()) {
                        if (l.id == loc_id) {
                            now_logic = ctx_->model.is_location_in_logic(l);
                            break;
                        }
                    }
                    row->setValue(now_checked ? "DONE" : (now_logic ? "LOGIC" : "OUT"));
                    return true;
                }
                if (keys & HidNpadButton_Y) {
                    tsl::changeTo<LocationDetailGui>(ctx_, loc_id);
                    return true;
                }
                return false;
            });
            list_->addItem(row);
            shown++;
        }

        if (shown == 0) {
            list_->addItem(new tsl::elm::ListItem("No checks match current filter"));
        } else {
            list_->addItem(new tsl::elm::CategoryHeader("A: Toggle Done | Y: Requirements | X: Filter"));
        }
    }
};

class AreasGui : public tsl::Gui {
public:
    AreasGui(std::shared_ptr<TrackerContext> ctx, std::string area_name)
        : ctx_(std::move(ctx)), area_name_(std::move(area_name)) {}

    tsl::elm::Element *createUi() override {
        auto *frame = new tsl::elm::OverlayFrame(area_name_, "In-Logic / Unchecked (Total)");
        auto *list = new tsl::elm::List();

        const sshd::AreaDef *area = ctx_->model.find_area(area_name_);
        if (!area) {
            list->addItem(new tsl::elm::ListItem("Area not found"));
            frame->setContent(list);
            return frame;
        }

        int self_logic = 0, self_unchecked = 0, self_total = 0;
        ctx_->model.get_area_counts(area_name_, self_logic, self_unchecked, self_total);

        if (area_name_ != "Root") {
            auto *all_btn = new tsl::elm::ListItem(
                "View Checks Here",
                format_counts(self_logic, self_unchecked, self_total));
            all_btn->setClickListener([this](u64 keys) {
                if (keys & HidNpadButton_A) {
                    tsl::changeTo<LocationsGui>(ctx_, area_name_, true);
                    return true;
                }
                return false;
            });
            list->addItem(all_btn);
        }

        if (!area->children.empty()) {
            list->addItem(new tsl::elm::CategoryHeader("Sub-Areas"));
            for (const auto &child_name : area->children) {
                int c_logic = 0, c_unchecked = 0, c_total = 0;
                ctx_->model.get_area_counts(child_name, c_logic, c_unchecked, c_total);
                const sshd::AreaDef *child = ctx_->model.find_area(child_name);
                const bool has_children = child && !child->children.empty();

                auto *row = new tsl::elm::ListItem(
                    child_name,
                    format_counts(c_logic, c_unchecked, c_total));
                row->setClickListener([this, child_name, has_children](u64 keys) {
                    if (keys & HidNpadButton_A) {
                        if (has_children) {
                            tsl::changeTo<AreasGui>(ctx_, child_name);
                        } else {
                            tsl::changeTo<LocationsGui>(ctx_, child_name, false);
                        }
                        return true;
                    }
                    return false;
                });
                list->addItem(row);
            }
        }

        frame->setContent(list);
        return frame;
    }

private:
    std::shared_ptr<TrackerContext> ctx_;
    std::string area_name_;
};

class InventoryGui : public tsl::Gui {
public:
    explicit InventoryGui(std::shared_ptr<TrackerContext> ctx) : ctx_(std::move(ctx)) {}

    tsl::elm::Element *createUi() override {
        auto *frame = new tsl::elm::OverlayFrame("Inventory", "A: Cycle manual count");
        auto *list = new tsl::elm::List();

        list->addItem(new tsl::elm::CategoryHeader("Summary"));
        list->addItem(new tsl::elm::ListItem("Wallet Capacity", std::to_string(ctx_->model.wallet_capacity())));
        list->addItem(new tsl::elm::ListItem("Gratitude Crystals", std::to_string(ctx_->model.total_gratitude_crystals())));

        list->addItem(new tsl::elm::CategoryHeader("Tracked Items"));
        for (const auto &item : ctx_->model.items()) {
            const int max_cnt = max_count_for(item);
            const int cur = ctx_->model.get_item_count(item.name);
            auto *row = new tsl::elm::ListItem(
                item.pretty_name.empty() ? item.name : item.pretty_name,
                max_cnt > 1 ? (std::to_string(cur) + "/" + std::to_string(max_cnt))
                            : (cur > 0 ? "Owned" : "No"));
            const std::string item_name = item.name;
            row->setClickListener([this, row, item_name, max_cnt](u64 keys) {
                if (keys & HidNpadButton_A) {
                    ctx_->model.cycle_manual_item(item_name, max_cnt);
                    ctx_->model.save_manual_state(kStatePath);
                    const int next = ctx_->model.get_item_count(item_name);
                    row->setValue(max_cnt > 1 ? (std::to_string(next) + "/" + std::to_string(max_cnt))
                                              : (next > 0 ? "Owned" : "No"));
                    return true;
                }
                return false;
            });
            list->addItem(row);
        }

        frame->setContent(list);
        return frame;
    }

private:
    std::shared_ptr<TrackerContext> ctx_;

    static int max_count_for(const sshd::ItemDef &item) {
        if (item.counter.valid && item.counter.max_count > 1) {
            return item.counter.max_count;
        }
        int sz = static_cast<int>(std::max(item.storyflags.size(), item.itemflags.size()));
        if (item.name == "Goddess's Harp" || item.name == "Stone of Trials" ||
            item.name == "Scrapper" || item.name == "Life Tree Seedling") {
            return 1;
        }
        return std::max(1, sz);
    }
};

class InfoListGui : public tsl::Gui {
public:
    enum class Mode { Dungeons, Entrances };

    InfoListGui(std::shared_ptr<TrackerContext> ctx, Mode mode)
        : ctx_(std::move(ctx)), mode_(mode) {}

    tsl::elm::Element *createUi() override {
        const char *title = (mode_ == Mode::Dungeons) ? "Required Dungeons" : "Shuffled Entrances";
        auto *frame = new tsl::elm::OverlayFrame(title, ctx_->model.meta().hash);
        auto *list = new tsl::elm::List();

        if (mode_ == Mode::Dungeons) {
            const auto &reqs = ctx_->model.meta().required_dungeons;
            if (reqs.empty()) {
                list->addItem(new tsl::elm::ListItem("None (or all optional)"));
            } else {
                for (const auto &d : reqs) {
                    list->addItem(new tsl::elm::ListItem(d, "Required"));
                }
            }
        } else {
            const auto &ents = ctx_->model.entrances();
            if (ents.empty()) {
                list->addItem(new tsl::elm::ListItem("No shuffled entrances"));
            } else {
                for (const auto &e : ents) {
                    const bool in_logic = ctx_->model.is_entrance_in_logic(e);
                    std::string val = e.replaces.empty() ? (in_logic ? "LOGIC" : "OUT") : e.replaces;
                    list->addItem(new tsl::elm::ListItem(e.alias.empty() ? e.name : e.alias, val));
                }
            }
        }

        frame->setContent(list);
        return frame;
    }

private:
    std::shared_ptr<TrackerContext> ctx_;
    Mode mode_;
};

class MainMenuGui : public tsl::Gui {
public:
    explicit MainMenuGui(std::shared_ptr<TrackerContext> ctx) : ctx_(std::move(ctx)) {}

    tsl::elm::Element *createUi() override {
        auto *frame = new tsl::elm::OverlayFrame("SSHD Rando Tracker", "v0.1.0");
        auto *list = new tsl::elm::List();

        if (!ctx_->model.is_loaded()) {
            list->addItem(new tsl::elm::CategoryHeader("Seed Not Found"));
            list->addItem(new tsl::elm::ListItem("Expected", kSeedPathPrimary));
            auto *retry = new tsl::elm::ListItem("Reload tracker_seed.json");
            retry->setClickListener([this](u64 keys) {
                if (keys & HidNpadButton_A) {
                    ctx_->reload_seed();
                    tsl::goBack();
                    return true;
                }
                return false;
            });
            list->addItem(retry);
            frame->setContent(list);
            return frame;
        }

        const auto &meta = ctx_->model.meta();
        list->addItem(new tsl::elm::CategoryHeader("Seed Info"));
        list->addItem(new tsl::elm::ListItem("Seed", meta.seed));
        list->addItem(new tsl::elm::ListItem("Hash", meta.hash));
        status_item_ = new tsl::elm::ListItem("Tracker Mode", ctx_->ram.last_status());
        list->addItem(status_item_);

        int root_logic = 0, root_unchecked = 0, root_total = 0;
        ctx_->model.get_area_counts("Root", root_logic, root_unchecked, root_total);

        list->addItem(new tsl::elm::CategoryHeader("Navigation"));
        areas_item_ = new tsl::elm::ListItem(
            "Regions & Checks",
            format_counts(root_logic, root_unchecked, root_total));
        areas_item_->setClickListener([this](u64 keys) {
            if (keys & HidNpadButton_A) {
                tsl::changeTo<AreasGui>(ctx_, "Root");
                return true;
            }
            return false;
        });
        list->addItem(areas_item_);

        auto *inv_item = new tsl::elm::ListItem("Inventory");
        inv_item->setClickListener([this](u64 keys) {
            if (keys & HidNpadButton_A) {
                tsl::changeTo<InventoryGui>(ctx_);
                return true;
            }
            return false;
        });
        list->addItem(inv_item);

        auto *dungeons_item = new tsl::elm::ListItem(
            "Required Dungeons",
            std::to_string(meta.required_dungeons.size()));
        dungeons_item->setClickListener([this](u64 keys) {
            if (keys & HidNpadButton_A) {
                tsl::changeTo<InfoListGui>(ctx_, InfoListGui::Mode::Dungeons);
                return true;
            }
            return false;
        });
        list->addItem(dungeons_item);

        auto *entrances_item = new tsl::elm::ListItem(
            "Entrances",
            std::to_string(ctx_->model.entrances().size()));
        entrances_item->setClickListener([this](u64 keys) {
            if (keys & HidNpadButton_A) {
                tsl::changeTo<InfoListGui>(ctx_, InfoListGui::Mode::Entrances);
                return true;
            }
            return false;
        });
        list->addItem(entrances_item);

        list->addItem(new tsl::elm::CategoryHeader("Controls"));
        auto *ram_toggle = new tsl::elm::ListItem(
            "Live RAM Auto-Track",
            ctx_->ram_auto_sync ? "ON" : "OFF");
        ram_toggle->setClickListener([this, ram_toggle](u64 keys) {
            if (keys & HidNpadButton_A) {
                ctx_->ram_auto_sync = !ctx_->ram_auto_sync;
                ram_toggle->setValue(ctx_->ram_auto_sync ? "ON" : "OFF");
                if (ctx_->ram_auto_sync) {
                    ctx_->sync_ram_once();
                }
                refresh_labels();
                return true;
            }
            return false;
        });
        list->addItem(ram_toggle);

        auto *reset_item = new tsl::elm::ListItem("Reset Manual Marks");
        reset_item->setClickListener([this](u64 keys) {
            if (keys & HidNpadButton_A) {
                ctx_->model.reset_manual_state();
                ctx_->model.save_manual_state(kStatePath);
                ctx_->sync_ram_once();
                refresh_labels();
                return true;
            }
            return false;
        });
        list->addItem(reset_item);

        frame->setContent(list);
        return frame;
    }

    void update() override {
        if (!ctx_->visible || !ctx_->ram_auto_sync) {
            return;
        }
        ctx_->frame_counter++;
        if ((ctx_->frame_counter % 30u) == 0u) {
            ctx_->sync_ram_once();
            refresh_labels();
        }
    }

private:
    std::shared_ptr<TrackerContext> ctx_;
    tsl::elm::ListItem *status_item_ = nullptr;
    tsl::elm::ListItem *areas_item_ = nullptr;

    void refresh_labels() {
        if (status_item_) {
            status_item_->setValue(ctx_->ram.last_status());
        }
        if (areas_item_ && ctx_->model.is_loaded()) {
            int root_logic = 0, root_unchecked = 0, root_total = 0;
            ctx_->model.get_area_counts("Root", root_logic, root_unchecked, root_total);
            areas_item_->setValue(format_counts(root_logic, root_unchecked, root_total));
        }
    }
};

class SshdTrackerOverlay : public tsl::Overlay {
public:
    void initServices() override {
        ctx_ = std::make_shared<TrackerContext>();
        ctx_->ram.init();
        ctx_->reload_seed();
    }

    void exitServices() override {
        if (ctx_) {
            if (ctx_->model.is_loaded()) {
                ctx_->model.save_manual_state(kStatePath);
            }
            ctx_->ram.exit();
        }
    }

    void onShow() override {
        if (ctx_) {
            ctx_->visible = true;
            ctx_->frame_counter = 0;
            if (!ctx_->model.is_loaded()) {
                ctx_->reload_seed();
            } else {
                ctx_->sync_ram_once();
            }
        }
    }

    void onHide() override {
        if (ctx_) {
            ctx_->visible = false;
            if (ctx_->model.is_loaded()) {
                ctx_->model.save_manual_state(kStatePath);
            }
        }
    }

    std::unique_ptr<tsl::Gui> loadInitialGui() override {
        return initially<MainMenuGui>(ctx_);
    }

private:
    std::shared_ptr<TrackerContext> ctx_;
};

}  // namespace

int main(int argc, char **argv) {
    return tsl::loop<SshdTrackerOverlay>(argc, argv);
}
