#include "app_config.hpp"
#include "auto_extract.hpp"
#include "nca_extractor.hpp"
#include "python_runner.hpp"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace fs = std::filesystem;

static void write_file(const fs::path &p, const std::string &content = "x") {
    fs::create_directories(p.parent_path());
    std::ofstream ofs(p);
    ofs << content;
}

int main() {
    // 1. Minimal auto-extract path filter
    assert(sshd_app::is_extract_file_needed("exefs/main", "en_US"));
    assert(sshd_app::is_extract_file_needed("exefs/subsdk1", "en_US"));
    assert(sshd_app::is_extract_file_needed("exefs/sdk", "en_US"));
    assert(!sshd_app::is_extract_file_needed("exefs/rtld", "en_US"));
    assert(!sshd_app::is_extract_file_needed("exefs/main.npdm", "en_US"));
    assert(sshd_app::is_extract_file_needed("romfs/Layout/Title2D.arc", "en_US"));
    assert(sshd_app::is_extract_file_needed("romfs/Layout/EndRoll.arc", "en_US"));
    assert(sshd_app::is_extract_file_needed("romfs/Object/NX/ObjectPack.arc.LZ", "en_US"));
    assert(sshd_app::is_extract_file_needed("romfs/Stage/F000/NX/F000_stg_l0.arc.LZ", "en_US"));
    assert(sshd_app::is_extract_file_needed("romfs/US/Object/en_US/0-Common.arc", "en_US"));
    assert(!sshd_app::is_extract_file_needed("romfs/EU/Object/de_DE/0-Common.arc", "en_US"));
    assert(!sshd_app::is_extract_file_needed("romfs/Sound/Stream/title.bfstm", "en_US"));
    assert(!sshd_app::is_extract_file_needed("romfs/Movie/opening.mp4", "en_US"));

    // 2. prod.keys parser
    sshd_app::ProdKeyMap keys;
    const std::string sample_keys =
        "# comment line\n"
        "\n"
        "header_key = 00112233445566778899AABBCCDDEEFF\n"
        "titlekek_00 = aabbccdd\n";
    assert(sshd_app::parse_prod_keys(sample_keys, keys));
    assert(keys.has_key("header_key"));
    assert(keys.keys["header_key"].size() == 16);
    assert(keys.keys["titlekek_00"].size() == 4);
    assert(!sshd_app::parse_prod_keys("bad_line_without_equals\n", keys));

    // 3. Config overrides + minimal extract verification + presets
    const fs::path tmp = fs::temp_directory_path() / "sshd_app_core_test";
    fs::remove_all(tmp);
    fs::create_directories(tmp);

    const fs::path cfg_path = tmp / "config.yaml";
    write_file(cfg_path,
               "seed: 'OldSeed'\n"
               "generate_spoiler_log: true\n"
               "World 1:\n"
               "    language: 'english_us'\n");

    sshd_app::AppConfig cfg;
    assert(sshd_app::load_app_config(cfg_path.string(), cfg));
    assert(cfg.seed == "OldSeed");
    assert(cfg.generate_spoiler_log);
    assert(cfg.language == "english_us");

    cfg.seed = sshd_app::generate_random_seed(123456789ULL);
    cfg.generate_spoiler_log = false;
    cfg.language = "english_gb";
    assert(cfg.seed.size() == 12);
    assert(sshd_app::save_app_config_overrides(cfg_path.string(), cfg));

    sshd_app::AppConfig reloaded;
    assert(sshd_app::load_app_config(cfg_path.string(), reloaded));
    assert(reloaded.seed == cfg.seed);
    assert(!reloaded.generate_spoiler_log);
    assert(reloaded.language == "english_gb");
    assert(sshd_app::language_to_file_id(reloaded.language) == "en_GB");

    const fs::path presets_dir = tmp / "presets";
    write_file(presets_dir / "Beginner.yaml");
    write_file(presets_dir / "Max Settings.yaml");
    write_file(presets_dir / "README.md");
    auto presets = sshd_app::list_presets(presets_dir.string());
    assert(presets.size() == 2);
    assert(presets[0] == "Beginner.yaml");

    const fs::path extract_dir = tmp / "sshd_extract";
    std::string reason;
    assert(!sshd_app::has_minimal_extract(extract_dir.string(), "en_US", reason));

    write_file(extract_dir / "exefs/main");
    write_file(extract_dir / "exefs/subsdk1");
    write_file(extract_dir / "exefs/sdk");
    write_file(extract_dir / "romfs/Layout/EndRoll.arc");
    write_file(extract_dir / "romfs/Layout/Title2D.arc");
    write_file(extract_dir / "romfs/Object/NX/ObjectPack.arc.LZ");
    fs::create_directories(extract_dir / "romfs/Stage");
    for (const char *ev : {"0-Common.arc", "1-Town.arc", "2-Forest.arc",
                           "3-Mountain.arc", "4-Desert.arc", "5-CenterField.arc"}) {
        write_file(extract_dir / "romfs/US/Object/en_US" / ev);
    }
    assert(sshd_app::has_minimal_extract(extract_dir.string(), "en_US", reason));
    assert(!sshd_app::has_minimal_extract(extract_dir.string(), "de_DE", reason));

    // 4. Python runner argv
    sshd_app::AppPaths paths;
    auto argv = sshd_app::build_runner_argv(paths);
    assert(argv.size() == 9);
    assert(argv[1] == "--nogui");
    assert(argv[2] == "--minimal-extract");
    assert(argv[4] == paths.config_path);
    assert(argv[6] == paths.layeredfs_output_dir);
    assert(argv[8] == paths.tracker_seed_path);

    // 5. NCA candidate filter & backend status
    size_t skipped = 0;
    const std::vector<std::string> candidates = {
        "exefs/main",
        "exefs/rtld",
        "romfs/Object/NX/ObjectPack.arc.LZ",
        "romfs/Stage/F000/NX/F000_stg_l0.arc.LZ",
        "romfs/US/Object/en_US/0-Common.arc",
        "romfs/EU/Object/fr_FR/0-Common.arc",
        "romfs/Sound/Stream/title.bfstm",
    };
    auto kept = sshd_app::filter_extract_candidates(candidates, "en_US", skipped);
    assert(kept.size() == 4);
    assert(skipped == 3);

    sshd_app::InstalledTitleInfo ti;
    ti.found_base = true;
    ti.found_update = true;
    ti.storage_label = "SD Card";
    auto br = sshd_app::extract_sshd_minimal_with_backend(keys, ti, extract_dir.string(), "en_US", {});
    assert(!br.ok);
    assert(!br.message.empty());

    fs::remove_all(tmp);
    std::cout << "All C++ switch_app core tests passed!\n";
    return 0;
}
