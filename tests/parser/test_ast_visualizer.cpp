/**
 * @file test_ast_visualizer.cpp
 * @brief Test suite for AST visualizer
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>
#include "llstar_test_helpers.h"
#include "vj/ast_compare.hpp"
using enum ASTCompareFlags;
#include "vj/ast_visualizer.hpp"
using enum ASTVisFormat;
#include "vj/formatter.hpp"
#include "vj/arena.hpp"



// ============================================================================
// Test Helpers
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void run_##name(void) { \
        printf("  %-40s", #name "..."); \
        fflush(stdout); \
        test_##name(); \
        printf(" \033[32mPASS\033[0m\n"); \
        tests_passed++; \
    } \
    static void test_##name(void)

#define ASSERT(cond) \
    do { \
        if (!(cond)) { \
            printf(" \033[31mFAIL\033[0m\n"); \
            printf("    Assertion failed: %s\n", #cond); \
            printf("    At %s:%d\n", __FILE__, __LINE__); \
            tests_failed++; \
            return; \
        } \
    } while(0)

static ASTProgram* parse_code(Arena* arena, const char* source, bool* had_error) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    *had_error = llstar_has_errors(parser);
    (void)source;

    return program;
}

struct FormatterRoundtrip {
    ASTProgram* original;
    const char* formatted;
    ASTProgram const* reparsed;
    bool formatted_error;
    ASTCompareResult comparison;
};

static bool create_formatter_roundtrip(Arena* source_arena, Arena* formatted_arena,
                                        const char* source, FormatterRoundtrip* result) {
    if (source_arena == nullptr || formatted_arena == nullptr || source == nullptr ||
        result == nullptr) {
        return false;
    }
    bool source_error = false;
    result->original = parse_code(source_arena, source, &source_error);
    if (source_error || result->original == nullptr) return false;
    VjFormatter* formatter = vj_formatter_create(source_arena);
    if (formatter == nullptr) return false;
    result->formatted = vj_formatter_format_ast_program(formatter, result->original, source);
    if (result->formatted == nullptr) return false;
    result->reparsed = parse_code(formatted_arena, result->formatted, &result->formatted_error);
    if (result->formatted_error || result->reparsed == nullptr) return false;
    result->comparison =
        ast_program_compare(result->original, result->reparsed, AST_CMP_IGNORE_LOCATION);
    return result->comparison.equal;
}

static void assert_formatted_contains(const char* formatted, const char* const* markers,
                                      size_t marker_count) {
    for (size_t index = 0; index < marker_count; ++index) {
        ASSERT(strstr(formatted, markers[index]) != nullptr);
    }
}

static const char OPERATOR_MATRIX_SOURCE[] = R"VJ(
struct FormatBox {
  value: int,
  func operator-(self: FormatBox) -> FormatBox { return self; }
  func operator[](self: FormatBox, index: int) -> int { return self.value + index; }
}
impl FormatBox {
  func operator+(self: FormatBox, other: FormatBox) -> FormatBox { return other; }
}
func operators(value: any, fallback: any) -> int {
  let arithmetic = 1 + -2 * 3 ** 4 / 5 % 6;
  let comparisons = 1 < 2 && 2 <= 2 || 3 > 2 && 3 >= 3;
  let equality = 1 == 1 && 2 != 3;
  let bits = (~1 & 3) | (4 ^ 5) << 1 >> 1;
  let selected = comparisons ? arithmetic : bits;
  let safe = value?.member ?? fallback ?: selected;
  let exclusive = 1..3;
  let inclusive = 1..=3;
  let mut updated = 10;
  updated = 11;
  updated += 1; updated -= 1; updated *= 2;
  updated /= 2;
  updated %= 5;
  let prefix = ++updated;
  let postfix = updated--;
  return updated;
}
)VJ";

static const char WORKFLOW_FORMATTER_SOURCE[] = R"VJ(
func prepare() { println("prepare"); }
func publishActivity() { println("publish"); }
func approved() -> bool { return true; }
func accepted() { println("accepted"); }
func fallback() { println("fallback"); }
func release() {
  parallel:
    prepare
    publishActivity()
  join all:
    prepare
    publishActivity()
  race firstSuccess:
    prepare
    publishActivity()
  retry max 3:
    prepare
  timeout 5s body:
    prepare
  onTimeout:
    fallback
  choose:
    when approved():
      accepted
    else:
      fallback
  foreach item in records:
    process(item)
  parallelFor item in records limit 4:
    process(item)
  map item in records as normalized limit 4:
    process(item)
  reduce normalized with mergeResults as merged
}
)VJ";

TEST(formatter_workflow_control_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(1024 * 1024);
    Arena* formatted_arena = arena_create(1024 * 1024);
    ASSERT(source_arena != nullptr && formatted_arena != nullptr);

    FormatterRoundtrip roundtrip{};
    ASSERT(create_formatter_roundtrip(source_arena, formatted_arena,
                                      WORKFLOW_FORMATTER_SOURCE, &roundtrip));
    const char* markers[] = {
        "parallel:", "join all:", "race firstSuccess:", "retry max 3:",
        "timeout 5000ms body:", "onTimeout:",
        "choose:", "when approved():", "else:", "foreach item in records:",
        "parallelFor item in records limit 4:",
        "map item in records as normalized limit 4:",
        "reduce normalized with mergeResults as merged"
    };
    assert_formatted_contains(roundtrip.formatted, markers,
                              sizeof(markers) / sizeof(markers[0]));
    arena_destroy(formatted_arena);
    arena_destroy(source_arena);
}

static const char* const FORMATTER_COMMENT_ONLY_BLOCK_SOURCE = R"VJ(
func main() {
    if (1 > 0) {
        // Keep comments in an otherwise empty block.
    }
}
// Keep comments after the final top-level declaration.
)VJ";

TEST(formatter_comment_only_block_roundtrip) {
    Arena* source_arena = arena_create(64 * 1024);
    Arena* formatted_arena = arena_create(64 * 1024);
    ASSERT(source_arena != nullptr && formatted_arena != nullptr);

    FormatterRoundtrip roundtrip{};
    ASSERT(create_formatter_roundtrip(source_arena, formatted_arena,
                                      FORMATTER_COMMENT_ONLY_BLOCK_SOURCE, &roundtrip));
    const char* markers[] = {
        "// Keep comments in an otherwise empty block.",
        "// Keep comments after the final top-level declaration.",
    };
    assert_formatted_contains(roundtrip.formatted, markers,
                              sizeof(markers) / sizeof(markers[0]));
    ASSERT(roundtrip.comparison.equal);
    arena_destroy(formatted_arena);
    arena_destroy(source_arena);
}

static void assert_extended_text_nodes(const char* buffer) {
    const char* markers[] = {
        "ExprStmt",       "BlockStmt",       "IfStmt",          "WhileStmt",
        "ReturnStmt",     "GuardPattern",    "OrPattern",       "VariantPattern",
        "RangePattern",   "StructPattern",   "TuplePattern",    "ArrayPattern",
        "LiteralPattern", "IdentifierPattern", "WildcardPattern", "ImportDecl",
        "EnumDecl",       "InterfaceDecl",   "TypeAliasDecl",   "ExportDecl",
        "ImplDecl",       "MacroDecl",       "ModuleDecl",      "ComptimeStmt",
        "ComptimeExpr",   "Grouping",        "UnaryExpr",       "BinaryExpr",
        "NullLit",        "BoolLit",         "IntegerLit",      "FloatLit",
        "StringLit",      "Identifier",      "InterpolatedString", "TryStmt",
        "ThrowStmt",      "DeferStmt",       "EmptyStmt",       "DeclStmt",
        "VarDecl",        "FuncDecl",        "StructDecl",      "ForInStmt",
        "ForStmt",        "BreakStmt",       "ContinueStmt",    "MatchExpr",
        "MacroCall",      "ScopeAccess",     "CallExpr",        "LambdaExpr",
        "TupleLit",       "ObjectLit",       "StructLit",       "ArrayLit",
        "IndexExpr",      "MemberExpr",      "TernaryExpr",     "Assignment: =",
        "Assignment: +=", "DestructAssignment", "DestructureDecl",
    };
    ASSERT(strstr(buffer, "UnknownDecl") == nullptr);
    ASSERT(strstr(buffer, "UnknownStmt") == nullptr);
    ASSERT(strstr(buffer, "UnknownExpr") == nullptr);
    assert_formatted_contains(buffer, markers, sizeof(markers) / sizeof(markers[0]));
}

static void assert_extended_formatter_output(FormatterRoundtrip const& roundtrip) {
    ASSERT(roundtrip.original->export_count == 13);
    const char* markers[] = {
        "pub(crate) const answer", "pub(super) func value", "pub(in nested) struct Receiver",
        "return this.value", "export func identity<T>", "func forms(items: any) -> int",
        "struct Point", "import collections from \"std.collections\"", "import \"startup/hooks\"",
        "import std.net", "import * as fs from \"std.fs\"",
        "import { sin, cos as cosine } from \"std.math\"",
        "import { Handler } from \"./handlers/http\"", "import \"./handlers/http\"",
        "import math from \"std.math\"", "import time from \"std.time\"",
        "import { sqrt, sin as sine } from \"std.math\"",
        "import * as LegacyMath from \"std.math\"", "import handlers from \"./handlers/http\"",
        "export interface ExportedReadable<T>", "interface Readable<T>",
        "export type ExportedCount = int", "export { ExportedCount as PublicCount }",
        "export { sourceValue as publicValue } from \"./source\"", "export * from \"./extra\"",
        "export * as sourceNamespace from \"./source\"", "impl<T> Readable<T> for Box<T>",
        "macro", "mod nested", "enum Result<T>", "comptime 1 + 2", "comptime {\n",
        "answer=${40 + 2}", "nested::value()", "@identity(2)", "let selected = match 2",
        "let projected = match point", "Point{x, ..} => x",
        "[candidate, ...tail] if candidate > 0 => candidate", "[1, 2] | [2, 3] => 1",
        "Result::Some(value) => value", "1..=3 => 1", "Point{x: 1, y: 2} => 1",
        "(1, 2) => 1", "[1, 2] => 1", "\"hello\" => 1", "value => value", "_ => 0",
        "try {", "throw \"failure\"", "defer {", "let tuple = (1, 2);",
        "let object = {key: 1};", "let point = Point { x: 1, y: 2 };", "let values = [1, 2];",
        "let indexed = values[0];", "let combined = (values[0] + 1) * (point.x - 2);",
        "let member = point.x;", "point.x = values[0];", "values[0] += 1;",
        "[left, right] = items;", "let [first, _, ...rest] = values;",
        "let (head, [nested, tail]) = (1, [2, 3]);", "let {x: pointX, y: pointY} = point;",
        "let scoped = point.x;", "scoped = scoped + 1;", "if (point.x > 0)", "else",
        "while(values[0] > 0)", "values[0] -= 1;", "return computed ? computed : 0;",
        "let conditional = 1 > 0 ? 1 : 0;", "let missing = null;", "let count = 42;",
        "let ratio = 3.14;", "let greeting = \"hello\";", "let alias = greeting;",
        "let enabled = true;", "let disabled = false;", "let grouped = (1 + 2) * 3;",
        "let negated = -values[0];", "let inverted = !(point.x > 0);",
        "let lambda = (value) => value;", "for item in items", "for(let i = 0;",
        "i < 2; i = i + 1)", "break;", "continue;", ";\n    return computed;", "Point{x, ..}",
    };
    ASSERT(strstr(roundtrip.formatted, "unsupported") == nullptr);
    assert_formatted_contains(roundtrip.formatted, markers, sizeof(markers) / sizeof(markers[0]));
    ASSERT(roundtrip.comparison.equal);
}

static void assert_operator_formatter_output(FormatterRoundtrip const& roundtrip) {
    const char* markers[] = {"value?.member", "1..3", "1..=3", "updated %=", "++updated",
                             "updated--", "operator-", "operator[]", "operator+"};
    assert_formatted_contains(roundtrip.formatted, markers, sizeof(markers) / sizeof(markers[0]));
    ASSERT(roundtrip.comparison.equal);
}

// ============================================================================
// Text Format Tests
// ============================================================================

TEST(text_simple_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "1 + 2;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);
    ASSERT(program->stmt_count == 1);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    opts.colorize = false;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "Program") != nullptr);
    ASSERT(strstr(buffer, "BinaryExpr") != nullptr);
    ASSERT(strstr(buffer, "IntegerLit") != nullptr);

    arena_destroy(arena);
}

TEST(text_with_colors) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "let x = 42;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    opts.colorize = true;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "\033[") != nullptr);
    ASSERT(strstr(buffer, "VarDecl") != nullptr);

    arena_destroy(arena);
}

TEST(text_extended_tree_has_no_unknown_nodes) {
    Arena* arena = arena_create(32768);
    bool had_error;
    const char* source =
        "import collections from \"std.collections\"\n"
        "import \"startup/hooks\"\n"
        "import std.net;\n"
        "import { Handler } from \"./handlers/http\"\n"
        "import time\n"
        "from std.time;\n"
        "import { sqrt,\n"
        "  sin as sine,\n"
        "}\n"
        "from std.math;\n"
        "enum Result<T> { None, Some(T), Error { code: int } }\n"
        "type Count = int;\n"
        "export const Published: int = 1;\n"
        "macro identity(value) { value; }\n"
        "interface Readable { func read(value: int) -> int; }\n"
        "struct ImplReceiver { value: int }\n"
        "impl Readable for ImplReceiver {\n"
        "  func read(value: int) -> int { return value; }\n"
        "}\n"
        "mod nested {\n"
        "  pub(crate) const answer = 42;\n"
        "  pub(super) func value() -> int { return answer; }\n"
        "  pub(in nested) struct Receiver { value: int, "
        "    func read(self: Receiver) -> int { return this.value; } }\n"
        "}\n"
        "comptime { let answer = 40 + 2; }\n"
        "func main() -> int {\n"
        "  let computed = comptime 1 + 2;\n"
        "  let count = 42;\n"
        "  let ratio = 3.14;\n"
        "  let missing = null;\n"
        "  let enabled = true;\n"
        "  let disabled = false;\n"
        "  let grouped = (1 + 2) * 3;\n"
        "  let negated = -values[0];\n"
        "  let inverted = !(point.x > 0);\n"
        "  let greeting = \"hello\";\n"
        "  let alias = greeting;\n"
        "  let message = \"answer=${40 + 2}\";\n"
        "  let lambda = (value) => value;\n"
        "  let tuple = (1, 2);\n"
        "  let object = { key: 1 };\n"
        "  let point = Point { x: 1, y: 2 };\n"
        "  let member = point.x;\n"
        "  let values = [1, 2];\n"
        "  let indexed = values[0];\n"
        "  let combined = (values[0] + 1) * (point.x - 2);\n"
        "  point.x = values[0];\n"
        "  values[0] += 1;\n"
        "  [left, right] = values;\n"
        "  let [first, _, ...rest] = values;\n"
        "  let (head, [nested, tail]) = (1, [2, 3]);\n"
        "  let { x: pointX, y: pointY } = point;\n"
        "  let selected = match 2 {\n"
        "    1 => nested::value(),\n"
        "    2 | 3 => @identity(2),\n"
        "    _ => 0,\n"
        "  };\n"
        "  let alternated = match values {\n"
        "    [1, 2] | [2, 3] => 1,\n"
        "    _ => 0,\n"
        "  };\n"
        "  let variant = match Result::Some(1) {\n"
        "    Result::Some(value) => value,\n"
        "    Result::None => 0,\n"
        "  };\n"
        "  let ranged = match count {\n"
        "    1..=3 => 1,\n"
        "    _ => 0,\n"
        "  };\n"
        "  let structured = match point {\n"
        "    Point { x: 1, y: 2 } => 1,\n"
        "    _ => 0,\n"
        "  };\n"
        "  let tupled = match tuple {\n"
        "    (1, 2) => 1,\n"
        "    _ => 0,\n"
        "  };\n"
        "  let arrayd = match values {\n"
        "    [1, 2] => 1,\n"
        "    _ => 0,\n"
        "  };\n"
        "  let literal = match greeting {\n"
        "    \"hello\" => 1,\n"
        "    _ => 0,\n"
        "  };\n"
        "  let identified = match count {\n"
        "    value => value,\n"
        "  };\n"
        "  let wildcarded = match count {\n"
        "    _ => 0,\n"
        "  };\n"
        "  let guarded = match values {\n"
        "    [candidate, ...tail] if candidate > 0 => candidate,\n"
        "    _ => 0,\n"
        "  };\n"
        "  {\n"
        "    let scoped = point.x;\n"
        "    scoped = scoped + 1;\n"
        "  }\n"
        "  if (point.x > 0) {\n"
        "    if (values[0] > 0) { point.x = values[0]; }\n"
        "  } else {\n"
        "    point.x = 0;\n"
        "  }\n"
        "  while (values[0] > 0) {\n"
        "    values[0] -= 1;\n"
        "    break;\n"
        "  }\n"
        "  let conditional = 1 > 0 ? 1 : 0;\n"
        "  if (selected > 0) { return selected ? selected : 0; }\n"
        "  for (let i = 0; i < 2; i = i + 1) { continue; break; }\n"
        "  for item in [1, 2] { continue; }\n"
        "  try { throw \"failure\"; }\n"
        "  catch (error) { defer { ; } }\n"
        "  finally { ; }\n"
        "  ;\n"
        "  return selected;\n"
        "}\n";
    ASTProgram const* program = parse_code(arena, source, &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);
    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    opts.colorize = false;
    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[32768];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    assert_extended_text_nodes(buffer);

    arena_destroy(arena);
}

TEST(formatter_extended_tree_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(128) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(128) * 1024);
    const char* source =
        "import collections from \"std.collections\"\n"
        "import \"startup/hooks\"\n"
        "import std.net;\n"
        "import std.fs as fs;\n"
        "import std.net\n"
        "import \"std.net\"\n"
        "import std.fs\n"
        "as fs;\n"
        "import std.math.{ sin,\n"
        "  cos as cosine,\n"
        "};\n"
        "import { Handler } from \"./handlers/http\"\n"
        "import math from std.math\n"
        "import \"./handlers/http\"\n"
        "import\n"
        "\"./handlers/http\"\n"
        "import time\n"
        "from std.time;\n"
        "import { sqrt,\n"
        "  sin as sine,\n"
        "}\n"
        "from std.math;\n"
        "import *\n"
        "as LegacyMath\n"
        "from std.math;\n"
        "import handlers\n"
        "from \"./handlers/http\";\n"
        "import\n"
        "handlers\n"
        "from\n"
        "\"./handlers/http\"\n"
        "import\n"
        "*\n"
        "as\n"
        "handlers\n"
        "from\n"
        "\"./handlers/http\"\n"
        "import { Handler,\n"
        "  Middleware as MiddlewareAlias,\n"
        "}\n"
        "from \"./handlers/http\";\n"
        "import\n"
        "{ Handler,\n"
        "  Middleware as MiddlewareAlias,\n"
        "}\n"
        "from\n"
        "\"./handlers/http\"\n"
        "export\n"
        "{ sourceValue\n"
        "as publicValue,\n"
        "}\n"
        "from\n"
        "\"./source\"\n"
        "export\n"
        "{ sourceValue\n"
        "as publicValue,\n"
        "otherValue\n"
        "as anotherValue,\n"
        "}\n"
        "from\n"
        "\"./source\"\n"
        "export func identity<T>(value: T) -> T { return value; }\n"
        "export interface ExportedReadable<T> { func read(value: T) -> T; }\n"
        "export type ExportedCount = int;\n"
        "export enum ExportedState { Ready, Waiting, }\n"
        "export const ExportedLimit: int = 4;\n"
        "export { ExportedCount as PublicCount };\n"
        "export { sourceValue as publicValue } from \"./source\";\n"
        "export * from \"./extra\";\n"
        "export * as sourceNamespace from \"./source\";\n"
        "export\n"
        "*\n"
        "as\n"
        "namespaceValue\n"
        "from\n"
        "\"./namespace\"\n"
        "export\n"
        "*\n"
        "from\n"
        "\"./extra\"\n"
        "enum Result<T> { None, Some(T), Error { code: int } }\n"
        "interface Readable<T> { func read(value: T) -> T; }\n"
        "struct Box<T> { value: T, }\n"
        "struct Point { x: int, y: int, }\n"
        "impl<T> Readable<T> for Box<T> {\n"
        "  func read(value: T) -> T { return value; }\n"
        "}\n"
        "macro identity(value) { value; }\n"
        "mod nested {\n"
        "  pub(crate) const answer = 42;\n"
        "  pub(super) func value() -> int { return answer; }\n"
        "  pub(in nested) struct Receiver { value: int, "
        "    func read(self: Receiver) -> int { return this.value; } }\n"
        "}\n"
        "comptime { let answer = 40 + 2; }\n"
        "func main() -> int {\n"
        "  let message = \"answer=${40 + 2}\";\n"
        "  let selected = match 2 {\n"
        "    1 => nested::value(),\n"
        "    2 | 3 => @identity(2),\n"
        "    _ => 0,\n"
        "  };\n"
        "  return selected;\n"
        "}\n"
        "func forms(items: any) -> int {\n"
        "  let tuple = (1, 2);\n"
        "  let object = { key: 1 };\n"
        "  let point = Point { x: 1, y: 2 };\n"
        "  let member = point.x;\n"
        "  let values = [1, 2];\n"
        "  let indexed = values[0];\n"
        "  let combined = (values[0] + 1) * (point.x - 2);\n"
        "  point.x = values[0];\n"
        "  values[0] += 1;\n"
        "  let [first, _, ...rest] = values;\n"
        "  let (head, [nested, tail]) = (1, [2, 3]);\n"
        "  let { x: pointX, y: pointY } = point;\n"
        "  {\n"
        "    let scoped = point.x;\n"
        "    scoped = scoped + 1;\n"
        "  }\n"
        "  if (point.x > 0) {\n"
        "    if (values[0] > 0) { point.x = values[0]; }\n"
        "  } else {\n"
        "    point.x = 0;\n"
        "  }\n"
        "  while (values[0] > 0) {\n"
        "    values[0] -= 1;\n"
        "    break;\n"
        "  }\n"
        "  let lambda = (value) => value;\n"
        "  let conditional = 1 > 0 ? 1 : 0;\n"
        "  let computed = comptime 1 + 2;\n"
        "  let count = 42;\n"
        "  let ratio = 3.14;\n"
        "  let missing = null;\n"
        "  let enabled = true;\n"
        "  let disabled = false;\n"
        "  let grouped = (1 + 2) * 3;\n"
        "  let negated = -values[0];\n"
        "  let inverted = !(point.x > 0);\n"
        "  let greeting = \"hello\";\n"
        "  let alias = greeting;\n"
        "  let projected = match point { Point{x, ..} => x, _ => 0, };\n"
        "  let guarded = match values { [candidate, ...tail] if candidate > 0 => candidate, _ => 0, };\n"
        "  let alternated = match values { [1, 2] | [2, 3] => 1, _ => 0, };\n"
        "  let variant = match Result::Some(1) { Result::Some(value) => value, Result::None => 0, };\n"
        "  let ranged = match count { 1..=3 => 1, _ => 0, };\n"
        "  let structured = match point { Point { x: 1, y: 2 } => 1, _ => 0, };\n"
        "  let tupled = match tuple { (1, 2) => 1, _ => 0, };\n"
        "  let arrayd = match values { [1, 2] => 1, _ => 0, };\n"
        "  let literal = match greeting { \"hello\" => 1, _ => 0, };\n"
        "  let identified = match count { value => value, };\n"
        "  let wildcarded = match count { _ => 0, };\n"
        "  if (computed > 0) { return computed ? computed : 0; }\n"
        "  for (let i = 0; i < 2; i = i + 1) { continue; break; }\n"
        "  [left, right] = items;\n"
        "  for item in items { continue; }\n"
        "  try { throw \"failure\"; }\n"
        "  catch (error) { defer { ; } }\n"
        "  finally { ; }\n"
        "  ;\n"
        "  return computed;\n"
        "}\n";
    FormatterRoundtrip roundtrip{};
    ASSERT(create_formatter_roundtrip(source_arena, formatted_arena, source, &roundtrip));
    assert_extended_formatter_output(roundtrip);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_array_literal_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(32768);
    Arena* formatted_arena = arena_create(32768);
    bool source_error;
    bool formatted_error;
    const char* source =
        "func arrays() -> int {\n"
        "  let empty = [];\n"
        "  let nested = [[1, 2,], [], [3,],];\n"
        "  let mixed = [1, \"two\", true,];\n"
        "  return nested[0][0] + empty[0];\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(!source_error);
    ASSERT(original != nullptr);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "unsupported") == nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(!formatted_error);
    ASSERT(reparsed != nullptr);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    if (!comparison.equal) {
        printf("\n    array formatter roundtrip mismatch: %s at depth %zu\n%s\n",
               comparison.reason ? comparison.reason : "unknown", comparison.depth, formatted);
    }
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_explicit_generic_call_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "func identity<T>(value: T) -> T { return value; }\n"
        "func main() -> int {\n"
        "  let unionValue = identity<int | string>(42);\n"
        "  let nullableValue = identity<int?>(null);\n"
        "  return 0;\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(!source_error);
    ASSERT(original != nullptr);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "identity<int | string>(42)") != nullptr);
    ASSERT(strstr(formatted, "identity<int?>(null)") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(!formatted_error);
    ASSERT(reparsed != nullptr);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_explicit_generic_closure_comptime_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    const char* source =
        "func identity<T>(value: T) -> T { return value; }\n"
        "func makeIdentity() -> func(int) -> int {\n"
        "  return (value: int) => identity<int>(value);\n"
        "}\n"
        "func main() -> int {\n"
        "  let closure = (value: int) => identity<int>(value + 1);\n"
        "  let rejected = comptime identity<int>(42);\n"
        "  return closure(41);\n"
        "}\n";

    FormatterRoundtrip roundtrip{};
    ASSERT(create_formatter_roundtrip(source_arena, formatted_arena, source, &roundtrip));
    const char* formatted = roundtrip.formatted;
    ASSERT(strstr(formatted, "identity<int>(value)") != nullptr);
    ASSERT(strstr(formatted, "identity<int>(value + 1)") != nullptr);
    ASSERT(strstr(formatted, "comptime identity<int>(42)") != nullptr);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_generic_multi_arity_closure_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "func identity<T>(value: T) -> T { return value; }\n"
        "func applyPair<T>(callback: func(left: T, right: T) -> T, left: T, right: T) -> T {\n"
        "  return callback(left, right);\n"
        "}\n"
        "func main() -> int {\n"
        "  let add = (left: int, right: int) => identity<int>(left + right);\n"
        "  return applyPair<int>(add, 20, 22);\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(original != nullptr);
    ASSERT(!source_error);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "applyPair<int>(add, 20, 22)") != nullptr);
    ASSERT(strstr(formatted, "identity<int>(left + right)") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(reparsed != nullptr);
    ASSERT(!formatted_error);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_generic_heterogeneous_closure_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "func identity<T>(value: T) -> T { return value; }\n"
        "func selectPair<T, U>(callback: func(left: T, right: U) -> string, left: T, right: U) -> string {\n"
        "  return callback(left, right);\n"
        "}\n"
        "func main() -> int {\n"
        "  let render = (left: int, right: string) => identity<string>(right);\n"
        "  let result = selectPair<int, string>(render, 7, \"heterogeneous\");\n"
        "  if result != \"heterogeneous\" { return 1; }\n"
        "  return 0;\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(original != nullptr);
    ASSERT(!source_error);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "identity<string>(right)") != nullptr);
    ASSERT(strstr(formatted, "selectPair<int, string>(render, 7, \"heterogeneous\")") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(reparsed != nullptr);
    ASSERT(!formatted_error);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_variadic_callback_fixed_and_heterogeneous_tail_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "func invoke(next: func(label: string, rest: any...) -> void) -> void {\n"
        "  next(\"mixed\", 7, \"tail\");\n"
        "}\n"
        "func capture(label: string, rest: any...) -> void { }\n"
        "func main() -> int { invoke(capture); return 0; }\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(original != nullptr);
    ASSERT(!source_error);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "rest: any...") != nullptr);
    ASSERT(strstr(formatted, "next(\"mixed\", 7, \"tail\")") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(reparsed != nullptr);
    ASSERT(!formatted_error);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_cross_module_variadic_any_callable_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "import { makeCollector } from \"./crossModuleVariadicCallableHelper\"\n"
        "func main() -> int {\n"
        "  let collector: any = makeCollector();\n"
        "  if collector(\"wide\", 1, 2, 3, 4, 5, 6, 7) != 7 { return 1; }\n"
        "  return 0;\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(original != nullptr);
    ASSERT(!source_error);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "import { makeCollector } from") != nullptr);
    ASSERT(strstr(formatted, "collector(\"wide\", 1, 2, 3, 4, 5, 6, 7)") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(reparsed != nullptr);
    ASSERT(!formatted_error);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_cross_module_wide_fixed_any_callable_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "import { sumSeven, makeWideAdder } from \"./crossModuleWideFixedCallableHelper\"\n"
        "func main() -> int {\n"
        "  let direct: any = sumSeven;\n"
        "  let captured: any = makeWideAdder(10);\n"
        "  if direct(1, 2, 3, 4, 5, 6, 7) != 28 { return 1; }\n"
        "  if captured(1, 2, 3, 4, 5, 6, 7) != 38 { return 2; }\n"
        "  return 0;\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(original != nullptr);
    ASSERT(!source_error);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "let direct: any = sumSeven") != nullptr);
    ASSERT(strstr(formatted, "captured(1, 2, 3, 4, 5, 6, 7)") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(reparsed != nullptr);
    ASSERT(!formatted_error);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_cross_module_nine_fixed_any_callable_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "import { sumNine, makeNineAdder } from \"./crossModuleNineFixedCallableHelper\"\n"
        "func main() -> int {\n"
        "  let direct: any = sumNine;\n"
        "  let captured: any = makeNineAdder(10);\n"
        "  if direct(1, 2, 3, 4, 5, 6, 7, 8, 9) != 45 { return 1; }\n"
        "  if captured(1, 2, 3, 4, 5, 6, 7, 8, 9) != 55 { return 2; }\n"
        "  return 0;\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(original != nullptr);
    ASSERT(!source_error);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "direct(1, 2, 3, 4, 5, 6, 7, 8, 9)") != nullptr);
    ASSERT(strstr(formatted, "captured(1, 2, 3, 4, 5, 6, 7, 8, 9)") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(reparsed != nullptr);
    ASSERT(!formatted_error);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_cross_module_mixed_fixed_any_callable_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(64) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(64) * 1024);
    bool source_error;
    bool formatted_error;
    const char* source =
        "import { validateMixed, makeMixed } from \"./crossModuleMixedFixedCallableHelper\"\n"
        "func main() -> int {\n"
        "  let direct: any = validateMixed;\n"
        "  let captured: any = makeMixed(10);\n"
        "  if direct(2, 2.5, \"mix\", true) != 42 { return 1; }\n"
        "  if captured(5, 2.5, \"mix\", true) != 15 { return 2; }\n"
        "  return 0;\n"
        "}\n";

    ASTProgram* original = parse_code(source_arena, source, &source_error);
    ASSERT(original != nullptr);
    ASSERT(!source_error);

    VjFormatter* formatter = vj_formatter_create(source_arena);
    ASSERT(formatter != nullptr);
    const char* formatted = vj_formatter_format_ast_program(formatter, original, source);
    ASSERT(formatted != nullptr);
    ASSERT(strstr(formatted, "direct(2, 2.5, \"mix\", true)") != nullptr);
    ASSERT(strstr(formatted, "captured(5, 2.5, \"mix\", true)") != nullptr);

    ASTProgram const* reparsed = parse_code(formatted_arena, formatted, &formatted_error);
    ASSERT(reparsed != nullptr);
    ASSERT(!formatted_error);
    ASTCompareResult const comparison =
        ast_program_compare(original, reparsed, AST_CMP_IGNORE_LOCATION);
    ASSERT(comparison.equal);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(formatter_operator_matrix_roundtrip_ast_parity) {
    Arena* source_arena = arena_create(static_cast<size_t>(128) * 1024);
    Arena* formatted_arena = arena_create(static_cast<size_t>(128) * 1024);
    FormatterRoundtrip roundtrip{};
    ASSERT(create_formatter_roundtrip(source_arena, formatted_arena, OPERATOR_MATRIX_SOURCE,
                                      &roundtrip));
    assert_operator_formatter_output(roundtrip);

    arena_destroy(source_arena);
    arena_destroy(formatted_arena);
}

TEST(text_with_locations) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "1 + 2;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    opts.show_locations = true;
    opts.colorize = false;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "[1:") != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// DOT Format Tests
// ============================================================================

TEST(dot_basic_output) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "let x = 1 + 2;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_DOT;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[8192];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "digraph AST") != nullptr);
    ASSERT(strstr(buffer, "rankdir=TB") != nullptr);
    ASSERT(strstr(buffer, "Program") != nullptr);
    ASSERT(strstr(buffer, "VarDecl") != nullptr);
    ASSERT(strstr(buffer, "->") != nullptr);

    arena_destroy(arena);
}

TEST(dot_function_declaration) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "func add(x: int) { return x + 1 }", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);
    ASSERT(program->decl_count == 1);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_DOT;
    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[8192];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "FuncDecl") != nullptr);
    ASSERT(strstr(buffer, "add") != nullptr);
    ASSERT(strstr(buffer, "Return") != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// JSON Format Tests
// ============================================================================

TEST(json_basic_output) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "42;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_JSON;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(buffer[0] == '{');
    ASSERT(strstr(buffer, "\"type\": \"Program\"") != nullptr);
    ASSERT(strstr(buffer, "\"declarations\"") != nullptr);
    ASSERT(strstr(buffer, "\"statements\"") != nullptr);
    ASSERT(strstr(buffer, "\"value\": 42") != nullptr);

    arena_destroy(arena);
}

TEST(json_with_locations) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "x;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_JSON;
    opts.show_locations = true;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "\"location\"") != nullptr);
    ASSERT(strstr(buffer, "\"line\":") != nullptr);
    ASSERT(strstr(buffer, "\"column\":") != nullptr);

    arena_destroy(arena);
}

TEST(json_complex_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "a + b * c;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_JSON;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[8192];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "\"operator\":") != nullptr);
    ASSERT(strstr(buffer, "\"left\":") != nullptr);
    ASSERT(strstr(buffer, "\"right\":") != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Convenience Functions Tests
// ============================================================================

TEST(print_tree_convenience) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "let x = 1;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    printf("\n    --- ast_print_tree output ---\n");
    ast_print_tree(program);
    printf("    --- end output ---\n");

    arena_destroy(arena);
}

TEST(print_json_convenience) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "true;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    printf("\n    --- ast_print_json output ---\n");
    ast_print_json(program);
    printf("    --- end output ---\n");

    arena_destroy(arena);
}

// ============================================================================
// Node-specific Visualization Tests
// ============================================================================

TEST(visualize_expr_only) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "1 + 2;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);
    ASSERT(program->stmt_count == 1);

    ASTStmt const* stmt = program->statements[0];
    ASSERT(stmt->type == STMT_EXPRESSION);
    ASTExpr const* expr = stmt->as.expression.expr;

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions const opts = ast_vis_default_options();
    ast_visualize_expr(expr, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "BinaryExpr") != nullptr);

    arena_destroy(arena);
}

TEST(visualize_stmt_only) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "if (true) { x; }", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);
    ASSERT(program->stmt_count == 1);

    ASTStmt const* stmt = program->statements[0];
    ASSERT(stmt->type == STMT_IF);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions const opts = ast_vis_default_options();
    ast_visualize_stmt(stmt, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "IfStmt") != nullptr);

    arena_destroy(arena);
}

TEST(visualize_decl_only) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "func foo() { return 1 }", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);
    ASSERT(program->decl_count == 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT(decl->type == DECL_FUNCTION);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions const opts = ast_vis_default_options();
    ast_visualize_decl(decl, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "FuncDecl") != nullptr);
    ASSERT(strstr(buffer, "foo") != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(empty_program) {
    Arena* arena = arena_create(4096);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "", &had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions const opts = ast_vis_default_options();
    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[1024];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "Program") != nullptr);
    ASSERT(strstr(buffer, "decls: 0") != nullptr);

    arena_destroy(arena);
}

TEST(nested_expressions) {
    Arena* arena = arena_create(8192);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "((1 + 2) * (3 - 4)) / 5;", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[8192];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "Grouping") != nullptr);
    ASSERT(strstr(buffer, "BinaryExpr") != nullptr);

    arena_destroy(arena);
}

TEST(max_depth_limit) {
    Arena* arena = arena_create(8192);
    bool had_error;

    ASTProgram const* program = parse_code(arena, "((((1))));", &had_error);
    ASSERT(!had_error);
    ASSERT(program != nullptr);

    FILE* tmp = tmpfile();
    ASSERT(tmp != nullptr);

    ASTVisOptions opts = ast_vis_default_options();
    opts.format = AST_VIS_TEXT;
    opts.max_depth = 2;

    ast_visualize_program(program, tmp, &opts);

    if (fseek(tmp, 0, SEEK_SET) != 0) std::abort();
    char buffer[4096];
    size_t const len = fread(buffer, 1, sizeof(buffer) - 1, tmp);
    buffer[len] = '\0';
    fclose(tmp);

    ASSERT(strstr(buffer, "...") != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("\n=== AST Visualizer Tests ===\n\n");

    printf("Text Format Tests:\n");
    run_text_simple_expression();
    run_text_with_colors();
    run_text_with_locations();
    run_text_extended_tree_has_no_unknown_nodes();
    run_formatter_extended_tree_roundtrip_ast_parity();
    run_formatter_array_literal_roundtrip_ast_parity();
    run_formatter_explicit_generic_call_roundtrip_ast_parity();
    run_formatter_explicit_generic_closure_comptime_roundtrip_ast_parity();
    run_formatter_generic_multi_arity_closure_roundtrip_ast_parity();
    run_formatter_generic_heterogeneous_closure_roundtrip_ast_parity();
    run_formatter_variadic_callback_fixed_and_heterogeneous_tail_roundtrip_ast_parity();
    run_formatter_cross_module_variadic_any_callable_roundtrip_ast_parity();
    run_formatter_cross_module_wide_fixed_any_callable_roundtrip_ast_parity();
    run_formatter_cross_module_nine_fixed_any_callable_roundtrip_ast_parity();
    run_formatter_cross_module_mixed_fixed_any_callable_roundtrip_ast_parity();
    run_formatter_operator_matrix_roundtrip_ast_parity();
    run_formatter_workflow_control_roundtrip_ast_parity();
    run_formatter_comment_only_block_roundtrip();

    printf("\nDOT Format Tests:\n");
    run_dot_basic_output();
    run_dot_function_declaration();

    printf("\nJSON Format Tests:\n");
    run_json_basic_output();
    run_json_with_locations();
    run_json_complex_expression();

    printf("\nConvenience Function Tests:\n");
    run_print_tree_convenience();
    run_print_json_convenience();

    printf("\nNode-specific Tests:\n");
    run_visualize_expr_only();
    run_visualize_stmt_only();
    run_visualize_decl_only();

    printf("\nEdge Case Tests:\n");
    run_empty_program();
    run_nested_expressions();
    run_max_depth_limit();

    printf("\n=== Results ===\n");
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"
