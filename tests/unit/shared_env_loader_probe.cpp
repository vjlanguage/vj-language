#include "vj/runtime/env_file.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

static bool set_environment(const char* name, const char* value) {
#if defined(_WIN32)
    return _putenv_s(name, value) == 0;
#else
    return setenv(name, value, 1) == 0;
#endif
}

static void unset_environment(const char* name) {
#if defined(_WIN32)
    (void)_putenv_s(name, "");
#else
    (void)unsetenv(name);
#endif
}

int main() {
    const auto suffix = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto path = std::filesystem::temp_directory_path() /
        ("vj-shared-env-" + suffix + ".env");
    {
        std::ofstream file(path, std::ios::binary);
        if (!file) return 1;
        file << "VJ_ENV_PROBE_EMPTY=\nVJ_ENV_PROBE_OVERRIDE=file\n";
    }

    unset_environment("VJ_ENV_PROBE_EMPTY");
    if (!set_environment("VJ_ENV_PROBE_OVERRIDE", "process")) return 2;
    std::string error;
    if (!vj::runtime::load_env_file(path, true, error)) return 3;
    const auto* empty = std::getenv("VJ_ENV_PROBE_EMPTY");
    const auto* override_value = std::getenv("VJ_ENV_PROBE_OVERRIDE");
    if (!empty || *empty != '\0' || !override_value ||
        std::string(override_value) != "process") return 4;

    unset_environment("VJ_ENV_PROBE_REQUIRED");
    auto missing = vj::runtime::require_environment_variable(
        "VJ_ENV_PROBE_REQUIRED", error);
    if (missing || error !=
        "required environment variable is not set: VJ_ENV_PROBE_REQUIRED") return 5;

    if (!set_environment("VJ_ENV_PROBE_REQUIRED", "")) return 6;
    auto present_empty = vj::runtime::require_environment_variable(
        "VJ_ENV_PROBE_REQUIRED", error);
    unset_environment("VJ_ENV_PROBE_REQUIRED");
    unset_environment("VJ_ENV_PROBE_EMPTY");
    unset_environment("VJ_ENV_PROBE_OVERRIDE");

    std::error_code remove_error;
    std::filesystem::remove(path, remove_error);
    return present_empty && present_empty->empty() && error.empty() &&
        !remove_error ? 0 : 7;
}
