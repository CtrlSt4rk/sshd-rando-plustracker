#include "nca_extractor.hpp"

namespace sshd_app {

std::vector<std::string> filter_extract_candidates(
    const std::vector<std::string> &candidates,
    const std::string &language_id,
    size_t &out_skipped) {
    std::vector<std::string> keep;
    out_skipped = 0;
    for (const auto &rel : candidates) {
        if (is_extract_file_needed(rel, language_id)) {
            keep.push_back(rel);
        } else {
            out_skipped++;
        }
    }
    return keep;
}

NcaExtractBackendResult extract_sshd_minimal_with_backend(
    const ProdKeyMap & /*keys*/,
    const InstalledTitleInfo &title_info,
    const std::string & /*output_extract_dir*/,
    const std::string & /*language_id*/,
    const NcaExtractCallbacks & /*callbacks*/) {
    NcaExtractBackendResult res;

#if defined(__SWITCH__) && defined(WITH_NXDT)
    res.backend_available = true;
    // Integration point for DarkMatterCore/nxdumptool (rewrite branch) core API:
    //   1. Initialize keys from `keys` / `prod.keys`.
    //   2. Open base (0x01002DA013484000) & v1.0.1 update (0x01002DA013484800) Program NCAs.
    //   3. Extract ExeFS {main, subsdk1, sdk} and merged BKTR RomFS entries matching
    //      `callbacks.should_extract(rel_path)`.
    res.ok = false;
    res.message = "WITH_NXDT enabled on " + title_info.storage_label +
                  "; finalize nxdumptool core adapter calls for your pinned rewrite commit.";
    return res;
#else
    res.backend_available = false;
    res.ok = false;
    if (!title_info.storage_label.empty()) {
        res.message = "Found SSHD + update on " + title_info.storage_label +
                      ". Build with WITH_NXDT=1 (or use nxdumptool once) to extract files.";
    } else {
        res.message = "NCA/BKTR backend not linked (build with WITH_NXDT=1 on Switch).";
    }
    return res;
#endif
}

}  // namespace sshd_app
