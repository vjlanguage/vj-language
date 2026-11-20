#include "../../src/module/semantic_pack_entry_import_index.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
struct ModulePath { std::string path; };

struct CountingModules {
    const std::vector<ModulePath>& values;
    mutable std::size_t begin_calls = 0;

    auto begin() const {
        ++begin_calls;
        return values.begin();
    }
    auto end() const { return values.end(); }
};

void require(bool condition, const char* message) {
    if (condition) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::abort();
}

void empty_imports_skip_module_scan() {
    const std::vector<ModulePath> modules{{"/packages/app/helper.vj"}};
    const std::vector<std::string> imports;
    const CountingModules counted{modules};
    const auto indexed = semantic_pack_entry_import_index(
        "/packages/app/main.vj", counted, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; });

    require(indexed.empty(), "empty imports produce no direct sibling aliases");
    require(counted.begin_calls == 0,
            "empty imports do not scan the authenticated module index");
}
} // namespace

int main() {
    empty_imports_skip_module_scan();
    std::puts("PASS empty semantic-pack imports skip the module-index scan");
}
