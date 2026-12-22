#include "auto_extract.hpp"
#include "nca_extractor.hpp"

#include <cctype>
#include <fstream>
#include <sstream>

#ifdef __SWITCH__
#include <switch.h>
#endif

namespace sshd_app {

namespace {

int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string trim(const std::string &s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

bool decode_hex(const std::string &hex, std::vector<uint8_t> &out) {
    if (hex.empty() || (hex.size() % 2) != 0) {
        return false;
    }
    out.clear();
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = hex_nibble(hex[i]);
        int lo = hex_nibble(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        out.push_back(static_cast<uint8_t>((hi << 4) | lo));
    }
    return true;
}

std::string normalize_path(const std::string &p) {
    std::string out = p;
    for (char &c : out) {
        if (c == '\\') c = '/';
    }
    while (!out.empty() && out.front() == '/') {
        out.erase(out.begin());
    }
    return out;
}

}  // namespace

bool is_extract_file_needed(const std::string &rel_path, const std::string &language_id) {
    const std::string p = normalize_path(rel_path);

    if (p == "exefs/main" || p == "exefs/subsdk1" || p == "exefs/sdk") {
        return true;
    }
    if (p == "romfs/Layout/EndRoll.arc" ||
        p == "romfs/Layout/Title2D.arc" ||
        p == "romfs/Object/NX/ObjectPack.arc.LZ") {
        return true;
    }
    if (p.rfind("romfs/Stage/", 0) == 0) {
        return true;
    }
    if (!language_id.empty()) {
        const std::string marker = "/Object/" + language_id + "/";
        if (p.rfind("romfs/", 0) == 0 && p.find(marker) != std::string::npos &&
            p.size() > 4 && p.substr(p.size() - 4) == ".arc") {
            return true;
        }
    }
    return false;
}

bool parse_prod_keys(const std::string &text, ProdKeyMap &out) {
    out.keys.clear();
    std::istringstream iss(text);
    std::string line;
    while (std::getline(iss, line)) {
        // Strip comments starting with '#' or ';'
        size_t hash_pos = line.find_first_of("#;");
        if (hash_pos != std::string::npos) {
            line = line.substr(0, hash_pos);
        }
        line = trim(line);
        if (line.empty()) continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) {
            return false;
        }
        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));
        if (key.empty() || val.empty()) {
            return false;
        }
        std::vector<uint8_t> bytes;
        if (!decode_hex(val, bytes)) {
            return false;
        }
        out.keys[key] = std::move(bytes);
    }
    return !out.keys.empty();
}

bool load_prod_keys_file(const std::string &path, ProdKeyMap &out, std::string &out_error) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        out_error = "Missing prod.keys at " + path + " (dump with Lockpick_RCM)";
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    if (!parse_prod_keys(ss.str(), out)) {
        out_error = "Failed to parse prod.keys at " + path;
        return false;
    }
    if (!out.has_key("header_key")) {
        out_error = "prod.keys is missing required 'header_key'";
        return false;
    }
    out_error.clear();
    return true;
}

InstalledTitleInfo scan_installed_sshd() {
    InstalledTitleInfo info;
#ifdef __SWITCH__
    if (R_FAILED(ncmInitialize())) {
        return info;
    }

    const NcmStorageId storages[] = {
        NcmStorageId_SdCard,
        NcmStorageId_BuiltInUser,
    };

    for (NcmStorageId sid : storages) {
        NcmContentMetaDatabase db{};
        if (R_FAILED(ncmOpenContentMetaDatabase(&db, sid))) {
            continue;
        }

        NcmContentMetaKey keys[64];
        s32 total = 0;
        s32 written = 0;
        if (R_SUCCEEDED(ncmContentMetaDatabaseList(
                &db, &total, &written, keys, 64, NcmContentMetaType_Unknown,
                0, 0, UINT64_MAX, NcmContentInstallType_Full))) {
            for (s32 i = 0; i < written; i++) {
                if (keys[i].id == kSshdTitleId) {
                    info.found_base = true;
                    info.storage_label = (sid == NcmStorageId_SdCard) ? "SD Card" : "eMMC";
                } else if (keys[i].id == kSshdUpdateTitleId) {
                    info.found_update = true;
                    info.update_version = keys[i].version;
                }
            }
        }
        ncmContentMetaDatabaseClose(&db);
    }

    ncmExit();
#endif
    return info;
}

ExtractResult run_auto_extract(const std::string &prod_keys_path,
                               const std::string &extract_dir,
                               const std::string &language_id) {
    ExtractResult res;
    ProdKeyMap keys;
    std::string key_err;
    if (!load_prod_keys_file(prod_keys_path, keys, key_err)) {
        res.message = key_err;
        return res;
    }

#ifdef __SWITCH__
    InstalledTitleInfo info = scan_installed_sshd();
    if (!info.found_base) {
        res.message = "Skyward Sword HD (01002DA013484000) not found on SD or eMMC.";
        return res;
    }
    if (!info.found_update) {
        res.message = "Base game found, but v1.0.1 update (01002DA013484800) is missing.";
        return res;
    }

    NcaExtractCallbacks callbacks;
    callbacks.should_extract = [&language_id](const std::string &rel) {
        return is_extract_file_needed(rel, language_id);
    };

    NcaExtractBackendResult backend_res = extract_sshd_minimal_with_backend(
        keys, info, extract_dir, language_id, callbacks);
    res.ok = backend_res.ok;
    res.message = backend_res.message;
    return res;
#else
    (void)extract_dir;
    (void)language_id;
    res.message = "Auto-extract runs on Switch hardware (prod.keys parsed OK).";
    return res;
#endif
}

}  // namespace sshd_app
