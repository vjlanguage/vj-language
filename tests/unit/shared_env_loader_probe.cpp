#include "vj/runtime/env_file.hpp"

#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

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

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    unset_environment("ENV_CONTRACT_EMPTY");
    if (!set_environment("ENV_CONTRACT_OVERRIDE", "process")) return 2;
    std::string error;
    if (!vj::runtime::load_env_file(argv[1], true, error)) return 3;
    const std::vector<std::pair<std::string, std::string>> expected{
        {"ENV_CONTRACT_PLAIN", "hello"},
        {"ENV_CONTRACT_HASH", "prefix"},
        {"ENV_CONTRACT_SINGLE", " a=b#c "},
        {"ENV_CONTRACT_DOUBLE", "line1\nline2"},
        {"ENV_CONTRACT_MULTI", "first\nsecond"},
        {"ENV_CONTRACT_UNICODE", "厨房"},
        {"ENV_CONTRACT_EMPTY", ""},
        {"ENV_CONTRACT_DUPLICATE", "last"},
        {"ENV_CONTRACT_LITERAL", "${ENV_CONTRACT_PLAIN}"},
        {"ENV_CONTRACT_OVERRIDE", "process"},
        {"__proto__", "literal"},
        {"constructor", "plain"},
    };
    for (const auto& [name, value] : expected) {
        const auto* actual = std::getenv(name.c_str());
        if (!actual || std::string(actual) != value) return 4;
    }

    unset_environment("ENV_CONTRACT_MISSING");
    auto missing = vj::runtime::require_environment_variable(
        "ENV_CONTRACT_MISSING", error);
    if (missing || error !=
        "required environment variable is not set: ENV_CONTRACT_MISSING") return 5;
    auto present_empty = vj::runtime::require_environment_variable(
        "ENV_CONTRACT_EMPTY", error);
    if (!present_empty || !present_empty->empty() || !error.empty()) return 6;

    unset_environment("ENV_CPP_PARTIAL");
    unset_environment("ENV_CPP_SECRET");
    if (vj::runtime::load_env_file(argv[2], true, error) ||
        error != std::string(argv[2]) + ": invalid environment assignment at line 2" ||
        std::getenv("ENV_CPP_PARTIAL") != nullptr ||
        std::getenv("ENV_CPP_SECRET") != nullptr) return 7;
    return 0;
}
