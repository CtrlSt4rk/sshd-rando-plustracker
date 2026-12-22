#include <switch.h>

#include "app_config.hpp"
#include "auto_extract.hpp"
#include "python_runner.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

bool is_title_override_mode() {
    AppletType at = appletGetAppletType();
    return at == AppletType_Application || at == AppletType_SystemApplication;
}

void draw_menu(const sshd_app::AppPaths &paths,
               const sshd_app::AppConfig &cfg,
               int cursor,
               const std::string &status,
               bool full_ram,
               bool extract_ok,
               const std::string &extract_reason) {
    consoleClear();
    std::printf("=== Skyward Sword HD Randomizer (Switch) ===\n");
    std::printf("Memory Mode : %s\n",
                full_ram ? "Title Override (Full RAM)" : "WARNING: Applet Mode (Use R+Game!)");
    std::printf("Extract     : %s\n",
                extract_ok ? "OK (minimal v1.0.1)" : extract_reason.c_str());
    std::printf("Seed        : %s\n", cfg.seed.empty() ? "<random>" : cfg.seed.c_str());
    std::printf("Language    : %s (%s)\n",
                cfg.language.c_str(),
                sshd_app::language_to_file_id(cfg.language).c_str());
    std::printf("Spoiler Log : %s\n", cfg.generate_spoiler_log ? "ON" : "OFF");
    std::printf("Output      : %s\n", paths.layeredfs_output_dir.c_str());
    std::printf("--------------------------------------------\n");

    const std::string preset_label =
        cfg.available_presets.empty()
            ? "<none found>"
            : cfg.available_presets[static_cast<size_t>(cfg.selected_preset_index)];

    const std::vector<std::string> items = {
        "Generate & Patch to LayeredFS",
        "Auto-Extract Minimal Game Files (prod.keys)",
        "Preset: " + preset_label + " (A: apply, L/R: cycle)",
        "Randomize Seed",
        "Toggle Spoiler Log",
        "Cycle Language",
        "Re-check Extract Status",
        "Exit",
    };

    for (size_t i = 0; i < items.size(); i++) {
        std::printf("%s %s\n", (static_cast<int>(i) == cursor) ? ">" : " ", items[i].c_str());
    }

    std::printf("--------------------------------------------\n");
    std::printf("Status: %s\n", status.c_str());
    std::printf("Controls: D-Pad Up/Down, A: Select, +: Quit\n");
    consoleUpdate(nullptr);
}

bool copy_preset_to_config(const std::string &preset_path, const std::string &config_path) {
    std::error_code ec;
    fs::create_directories(fs::path(config_path).parent_path(), ec);
    return fs::copy_file(preset_path, config_path, fs::copy_options::overwrite_existing, ec);
}

}  // namespace

int main(int /*argc*/, char ** /*argv*/) {
    consoleInit(nullptr);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    sshd_app::AppPaths paths;
    sshd_app::AppConfig cfg;
    cfg.available_presets = sshd_app::list_presets(paths.presets_dir);
    sshd_app::load_app_config(paths.config_path, cfg);

    const bool full_ram = is_title_override_mode();
    std::string extract_reason;
    bool extract_ok = sshd_app::has_minimal_extract(
        paths.extract_dir,
        sshd_app::language_to_file_id(cfg.language),
        extract_reason);

    std::string status = full_ram
                             ? "Ready."
                             : "Launch via Title Override (hold R on a game) for full RAM!";
    int cursor = 0;
    constexpr int kItemCount = 8;

    draw_menu(paths, cfg, cursor, status, full_ram, extract_ok, extract_reason);

    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 kDown = padGetButtonsDown(&pad);
        if (kDown & HidNpadButton_Plus) {
            break;
        }

        bool dirty = false;
        if (kDown & HidNpadButton_Down) {
            cursor = (cursor + 1) % kItemCount;
            dirty = true;
        } else if (kDown & HidNpadButton_Up) {
            cursor = (cursor + kItemCount - 1) % kItemCount;
            dirty = true;
        } else if ((kDown & HidNpadButton_L) && !cfg.available_presets.empty() && cursor == 2) {
            int n = static_cast<int>(cfg.available_presets.size());
            cfg.selected_preset_index = (cfg.selected_preset_index + n - 1) % n;
            dirty = true;
        } else if ((kDown & HidNpadButton_R) && !cfg.available_presets.empty() && cursor == 2) {
            int n = static_cast<int>(cfg.available_presets.size());
            cfg.selected_preset_index = (cfg.selected_preset_index + 1) % n;
            dirty = true;
        } else if (kDown & HidNpadButton_A) {
            switch (cursor) {
                case 0: {  // Generate & Patch
                    sshd_app::save_app_config_overrides(paths.config_path, cfg);
                    status = "Running randomizer & patcher...";
                    draw_menu(paths, cfg, cursor, status, full_ram, extract_ok, extract_reason);
                    sshd_app::run_randomizer(paths, status);
                    break;
                }
                case 1: {  // Auto-Extract
                    auto res = sshd_app::run_auto_extract(
                        paths.prod_keys_path,
                        paths.extract_dir,
                        sshd_app::language_to_file_id(cfg.language));
                    status = res.message;
                    extract_ok = sshd_app::has_minimal_extract(
                        paths.extract_dir,
                        sshd_app::language_to_file_id(cfg.language),
                        extract_reason);
                    break;
                }
                case 2: {  // Apply Preset
                    if (!cfg.available_presets.empty()) {
                        const std::string src = paths.presets_dir + "/" +
                                                cfg.available_presets[static_cast<size_t>(cfg.selected_preset_index)];
                        if (copy_preset_to_config(src, paths.config_path)) {
                            sshd_app::load_app_config(paths.config_path, cfg);
                            status = "Applied preset: " +
                                     cfg.available_presets[static_cast<size_t>(cfg.selected_preset_index)];
                        } else {
                            status = "Failed to copy preset to config.yaml";
                        }
                    } else {
                        status = "No presets found in " + paths.presets_dir;
                    }
                    break;
                }
                case 3: {  // Randomize Seed
                    cfg.seed = sshd_app::generate_random_seed(armGetSystemTick());
                    sshd_app::save_app_config_overrides(paths.config_path, cfg);
                    status = "New seed: " + cfg.seed;
                    break;
                }
                case 4: {  // Toggle Spoiler Log
                    cfg.generate_spoiler_log = !cfg.generate_spoiler_log;
                    sshd_app::save_app_config_overrides(paths.config_path, cfg);
                    status = cfg.generate_spoiler_log ? "Spoiler log ON" : "Spoiler log OFF";
                    break;
                }
                case 5: {  // Cycle Language
                    const auto &langs = sshd_app::supported_languages();
                    size_t idx = 0;
                    for (size_t i = 0; i < langs.size(); i++) {
                        if (langs[i] == cfg.language) {
                            idx = i;
                            break;
                        }
                    }
                    cfg.language = langs[(idx + 1) % langs.size()];
                    sshd_app::save_app_config_overrides(paths.config_path, cfg);
                    extract_ok = sshd_app::has_minimal_extract(
                        paths.extract_dir,
                        sshd_app::language_to_file_id(cfg.language),
                        extract_reason);
                    status = "Language set to " + cfg.language;
                    break;
                }
                case 6: {  // Re-check extract
                    extract_ok = sshd_app::has_minimal_extract(
                        paths.extract_dir,
                        sshd_app::language_to_file_id(cfg.language),
                        extract_reason);
                    status = extract_ok ? "Extract OK!" : extract_reason;
                    break;
                }
                case 7:  // Exit
                    consoleExit(nullptr);
                    return 0;
            }
            dirty = true;
        }

        if (dirty) {
            draw_menu(paths, cfg, cursor, status, full_ram, extract_ok, extract_reason);
        }
    }

    consoleExit(nullptr);
    return 0;
}
