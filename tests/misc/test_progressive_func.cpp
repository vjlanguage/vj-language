#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/vj_grammar.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>


static void test_parse(const char* name, const char* code) {
    printf("\n=== %s ===\n", name);
    printf("Code: %s\n", code);
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(code, arena);

    ASTNode const* ast = llstar_parse_rule(parser, RULE_PROGRAM);

    if (ast && !llstar_has_errors(parser)) {
        printf("✓ SUCCESS\n");
    } else {
        printf("✗ FAILED\n");
    }
    
    arena_destroy(arena);
}

int main(void) {
    // Progressive tests to find the exact failure point
    
    test_parse("Test 1", "func main() { }");
    test_parse("Test 2", "func add() { }");
    test_parse("Test 3", "func add(a: int) { }");
    test_parse("Test 4", "func add(a: int, b: int) { }");
    test_parse("Test 5", "func add() { return 1; }");
    test_parse("Test 6", "func add() { return a; }");
    test_parse("Test 7", "func add() { return a + b; }");
    test_parse("Test 8", "func add(a: int) { return a; }");
    test_parse("Test 9", "func add(a: int, b: int) { return a + b; }");
    test_parse("Test 10", "func add(a: int, b: int) -> int { return a + b; }");
    
    return 0;
}
