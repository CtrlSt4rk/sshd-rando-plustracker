#include "python_runner.hpp"

#include <cstdlib>

#ifdef WITH_SWITCH_PYTHON
#include <Python.h>
#endif

namespace sshd_app {

std::vector<std::string> build_runner_argv(const AppPaths &paths) {
    return {
        paths.rando_src_dir + "/sshdrando.py",
        "--nogui",
        "--minimal-extract",
        "--config",
        paths.config_path,
        "--output",
        paths.layeredfs_output_dir,
        "--export-tracker",
        paths.tracker_seed_path,
    };
}

int run_randomizer(const AppPaths &paths, std::string &out_status) {
    const auto argv = build_runner_argv(paths);

#ifdef WITH_SWITCH_PYTHON
    const std::string py_home = paths.base_dir + "/python";
    setenv("SSHD_USERDATA_DIR", paths.base_dir.c_str(), 1);
    setenv("PYTHONHOME", py_home.c_str(), 1);
    setenv("PYTHONPATH", paths.rando_src_dir.c_str(), 1);
    setenv("PYTHONDONTWRITEBYTECODE", "1", 1);

    PyConfig py_cfg;
    PyConfig_InitPythonConfig(&py_cfg);
    py_cfg.parse_argv = 0;

    std::vector<const char *> c_argv;
    c_argv.reserve(argv.size());
    for (const auto &a : argv) {
        c_argv.push_back(a.c_str());
    }

    PyStatus status = PyConfig_SetBytesArgv(&py_cfg, static_cast<Py_ssize_t>(c_argv.size()),
                                            const_cast<char *const *>(c_argv.data()));
    if (PyStatus_Exception(status)) {
        PyConfig_Clear(&py_cfg);
        out_status = "Failed to set Python argv";
        return -1;
    }

    status = Py_InitializeFromConfig(&py_cfg);
    PyConfig_Clear(&py_cfg);
    if (PyStatus_Exception(status)) {
        out_status = "Failed to initialize embedded Python";
        return -2;
    }

    FILE *fp = std::fopen(argv[0].c_str(), "r");
    if (!fp) {
        Py_FinalizeEx();
        out_status = "Missing " + argv[0];
        return -3;
    }

    int rc = PyRun_SimpleFileEx(fp, argv[0].c_str(), 1);
    Py_FinalizeEx();

    out_status = (rc == 0)
                     ? "Seed generated & patched to LayeredFS!"
                     : ("Randomizer exited with error " + std::to_string(rc));
    return rc;
#else
    (void)argv;
    out_status = "Built without WITH_SWITCH_PYTHON=1 (link switch-libpython to run on-console)";
    return -10;
#endif
}

}  // namespace sshd_app
