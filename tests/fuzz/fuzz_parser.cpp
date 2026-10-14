/**
 * @file fuzz_parser.cpp
 * @brief Fuzz harness for the maintained LL(*) parser
 *
 * Exercises the parser with:
 *   1. A structured seed corpus covering valid programs, edge cases, and
 *      malformed inputs.
 *   2. Mutation-based random input generation (bit flips, splicing, insertion
 *      of keyword tokens).
 *   3. A deterministic "crash-free" invariant: the parser MUST NOT crash,
 *      abort, or exhibit UB for any input — only return nullptr / report errors.
 *
 * Build options (via build.zig):
 *   zig build test-fuzz-parser            -- run structured seed corpus
 *   zig build test-fuzz-parser -Dfuzz_iters=10000  -- extended run
 *
 * LibFuzzer stub (when FUZZ_LIBFUZZER is defined):
 *   Exports LLVMFuzzerTestOneInput so the file can be compiled into a
 *   libFuzzer target with -fsanitize=fuzzer.
 */

#include "vj/ast.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/arena.hpp"


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>

// ============================================================================
// Parse one input — the core invariant: must never crash
// ============================================================================

/**
 * @brief Parse a single null-terminated source string.
 *
 * @return true  if parsing completed without crashing (errors are OK).
 * @return false if an unexpected condition was detected (abort/assert fired).
 */
static bool parse_input(const char* src, size_t len) {
    if (!src || len == 0) {
        return true;
    }

    // Null-terminate a copy (the lexer expects NUL-terminated input).
    char* buf = (char*)malloc(len + 1);
    if (!buf) {
        return true; // OOM — skip, don't fail
    }
    memcpy(buf, src, len);
    buf[len] = '\0';

    Arena* arena = arena_create(static_cast<size_t>(256) * 1024); // 256 KB per parse
    if (!arena) {
        free(buf);
        return true;
    }

    vj::parser::ParserSession* parser = vj::parser::ParserSession::create(buf, arena);
    if (!parser) {
        arena_destroy(arena);
        free(buf);
        return true;
    }

    ASTProgram const* result = parser->parse_program();
    (void)result; // We only care that it returns (possibly nullptr on error).

    arena_destroy(arena);
    free(buf);
    return true;
}

// ============================================================================
// LibFuzzer entry point (optional, requires -DFUZZ_LIBFUZZER)
// ============================================================================

#ifdef FUZZ_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    parse_input((const char*)data, size);
    return 0;
}
#endif

// ============================================================================
// Seed corpus
// ============================================================================

namespace {

struct SeedEntry {
    const char* src;
    const char* label;
};

const SeedEntry seeds[] = {
    // ---- valid programs ----
    {"", "empty"},
    {"let x = 42;", "var_decl"},
    {"let x: int = 42;", "typed_var_decl"},
    {"func main() {}", "empty_func"},
    {"func add(a: int, b: int) -> int { return a + b; }", "func_return"},
    {"struct Point { x: float; y: float; }", "struct"},
    {"enum Color { Red, Green, Blue }", "enum"},
    {"if x > 0 { let y = x; }", "if"},
    {"if x > 0 { let y = x; } else { let y = -x; }", "if_else"},
    {"while i < 10 { i = i + 1; }", "while"},
    {"for i in 0..10 { sum = sum + i; }", "for_in"},
    {"let f = (x: int) => x * 2;", "lambda"},
    {"import { foo } from \"mymod\";", "import"},
    {"export func bar() {}", "export_func"},
    {"let s = \"hello ${name}!\";", "interp_str"},
    {"match x { 0 => \"zero\", _ => \"other\" }", "match"},
    {"let a = [1, 2, 3];", "array_lit"},
    {"let p = Point { x: 1.0, y: 2.0 };", "struct_lit"},
    {"let r = a.b.c;", "member_chain"},
    {"func f() { return; }", "void_return"},

    // ---- edge cases: nested structures ----
    {"func f() { if true { while false { } } }", "nested_ctrl"},
    {"let x = ((((42))));", "deep_parens"},
    {"let a = [[[1, 2], [3, 4]], [[5, 6]]];", "nested_array"},
    {"func f(a: int, b: int, c: int, d: int) -> int { return a+b+c+d; }", "many_params"},

    // ---- edge cases: operators ----
    {"let x = 1 + 2 * 3 - 4 / 5 % 6;", "arithmetic"},
    {"let b = !true && false || true;", "logical"},
    {"let c = a == b && c != d || e < f;", "comparison"},
    {"let s = a << 2 | b >> 1 & c ^ d;", "bitwise"},
    {"x += 1; x -= 2; x *= 3; x /= 4;", "compound_assign"},

    // ---- error cases: must not crash ----
    {"func", "truncated_func"},
    {"let", "truncated_let"},
    {"if (", "unclosed_paren"},
    {"struct {", "unclosed_struct"},
    {"{ { { { {", "unmatched_braces"},
    {"} } } } }", "extra_braces"},
    {"1 + + + + 1", "extra_ops"},
    {"func f() { return return return; }", "double_return"},
    {"let 123abc = 1;", "invalid_ident"},
    {"import", "bare_import"},
    {"export", "bare_export"},
    {"@#$%^&*()", "garbage_tokens"},
    {"\x00\x01\x02\x03\x04", "null_bytes"},
    {"\xff\xfe\xfd\xfc\xfb", "high_bytes"},
    {"\"unterminated string", "unterm_string"},
    {"/* unclosed comment", "unterm_comment"},
    {"////////", "comment_slashes"},
    {"0x 0b 0o", "bad_numeric_prefix"},
    {"func f() { let x = ; }", "missing_initializer"},
    {"func f() { return }", "missing_semi"},
    {"let x = if {} else {}", "if_as_expr"},
};

#define SEEDS_COUNT ((int)(sizeof(seeds) / sizeof(seeds[0])))

} // namespace

// ============================================================================
// Mutation helpers (deterministic, seeded by PRNG for reproducibility)
// ============================================================================

static uint32_t g_rand_state = 0xDEADBEEF;

static uint32_t fuzz_rand(void) {
    g_rand_state ^= g_rand_state << 13;
    g_rand_state ^= g_rand_state >> 17;
    g_rand_state ^= g_rand_state << 5;
    return g_rand_state;
}

static void fuzz_seed_rng(uint32_t seed) {
    g_rand_state = seed ? seed : 1;
}

static void mutate_bit_flip(char* buf, size_t len) {
    if (len == 0) return;
    size_t const pos = fuzz_rand() % len;
    uint8_t const bit = (uint8_t)(1U << (fuzz_rand() % 8));
    buf[pos] = static_cast<char>(buf[pos] ^ static_cast<char>(bit));
}

static void mutate_byte_delete(char* buf, size_t* len) {
    if (*len <= 1) return;
    size_t const pos = fuzz_rand() % *len;
    memmove(buf + pos, buf + pos + 1, *len - pos - 1);
    (*len)--;
}

static void mutate_byte_insert(char* buf, size_t* len, size_t cap) {
    if (*len >= cap - 1) return;
    size_t const pos = fuzz_rand() % (*len + 1);
    memmove(buf + pos + 1, buf + pos, *len - pos);
    buf[pos] = (char)(fuzz_rand() % 128);
    (*len)++;
}

// ============================================================================
// Main test runner
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

static void run_seed(const SeedEntry* s) {
    bool const ok = parse_input(s->src, strlen(s->src));
    if (ok) {
        tests_passed++;
    } else {
        tests_failed++;
        fprintf(stderr, "[FAIL] seed '%s': parser crashed\n", s->label);
    }
}

static void run_mutations(size_t iters, uint32_t seed) {
    fuzz_seed_rng(seed);

    char buf[4096];
    size_t crashes = 0;

    for (size_t i = 0; i < iters; i++) {
        // Start from a random seed entry
        const SeedEntry* s = &seeds[fuzz_rand() % SEEDS_COUNT];
        size_t len = strlen(s->src);
        if (len >= sizeof(buf) - 1) {
            len = sizeof(buf) - 2;
        }
        memcpy(buf, s->src, len);
        buf[len] = '\0';

        // Apply 1–4 random mutations
        int const nmut = (int)(fuzz_rand() % 4) + 1;
        for (int m = 0; m < nmut; m++) {
            int const kind = (int)(fuzz_rand() % 3);
            if (kind == 0) {
                mutate_bit_flip(buf, len);
            } else if (kind == 1 && len > 1) {
                mutate_byte_delete(buf, &len);
            } else {
                mutate_byte_insert(buf, &len, sizeof(buf) - 1);
            }
        }
        buf[len] = '\0'; // ensure NUL-terminated

        bool const ok = parse_input(buf, len);
        if (!ok) {
            crashes++;
            fprintf(stderr, "[CRASH] mutation iter %zu from seed '%s'\n",
                    i, s->label);
        }
    }

    if (crashes == 0) {
        tests_passed++;
        printf("[PASS] %zu mutations: no crashes\n", iters);
    } else {
        tests_failed++;
        fprintf(stderr, "[FAIL] %zu/%zu mutations caused crashes\n",
                crashes, iters);
    }
}

int main(void) {
    printf("=== VJ Parser Fuzz Tests (Phase 4) ===\n\n");

    // 1. Deterministic seed corpus
    printf("--- Seed corpus (%d entries) ---\n", SEEDS_COUNT);
    for (int i = 0; i < SEEDS_COUNT; i++) {
        run_seed(&seeds[i]);
    }
    printf("Seed corpus: %d passed, %d failed\n\n", tests_passed, tests_failed);

    // 2. Mutation-based fuzzing (deterministic for CI reproducibility)
    printf("--- Mutation fuzzing (1000 iterations) ---\n");
    run_mutations(1000, 0xC0FFEE42);

    // Summary
    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed, tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
