#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sshd_app {

struct AppPaths {
    std::string base_dir = "sdmc:/switch/sshd-rando";
    std::string rando_src_dir = "sdmc:/switch/sshd-rando/app";
    std::string extract_dir = "sdmc:/switch/sshd-rando/sshd_extract";
    std::string config_path = "sdmc:/switch/sshd-rando/config.yaml";
    std::string presets_dir = "sdmc:/switch/sshd-rando/app/data/presets";
    std::string tracker_seed_path = "sdmc:/switch/sshd-rando/tracker_seed.json";
    std::string layeredfs_output_dir = "sdmc:/atmosphere/contents/01002DA013484000";
    std::string prod_keys_path = "sdmc:/switch/prod.keys";
};

struct AppConfig {
    std::string seed;
    std::string language = "english_us";
    bool generate_spoiler_log = true;
    int selected_preset_index = 0;
    std::vector<std::string> available_presets;
};

// Map config language name (e.g. "english_us") to RomFS folder ID (e.g. "en_US").
std::string language_to_file_id(const std::string &language_name);
const std::vector<std::string> &supported_languages();

// Discover YAML presets inside `presets_dir`.
std::vector<std::string> list_presets(const std::string &presets_dir);

// Load/update simple top-level fields in `config.yaml` without dropping other settings.
bool load_app_config(const std::string &config_path, AppConfig &out);
bool save_app_config_overrides(const std::string &config_path, const AppConfig &cfg);

// Returns true if the minimal required files exist under `extract_dir` for `language_id`.
bool has_minimal_extract(const std::string &extract_dir,
                         const std::string &language_id,
                         std::string &out_missing_reason);

// Generate a random readable seed string.
std::string generate_random_seed(uint64_t entropy);

}  // namespace sshd_app
