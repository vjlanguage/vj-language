/**
 * @file parser_debug_demo.cpp
 * @brief Demonstrates the current LL(*) parser diagnostics and AST output.
 * 
 * Compile and run:
 *   zig build
 *   <artifact-root>/bin/parser_debug_demo examples/demos/moduleDemo.vj
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/lexer.hpp"
#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/ast_visualizer.hpp"


static char* read_file(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        fprintf(stderr, "Error: Could not open file '%s'\n", filename);
        return nullptr;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* buffer = (char*)malloc(size + 1);
    if (!buffer) {
        fprintf(stderr, "Error: Could not allocate memory\n");
        fclose(file);
        return nullptr;
    }

    size_t bytes_read = fread(buffer, 1, size, file);
    buffer[bytes_read] = '\0';
    
    fclose(file);
    return buffer;
}

int main(int argc, char** argv) {
    const char* source = nullptr;
    char* file_source = nullptr;
    const char* filename = "stdin";
    
    // Check command line args
    bool show_ast = false;
    bool verbose = false;
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--ast") == 0) {
            show_ast = true;
        } else if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Parser Debug Demo\n\n");
            printf("Usage: %s [options] [filename]\n\n", argv[0]);
            printf("Options:\n");
            printf("  --ast       Show AST after parsing\n");
            printf("  -v          Verbose output (enable all tracing)\n");
            printf("  --help      Show this help\n\n");
            printf("Environment:\n");
            printf("  VJ_PARSER_TRACE=1       Enable parser tracing\n");
            printf("  VJ_PARSER_TRACE_FILE=f  Write trace to file\n");
            printf("  NO_COLOR                Disable ANSI colors\n");
            return 0;
        } else if (argv[i][0] != '-') {
            file_source = read_file(argv[i]);
            if (!file_source) return 1;
            source = file_source;
            filename = argv[i];
        }
    }
    
    // Use default source if no file
    if (!source) {
        source = 
            "func add(a: int, b: int) -> int {\n"
            "    return a + b;\n"
            "}\n"
            "\n"
            "let x = 42;\n"
            "let result = add(x, 10);\n";
        filename = "<inline>";
    }
    
    printf("=== Parsing %s ===\n\n", filename);
    
    // Initialize components
    Arena arena;
    if (!arena_init(&arena, 64 * 1024)) {
        fprintf(stderr, "Error: Failed to initialize arena\n");
        free(file_source);
        return 1;
    }
    
    LLStarParser* parser = llstar_parser_create(source, &arena);
    if (!parser) {
        fprintf(stderr, "Error: Failed to create LL(*) parser\n");
        arena_destroy_contents(&arena);
        free(file_source);
        return 1;
    }
    if (verbose) {
        llstar_set_recovery(parser, true);
    }

    // Parse the program. The parser returns the opaque root node as an
    // ASTProgram because the program grammar rule owns the top-level shape.
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    
    printf("\n=== Parsing Complete ===\n\n");
    
    // Report errors
    if (llstar_has_errors(parser)) {
        printf("Errors encountered:\n");
        printf("  count: %d\n", llstar_error_count(parser));
        if (const char* message = llstar_error_message(parser)) {
            printf("  message: %s\n", message);
        }
    } else {
        printf("No errors.\n");
    }
    
    // Show AST if requested
    if (show_ast && program) {
        printf("\n=== AST ===\n\n");
        ASTVisOptions opts = ast_vis_default_options();
        opts.show_locations = true;
        ast_visualize_program(program, stdout, &opts);
    }
    
    // Summary
    if (program) {
        printf("\nProgram parsed successfully:\n");
        printf("  Declarations: %zu\n", program->decl_count);
        printf("  Statements:   %zu\n", program->stmt_count);
    }
    
    // Cleanup
    const bool had_errors = llstar_has_errors(parser);
    llstar_parser_destroy(parser);
    arena_destroy_contents(&arena);
    free(file_source);

    return had_errors ? 1 : 0;
}
