#pragma once

#include "app_config.hpp"

#include <string>
#include <vector>

namespace sshd_app {

// Build the exact CLI argument list for running sshdrando.py in Switch headless mode.
std::vector<std::string> build_runner_argv(const AppPaths &paths);

// Execute randomization & LayeredFS patching via embedded CPython (when built with WITH_SWITCH_PYTHON=1).
int run_randomizer(const AppPaths &paths, std::string &out_status);

}  // namespace sshd_app
