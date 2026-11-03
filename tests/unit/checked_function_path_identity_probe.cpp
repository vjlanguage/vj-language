#include "vj/checked_function_construction.hpp"

#include <optional>
#include <string>
#include <utility>

using namespace vj::engine::cpp;

static std::optional<CheckedFunctionConstruction::Digest> database_key(
    std::string path, std::string& error) {
    CheckedTypeNode database;
    database.kind = IR_TYPE_STRUCT;
    database.name = "Database";
    database.defining_module = std::move(path);
    database.has_declaration_offset = true;
    database.declaration_offset = 68;
    database.nominal_declaration_id = 1;
    auto graph = CheckedTypeGraph::admit_owned({database}, {0}, error);
    if (!graph) return std::nullopt;
    CheckedFunctionConstruction construction(*graph);
    return construction.type_key(*graph->identity(0), error);
}

int main() {
    std::string error;
    const auto source = database_key(
        "/candidate/cpp-runtime/stdlib/std/dbTypes.vj", error);
    if (!source) return 1;
    const auto provider = database_key(
        "/workspace/vj-v2/zig-out/targets/aarch64-linux.5.10...6.19-gnu.2.31/"
        "ReleaseFast-llvm-static-none-linux-compiler-9ed78112344009d0/"
        "cpp-runtime/stdlib/std/dbTypes.vj", error);
    if (!provider) return 2;
    return *source == *provider ? 0 : 3;
}
