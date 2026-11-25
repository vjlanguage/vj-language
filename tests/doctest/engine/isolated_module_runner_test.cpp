#include "doctest/doctest.h"
#include "support/isolated_module_runner.hpp"

#include <cstdlib>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>

namespace {

constexpr const char* ambient_sentinel = "VJ_TEST_ISOLATION_AMBIENT_SENTINEL";
constexpr const char* immutable_input = "VJ_TEST_BLOG_API_ARTIFACT";
constexpr const char* output_variable = "VJ_TEST_MODULE_OUTPUT_PROBE_FILE";

struct ScopedEnvironment final {
    explicit ScopedEnvironment(const char* name) : name_(name) {
        if (const char* value = std::getenv(name_.c_str())) previous_ = value;
    }

    ~ScopedEnvironment() {
        if (previous_) (void)::setenv(name_.c_str(), previous_->c_str(), 1);
        else (void)::unsetenv(name_.c_str());
    }

    bool set(const std::string& value) const {
        return ::setenv(name_.c_str(), value.c_str(), 1) == 0;
    }

    std::string name_;
    std::optional<std::string> previous_;
};

}  // namespace

TEST_CASE("isolated module child clears ambient environment and owns its paths") {
    ScopedEnvironment ambient(ambient_sentinel);
    ScopedEnvironment input(immutable_input);
    ScopedEnvironment output(output_variable);
    const auto requested_output = (vj::test::module_temp_root() / "module-output.json").string();
    REQUIRE(ambient.set("parent-only-state"));
    REQUIRE(input.set("/immutable/test-fixtures/blog-api.bin"));
    REQUIRE(output.set(requested_output));

    const bool child_passed = vj::test::run_isolated_callback(
        "runner-environment-contract",
        [requested_output] {
            if (std::getenv(ambient_sentinel) != nullptr)
                throw std::runtime_error("ambient test state leaked into the module child");
            const char* preserved_input = std::getenv(immutable_input);
            if (!preserved_input || std::string_view(preserved_input) !=
                    "/immutable/test-fixtures/blog-api.bin")
                throw std::runtime_error("declared immutable module input was not preserved");

            const auto root = vj::test::module_temp_root();
            if (std::filesystem::current_path() != std::filesystem::weakly_canonical(root))
                throw std::runtime_error("module child did not enter its private working directory");
            for (const char* variable : {
                     "HOME", "XDG_CACHE_HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME",
                     "XDG_STATE_HOME", "XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"}) {
                const char* value = std::getenv(variable);
                const auto relative = value
                    ? std::filesystem::path(value).lexically_normal().lexically_relative(
                          root.lexically_normal())
                    : std::filesystem::path{};
                if (!value || relative.empty() || relative.is_absolute() ||
                    (relative.begin() != relative.end() && *relative.begin() == ".."))
                    throw std::runtime_error(std::string(variable) + " escaped module scratch");
            }

            const char* remapped_output = std::getenv(output_variable);
            const auto expected_prefix = (std::filesystem::path(requested_output).parent_path() /
                "modules" / "runner-environment-contract").string() +
                std::filesystem::path::preferred_separator;
            if (!remapped_output || !std::filesystem::path(remapped_output)
                                        .lexically_normal().string().starts_with(expected_prefix))
                throw std::runtime_error("module output path was not scoped to the child");
        },
        0);
    CHECK(child_passed);
}
