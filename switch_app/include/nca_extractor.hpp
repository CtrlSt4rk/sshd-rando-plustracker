#pragma once

#include "auto_extract.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace sshd_app {

struct NcaExtractCallbacks {
    std::function<bool(const std::string &rel_path)> should_extract;
    std::function<void(size_t done, size_t total, const std::string &rel_path)> on_progress;
};

struct NcaExtractBackendResult {
    bool backend_available = false;
    bool ok = false;
    size_t files_extracted = 0;
    size_t files_skipped = 0;
    std::string message;
};

// Pure helper: filter a list of candidate relative paths from a RomFS/ExeFS listing
// through `is_extract_file_needed` (or custom callback) and report skipped counts.
std::vector<std::string> filter_extract_candidates(
    const std::vector<std::string> &candidates,
    const std::string &language_id,
    size_t &out_skipped);

// Invoke the linked NCA/BKTR decryption backend (e.g., DarkMatterCore/nxdumptool
// rewrite core when compiled with WITH_NXDT=1).
NcaExtractBackendResult extract_sshd_minimal_with_backend(
    const ProdKeyMap &keys,
    const InstalledTitleInfo &title_info,
    const std::string &output_extract_dir,
    const std::string &language_id,
    const NcaExtractCallbacks &callbacks);

}  // namespace sshd_app
