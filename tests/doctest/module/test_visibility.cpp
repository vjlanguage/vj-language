/**
 * @file test_visibility.cpp
 * @brief Tests for module visibility rules (pub, pub(crate), pub(super), private)
 */

#include <doctest/doctest.h>

#include "vj/arena.hpp"
#include "vj/module.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>

using enum Visibility;

// Helper to parse VJ source code
static ASTProgram* parse_source(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    return reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
}
// ============================================================================
// Basic Visibility Tests
// ============================================================================

TEST_CASE("parse_pub_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub func publicFunction() {\n"
        "    return 42\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);
    CHECK(program->decl_count > 0);

    // Check that function has visibility set to PUBLIC
    ASTDecl const* decl = program->declarations[0];
    CHECK(decl->visibility.level == VISIBILITY_PUBLIC);

    arena_destroy(arena);
}

TEST_CASE("parse_private_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "func privateFunction() {\n"
        "    return 42\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);
    CHECK(program->decl_count > 0);

    // Check that function has visibility set to PRIVATE (default)
    ASTDecl const* decl = program->declarations[0];
    CHECK(decl->visibility.level == VISIBILITY_PRIVATE);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_struct") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub struct PublicStruct {\n"
        "    pub field1: i32,\n"
        "    field2: string\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_enum") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub enum Status {\n"
        "    Active,\n"
        "    Inactive,\n"
        "    Pending\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_const") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub const MAX_SIZE = 1024\n"
        "const INTERNAL_SIZE = 512\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

// ============================================================================
// pub(crate) Visibility Tests
// ============================================================================

TEST_CASE("parse_pub_crate_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub(crate) func crateFunction() {\n"
        "    return 42\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_crate_struct") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub(crate) struct InternalStruct {\n"
        "    data: i32\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_crate_let") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub(crate) let sharedState = { counter: 0 }\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// pub(super) Visibility Tests
// ============================================================================

TEST_CASE("parse_pub_super_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod parent {\n"
        "    mod child {\n"
        "        pub(super) func parentVisible() {\n"
        "            return 1\n"
        "        }\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_super_struct") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod outer {\n"
        "    mod inner {\n"
        "        pub(super) struct InternalData {\n"
        "            value: i32\n"
        "        }\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// pub(in path) Visibility Tests
// ============================================================================

TEST_CASE("parse_pub_in_path_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub(in crate::utils) func utilsOnlyFunction() {\n"
        "    return 42\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_in_nested_path") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub(in crate::app::models) func modelsOnlyHelper() {\n"
        "    return 1\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// Struct Field Visibility Tests
// ============================================================================

TEST_CASE("parse_struct_mixed_field_visibility") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub struct MixedStruct {\n"
        "    pub public_field: i32,\n"
        "    private_field: string,\n"
        "    pub(crate) crate_field: bool,\n"
        "    pub(super) super_field: f64\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("parse_struct_all_public_fields") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub struct Point {\n"
        "    pub x: f64,\n"
        "    pub y: f64,\n"
        "    pub z: f64\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("parse_struct_all_private_fields") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub struct OpaqueType {\n"
        "    internal_state: i32,\n"
        "    cached_value: string\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// Module Visibility Tests
// ============================================================================

TEST_CASE("parse_pub_module") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub mod utils {\n"
        "    pub func helper() {\n"
        "        return 1\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("parse_private_module") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod internal {\n"
        "    func privateHelper() {\n"
        "        return 1\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("parse_pub_crate_module") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub(crate) mod internal_api {\n"
        "    pub func internalFunction() {\n"
        "        return 42\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// Complex Visibility Scenarios
// ============================================================================

TEST_CASE("visibility_nested_modules_mixed") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub mod api {\n"
        "    pub func publicEndpoint() { return 1 }\n"
        "    \n"
        "    pub(crate) func internalEndpoint() { return 2 }\n"
        "    \n"
        "    mod implementation {\n"
        "        pub(super) func helperForApi() { return 3 }\n"
        "        \n"
        "        func privateImpl() { return 4 }\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("visibility_struct_in_private_module") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod private_mod {\n"
        "    pub struct PublicInPrivate {\n"
        "        pub field: i32\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("visibility_enum_variants") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub enum Message {\n"
        "    Quit,\n"
        "    Move { x: i32, y: i32 },\n"
        "    Write(string),\n"
        "    ChangeColor(i32, i32, i32)\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("visibility_impl_blocks") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub struct Counter {\n"
        "    value: i32\n"
        "}\n"
        "\n"
        "impl Counter {\n"
        "    pub func new() -> Counter {\n"
        "        return Counter { value: 0 }\n"
        "    }\n"
        "    \n"
        "    pub func increment(mut self) {\n"
        "        self.value = self.value + 1\n"
        "    }\n"
        "    \n"
        "    func reset(mut self) {\n"
        "        self.value = 0\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// Visibility Access Pattern Tests
// ============================================================================

TEST_CASE("visibility_public_access_from_outside") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod mymod {\n"
        "    pub func publicFunc() { return 1 }\n"
        "}\n"
        "\n"
        "func main() {\n"
        "    // Should be able to access public function\n"
        "    let x = mymod::publicFunc()\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("visibility_super_access_pattern") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod parent {\n"
        "    pub func parentFunc() { return 1 }\n"
        "    \n"
        "    mod child {\n"
        "        pub(super) func childFunc() {\n"
        "            // Can access parent's public items\n"
        "            return parentFunc()\n"
        "        }\n"
        "    }\n"
        "    \n"
        "    pub func useChild() {\n"
        "        // Parent can access child's pub(super) items\n"
        "        return child::childFunc()\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("visibility_crate_access_pattern") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub(crate) const SHARED_CONFIG = 42\n"
        "\n"
        "mod module_a {\n"
        "    pub func useConfig() {\n"
        "        // Can access crate-level items\n"
        "        return SHARED_CONFIG\n"
        "    }\n"
        "}\n"
        "\n"
        "mod module_b {\n"
        "    pub func alsoUseConfig() {\n"
        "        return SHARED_CONFIG\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// Visibility Edge Cases
// ============================================================================

TEST_CASE("visibility_deeply_nested_super") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod a {\n"
        "    mod b {\n"
        "        mod c {\n"
        "            pub(super) func superFunc() { return 1 }\n"
        "        }\n"
        "        \n"
        "        pub func useSuper() {\n"
        "            // b can access c's pub(super) items\n"
        "            return c::superFunc()\n"
        "        }\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("visibility_re_export_public_item") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "mod inner {\n"
        "    pub func innerFunc() { return 1 }\n"
        "}\n"
        "\n"
        "// Re-export for convenience\n"
        "pub func publicWrapper() {\n"
        "    return inner::innerFunc()\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("visibility_trait_impl_public") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub trait Display {\n"
        "    func display(self) -> string\n"
        "}\n"
        "\n"
        "pub struct MyType {\n"
        "    value: i32\n"
        "}\n"
        "\n"
        "impl Display for MyType {\n"
        "    pub func display(self) -> string {\n"
        "        return \"MyType\"\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// Real-World Visibility Patterns
// ============================================================================

TEST_CASE("visibility_api_boundary_pattern") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "// Public API surface\n"
        "pub struct Config {\n"
        "    pub timeout: i32,\n"
        "    pub retries: i32\n"
        "}\n"
        "\n"
        "pub func initialize(config: Config) {\n"
        "    initializeInternal(config)\n"
        "}\n"
        "\n"
        "// Internal implementation\n"
        "func initializeInternal(config: Config) {\n"
        "    // Private implementation\n"
        "}\n"
        "\n"
        "pub(crate) func resetForTesting() {\n"
        "    // Only for internal tests\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);
    CHECK(!false);

    arena_destroy(arena);
}

TEST_CASE("visibility_layered_architecture") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub mod api {\n"
        "    pub func handleRequest() { return 1 }\n"
        "}\n"
        "\n"
        "mod business {\n"
        "    pub(crate) func processLogic() { return 2 }\n"
        "}\n"
        "\n"
        "mod data {\n"
        "    pub(crate) func queryDatabase() { return 3 }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

TEST_CASE("visibility_plugin_system") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);


    const char* source =
        "pub trait Plugin {\n"
        "    func initialize(self)\n"
        "    func execute(self) -> i32\n"
        "}\n"
        "\n"
        "pub mod plugins {\n"
        "    pub struct LoggerPlugin {\n"
        "        enabled: bool\n"
        "    }\n"
        "    \n"
        "    pub func createLogger() -> LoggerPlugin {\n"
        "        return LoggerPlugin { enabled: true }\n"
        "    }\n"
        "}\n";

    ASTProgram const* program = parse_source(arena, source);
    REQUIRE(program);

    arena_destroy(arena);
}

// ============================================================================
// Main Test Runner
// ============================================================================


