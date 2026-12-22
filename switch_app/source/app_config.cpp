#include "app_config.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace sshd_app {

const std::vector<std::string> &supported_languages() {
    static const std::vector<std::string> kLanguages = {
        "english_us",
        "english_gb",
        "french_us",
        "french_fr",
        "spanish_us",
        "spanish_es",
        "german",
        "italian",
        "dutch",
        "japanese",
        "korean",
        "chinese",
        "taiwanese",
        "russian",
    };
    return kLanguages;
}

std::string language_to_file_id(const std::string &language_name) {
    if (language_name == "chinese") return "zh_CN";
    if (language_name == "dutch") return "nl_NL";
    if (language_name == "english_gb") return "en_GB";
    if (language_name == "english_us") return "en_US";
    if (language_name == "french_fr") return "fr_FR";
    if (language_name == "french_us") return "fr_US";
    if (language_name == "german") return "de_DE";
    if (language_name == "italian") return "it_IT";
    if (language_name == "japanese") return "ja_JP";
    if (language_name == "korean") return "ko_KR";
    if (language_name == "russian") return "ru_RU";
    if (language_name == "spanish_es") return "es_ES";
    if (language_name == "spanish_us") return "es_US";
    if (language_name == "taiwanese") return "zh_TW";
    return "en_US";
}

namespace {

std::string language_region_prefix(const std::string &file_id) {
    if (file_id == "en_US" || file_id == "es_US" || file_id == "fr_US") return "US";
    if (file_id == "zh_CN") return "CN";
    if (file_id == "ja_JP") return "JP";
    if (file_id == "ko_KR") return "KR";
    if (file_id == "ru_RU") return "RU";
    if (file_id == "zh_TW") return "TW";
    return "EU";
}

std::string trim(const std::string &s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string unquote(std::string s) {
    s = trim(s);
    if (s.size() >= 2 && ((s.front() == '\'' && s.back() == '\'') ||
                          (s.front() == '"' && s.back() == '"'))) {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

}  // namespace

std::vector<std::string> list_presets(const std::string &presets_dir) {
    std::vector<std::string> result;
    std::error_code ec;
    if (!fs::is_directory(presets_dir, ec)) {
        return result;
    }
    for (const auto &entry : fs::directory_iterator(presets_dir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        const auto ext = entry.path().extension().string();
        if (ext == ".yaml" || ext == ".yml") {
            result.push_back(entry.path().filename().string());
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

bool load_app_config(const std::string &config_path, AppConfig &out) {
    std::ifstream ifs(config_path);
    if (!ifs.is_open()) {
        return false;
    }
    std::string line;
    while (std::getline(ifs, line)) {
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#') continue;

        if (trimmed.rfind("seed:", 0) == 0) {
            out.seed = unquote(trimmed.substr(5));
        } else if (trimmed.rfind("generate_spoiler_log:", 0) == 0) {
            const std::string val = unquote(trimmed.substr(21));
            out.generate_spoiler_log = (val == "true" || val == "True" || val == "yes");
        } else if (trimmed.rfind("language:", 0) == 0) {
            const std::string val = unquote(trimmed.substr(9));
            if (!val.empty()) {
                out.language = val;
            }
        }
    }
    return true;
}

bool save_app_config_overrides(const std::string &config_path, const AppConfig &cfg) {
    std::vector<std::string> lines;
    bool wrote_seed = false;
    bool wrote_spoiler = false;
    bool wrote_lang = false;

    {
        std::ifstream ifs(config_path);
        if (ifs.is_open()) {
            std::string line;
            while (std::getline(ifs, line)) {
                const std::string trimmed = trim(line);
                if (trimmed.rfind("seed:", 0) == 0 && line.rfind("seed:", 0) == 0) {
                    lines.push_back("seed: '" + cfg.seed + "'");
                    wrote_seed = true;
                } else if (trimmed.rfind("generate_spoiler_log:", 0) == 0 &&
                           line.rfind("generate_spoiler_log:", 0) == 0) {
                    lines.push_back(std::string("generate_spoiler_log: ") +
                                    (cfg.generate_spoiler_log ? "true" : "false"));
                    wrote_spoiler = true;
                } else if (trimmed.rfind("language:", 0) == 0) {
                    size_t indent = line.find_first_not_of(" \t");
                    if (indent == std::string::npos) indent = 0;
                    lines.push_back(line.substr(0, indent) + "language: '" + cfg.language + "'");
                    wrote_lang = true;
                } else {
                    lines.push_back(line);
                }
            }
        }
    }

    if (!wrote_seed) {
        lines.push_back("seed: '" + cfg.seed + "'");
    }
    if (!wrote_spoiler) {
        lines.push_back(std::string("generate_spoiler_log: ") +
                        (cfg.generate_spoiler_log ? "true" : "false"));
    }
    if (!wrote_lang) {
        lines.push_back("language: '" + cfg.language + "'");
    }

    std::error_code ec;
    fs::path parent = fs::path(config_path).parent_path();
    if (!parent.empty()) {
        fs::create_directories(parent, ec);
    }

    std::ofstream ofs(config_path, std::ios::trunc);
    if (!ofs.is_open()) {
        return false;
    }
    for (const auto &l : lines) {
        ofs << l << "\n";
    }
    return true;
}

bool has_minimal_extract(const std::string &extract_dir,
                         const std::string &language_id,
                         std::string &out_missing_reason) {
    std::error_code ec;
    const fs::path root(extract_dir);
    if (!fs::is_directory(root, ec)) {
        out_missing_reason = "sshd_extract folder missing";
        return false;
    }

    const std::string required_files[] = {
        "exefs/main",
        "exefs/subsdk1",
        "exefs/sdk",
        "romfs/Layout/EndRoll.arc",
        "romfs/Layout/Title2D.arc",
        "romfs/Object/NX/ObjectPack.arc.LZ",
    };
    for (const auto &rel : required_files) {
        if (!fs::is_regular_file(root / rel, ec)) {
            out_missing_reason = "Missing " + rel;
            return false;
        }
    }

    if (!fs::is_directory(root / "romfs/Stage", ec)) {
        out_missing_reason = "Missing romfs/Stage/";
        return false;
    }

    const std::string region = language_region_prefix(language_id);
    const std::string event_files[] = {
        "0-Common.arc",
        "1-Town.arc",
        "2-Forest.arc",
        "3-Mountain.arc",
        "4-Desert.arc",
        "5-CenterField.arc",
    };
    for (const auto &ev : event_files) {
        const std::string rel = "romfs/" + region + "/Object/" + language_id + "/" + ev;
        if (!fs::is_regular_file(root / rel, ec)) {
            out_missing_reason = "Missing " + rel;
            return false;
        }
    }

    out_missing_reason.clear();
    return true;
}

std::string generate_random_seed(uint64_t entropy) {
    static const char kAlphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    constexpr size_t kAlphaLen = sizeof(kAlphabet) - 1;
    uint64_t x = entropy ^ 0x9E3779B97F4A7C15ULL;
    std::string out;
    out.reserve(12);
    for (int i = 0; i < 12; i++) {
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        uint64_t val = x * 0x2545F4914F6CDD1DULL;
        out.push_back(kAlphabet[val % kAlphaLen]);
    }
    return out;
}

}  // namespace sshd_app
