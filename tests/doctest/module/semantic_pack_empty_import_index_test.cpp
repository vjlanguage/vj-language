#include "doctest/doctest.h"

#include "../../../src/module/semantic_pack_entry_import_index.hpp"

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


TEST_CASE("empty imports skip module scan") {
    const std::vector<ModulePath> modules{{"/packages/app/helper.vj"}};
    const std::vector<std::string> imports;
    const CountingModules counted{modules};
    const auto indexed = semantic_pack_entry_import_index(
        "/packages/app/main.vj", counted, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; });

    REQUIRE_MESSAGE((indexed.empty()), "empty imports produce no direct sibling aliases");
    REQUIRE_MESSAGE((counted.begin_calls == 0), "empty imports do not scan the authenticated module index");
}
} // namespace
