import json
from pathlib import Path

from constants.asmconstants import SCENE_NAME_TO_SCENE_INDEX
from constants.itemconstants import (
    ITEM_COUNTS,
    ITEM_DUNGEONFLAGS,
    ITEM_ITEMFLAGS,
    ITEM_STORYFLAGS,
)
from constants.randoconstants import VERSION
from filepathconstants import TRACKER_AREAS_PATH
from logic.requirements import Requirement, RequirementType
from logic.tooltips.tooltips import pretty_name, print_req
from logic.world import World
from randomizer.setting_string import setting_string_from_config
from sslib.yaml import yaml_load

# Offsets relative to `main` NSO base (Ghidra base 0x7100000000) for SSHD v1.0.1.
MAIN_SYMBOLS_V101 = {
    "file_mgr": 0x2BFDCC0,
    "storyflag_mgr": 0x18321F0,
    "itemflag_mgr": 0x1832168,
    "sceneflag_mgr": 0x1831EF8,
    "dungeonflag_mgr": 0x1832120,
    "current_stage_name": 0x2BFD8D8,
    "storyflag_definitions": 0x164DBD0,
    "save_fa_offset": 0x10,
    "save_fa_storyflags_offset": 0x08E4,
    "save_fa_itemflags_offset": 0x09E4,
    "save_fa_dungeonflags_offset": 0x0A64,
    "save_fa_sceneflags_offset": 0x1A64,
    "save_fa_tboxflags_offset": 0x2A64,
}

CUSTOM_FLAG_SCENE_INDEXES = (6, 13, 16, 19)


def serialize_requirement(req: Requirement) -> dict:
    """Serialize a simplified Requirement AST into a compact JSON-friendly dict."""
    match req.type:
        case RequirementType.NOTHING:
            return {"op": "true"}
        case RequirementType.IMPOSSIBLE:
            return {"op": "false"}
        case RequirementType.AND:
            return {"op": "and", "args": [serialize_requirement(a) for a in req.args]}
        case RequirementType.OR:
            return {"op": "or", "args": [serialize_requirement(a) for a in req.args]}
        case RequirementType.ITEM:
            return {"op": "item", "item": req.args[0].name, "count": 1}
        case RequirementType.COUNT:
            return {"op": "item", "item": req.args[1].name, "count": int(req.args[0])}
        case RequirementType.WALLET_CAPACITY:
            return {"op": "wallet", "capacity": int(req.args[0])}
        case RequirementType.GRATITUDE_CRYSTALS:
            return {"op": "crystals", "count": int(req.args[0])}
        case RequirementType.TRACKER_NOTE:
            return {
                "op": "note",
                "name": str(req.args[2]),
                "req": serialize_requirement(req.args[1]),
            }
        case _:
            return {"op": "false"}


def _decode_custom_flag(custom_flag: int) -> dict | None:
    if custom_flag == 0x3FF:
        return None
    flag_bit = custom_flag & 0x7F
    slot = (custom_flag >> 7) & 0x3
    is_dungeon_space = bool((custom_flag >> 9) & 0x1)
    return {
        "raw": custom_flag,
        "space": "dungeon" if is_dungeon_space else "scene",
        "scene_index": CUSTOM_FLAG_SCENE_INDEXES[slot],
        "flag": flag_bit,
    }


def compute_custom_flag_assignments(world: World) -> dict[str, dict]:
    """Deterministically reproduce checkpatchhandler's custom_flag assignments."""
    custom_flags = [i for i in range(1024) if (i & 0x7F) != 0x7F]
    custom_flags.reverse()

    assignments: dict[str, dict] = {}
    for location in world.location_table.values():
        if "Custom Flag" in location.types:
            decoded = _decode_custom_flag(custom_flags.pop())
            if decoded is not None:
                assignments[location.name] = decoded
    return assignments


def _normalize_flag_spec(value) -> list[int]:
    if isinstance(value, (list, tuple)):
        return [int(v) for v in value]
    return [int(value)]


def _build_item_entry(item_name: str, starting_count: int) -> dict:
    itemflags = (
        _normalize_flag_spec(ITEM_ITEMFLAGS[item_name])
        if item_name in ITEM_ITEMFLAGS
        else []
    )
    storyflags = (
        _normalize_flag_spec(ITEM_STORYFLAGS[item_name])
        if item_name in ITEM_STORYFLAGS
        else []
    )

    dungeonflag = None
    if item_name in ITEM_DUNGEONFLAGS:
        scene_name, flag_bit = ITEM_DUNGEONFLAGS[item_name]
        dungeonflag = {
            "scene": scene_name,
            "scene_index": SCENE_NAME_TO_SCENE_INDEX[scene_name],
            "flag": int(flag_bit),
        }

    counter = None
    if item_name in ITEM_COUNTS:
        counter_id, step, maximum = ITEM_COUNTS[item_name]
        counter = {
            "id": int(counter_id),
            "step": int(step),
            "max": int(maximum),
            "is_small_key": item_name.endswith("Small Key"),
        }

    return {
        "name": item_name,
        "pretty_name": pretty_name(item_name, 1),
        "starting_count": int(starting_count),
        "ram": {
            "itemflags": itemflags,
            "storyflags": storyflags,
            "dungeonflag": dungeonflag,
            "counter": counter,
        },
    }


def _load_tracker_areas() -> tuple[list[dict], set[str]]:
    raw_areas = yaml_load(TRACKER_AREAS_PATH)
    parent_by_name: dict[str, str] = {}
    for node in raw_areas:
        for child_name in node.get("children", []):
            parent_by_name[child_name] = node["name"]

    areas = []
    valid_names: set[str] = set()
    for node in raw_areas:
        name = node["name"]
        valid_names.add(name)
        areas.append(
            {
                "name": name,
                "parent": parent_by_name.get(name),
                "children": list(node.get("children", [])),
                "type": node.get("type"),
                "entrance": node.get("entrance"),
            }
        )
    return areas, valid_names


def build_tracker_bundle(worlds: list[World]) -> dict:
    """Build a self-contained tracker bundle dict for the Switch Ultrahand overlay."""
    world = worlds[0]
    config = world.config
    world.assign_hint_regions_and_goal_locations()

    areas, valid_area_names = _load_tracker_areas()
    custom_flags = compute_custom_flag_assignments(world)

    tracked_item_names: set[str] = (
        set(ITEM_ITEMFLAGS.keys())
        | set(ITEM_STORYFLAGS.keys())
        | set(ITEM_DUNGEONFLAGS.keys())
        | set(ITEM_COUNTS.keys())
        | {item.name for item in world.starting_item_pool}
    )

    items = [
        _build_item_entry(
            item_name,
            world.starting_item_pool.get(world.get_item(item_name), 0)
            if item_name in world.item_table
            else 0,
        )
        for item_name in sorted(tracked_item_names)
    ]

    all_locations = list(world.get_all_item_locations())
    if world.is_placing_hints_on_gossip_stones():
        all_locations.extend(world.get_gossip_stones())

    include_spoilers = bool(config.generate_spoiler_log)
    locations_out = []
    for loc in all_locations:
        loc_areas = sorted(
            {
                area_name
                for la in loc.loc_access_list
                for area_name in la.area.hint_regions
                if area_name in valid_area_names
            }
        )

        entry = {
            "id": int(loc.id),
            "name": loc.name,
            "areas": loc_areas,
            "types": list(loc.types),
            "excluded": bool(
                loc.name in world.setting_map.excluded_locations
                or loc.is_gui_excluded_location
            ),
            "progression": bool(loc.progression),
            "requirement": serialize_requirement(loc.computed_requirement),
            "requirement_text": print_req(loc.computed_requirement),
            "patch_paths": list(loc.patch_paths),
            "custom_flag": custom_flags.get(loc.name),
        }
        if include_spoilers and loc.current_item is not None:
            entry["spoiler_item"] = loc.current_item.name
        locations_out.append(entry)

    entrances_out = []
    for entrance in world.get_shuffled_entrances():
        ent_entry = {
            "name": entrance.name,
            "alias": entrance.alias,
            "type": entrance.type,
            "decoupled": bool(entrance.decoupled),
            "requirement": serialize_requirement(entrance.computed_requirement),
        }
        if include_spoilers and entrance.replaces is not None:
            ent_entry["replaces"] = entrance.replaces.name
        entrances_out.append(ent_entry)

    return {
        "schema_version": 1,
        "meta": {
            "rando_version": VERSION,
            "seed": config.seed,
            "hash": config.get_hash(),
            "setting_string": setting_string_from_config(config, world.location_table),
            "language": world.setting("language").value(),
            "required_dungeons": [
                d.name for d in world.dungeons.values() if d.required
            ],
            "empty_unrequired_dungeons": world.setting("empty_unrequired_dungeons")
            == "on",
            "spoiler_included": include_spoilers,
            "symbols_v101": MAIN_SYMBOLS_V101,
        },
        "items": items,
        "areas": areas,
        "locations": locations_out,
        "entrances": entrances_out,
    }


def export_tracker_bundle(
    worlds: list[World], output_path: Path, pretty: bool = False
) -> Path:
    """Write tracker_seed.json to `output_path` (creating parent dirs as needed)."""
    bundle = build_tracker_bundle(worlds)
    output_path.parent.mkdir(parents=True, exist_ok=True)
    with open(output_path, "w", encoding="utf-8") as f:
        if pretty:
            json.dump(bundle, f, indent=2)
        else:
            json.dump(bundle, f, separators=(",", ":"))
    return output_path
