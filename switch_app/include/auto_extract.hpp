#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace sshd_app {

static constexpr uint64_t kSshdTitleId = 0x01002DA013484000ULL;
static constexpr uint64_t kSshdUpdateTitleId = 0x01002DA013484800ULL;

struct ProdKeyMap {
    std::unordered_map<std::string, std::vector<uint8_t>> keys;
    bool has_key(const std::string &name) const {
        return keys.find(name) != keys.end();
    }
};

struct InstalledTitleInfo {
    bool found_base = false;
    bool found_update = false;
    std::string storage_label;
    uint32_t update_version = 0;
};

struct ExtractResult {
    bool ok = false;
    std::string message;
};

// Returns true if `rel_path` (e.g. "romfs/Stage/F000/NX/F000_stg_l0.arc.LZ")
// belongs to the minimal sshd_extract subset for `language_id` (e.g. "en_US").
bool is_extract_file_needed(const std::string &rel_path, const std::string &language_id);

// Parse a Lockpick_RCM `prod.keys` file into hex byte vectors.
bool parse_prod_keys(const std::string &text, ProdKeyMap &out);
bool load_prod_keys_file(const std::string &path, ProdKeyMap &out, std::string &out_error);

// Inspect installed SD/eMMC content databases via libnx `ncm` (Switch only).
InstalledTitleInfo scan_installed_sshd();

// Perform minimal auto-extraction from installed base + v1.0.1 update NCAs into `extract_dir`.
// On host builds or when NCA decryption backend is not yet linked, reports exact prerequisite status.
ExtractResult run_auto_extract(const std::string &prod_keys_path,
                               const std::string &extract_dir,
                               const std::string &language_id);

}  // namespace sshd_app
