/**
 * @file test_w15_lexer_parser_batch.cpp
 * @brief Week 15 Day 72 — batch Lexer + Parser integration on example VJ files
 */

#include <dirent.h>
#include "doctest/doctest.h"
#include "vj/ast.hpp"
#include "parser/llstar_test_helpers.h"
#include "vj/arena.hpp"


#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#define MAX_BATCH_FILES 50
#define MAX_PATH_LEN 512

namespace {

const char* scan_dirs[] = {
    "examples/tutorial", "examples/basic", "examples/tests", "examples/demos", nullptr,
};

typedef struct {
    char paths[MAX_BATCH_FILES][MAX_PATH_LEN];
    size_t count;
} VjFileList;

bool ends_with_vj(const char* name) {
    size_t const len = strlen(name);
    return len >= 3 && strcmp(name + len - 3, ".vj") == 0;
}

void collect_from_dir(VjFileList* list, const char* dir) {
    if (!list || !dir || list->count >= MAX_BATCH_FILES) return;

    DIR* d = opendir(dir);
    if (!d) return;

    struct dirent* entry;
    // NOLINTNEXTLINE(concurrency-mt-unsafe): private DIR stream in a serial test.
    while ((entry = readdir(d)) != nullptr && list->count < MAX_BATCH_FILES) {
        if (entry->d_name[0] == '.') continue;
        if (!ends_with_vj(entry->d_name)) continue;

        snprintf(list->paths[list->count], MAX_PATH_LEN, "%s/%s", dir, entry->d_name);
        list->count++;
    }
    closedir(d);
}

void collect_vj_files(VjFileList* list) {
    memset(list, 0, sizeof(*list));
    std::filesystem::path const repository_root =
        std::filesystem::path(__FILE__).parent_path().parent_path().parent_path().parent_path();
    for (size_t i = 0; scan_dirs[i] != nullptr; i++) {
        std::string const directory = (repository_root / scan_dirs[i]).string();
        collect_from_dir(list, directory.c_str());
        if (list->count >= MAX_BATCH_FILES) break;
    }
}

char* read_file(const char* path) {
    FILE* file = fopen(path, "rb");
    if (!file) return nullptr;

    fseek(file, 0, SEEK_END);
    long const size = ftell(file);
    fseek(file, 0, SEEK_SET);
    if (size < 0) {
        fclose(file);
        return nullptr;
    }

    char* buffer = static_cast<char*>(malloc((size_t)size + 1));
    if (!buffer) {
        fclose(file);
        return nullptr;
    }

    size_t const read = fread(buffer, 1, (size_t)size, file);
    buffer[read] = '\0';
    fclose(file);
    return buffer;
}

bool parse_vj_source(const char* source, const char* path) {
    Arena* arena = arena_create(8 * static_cast<size_t>(1024) * 1024);
    if (!arena) return false;


    LLStarParser* parser = llstar_parser_create(source, arena);
    if (!parser) {
        arena_destroy(arena);
        return false;
    }

    ASTProgram const* program = reinterpret_cast<ASTProgram const*>(llstar_parse_program(parser));
    bool const ok = (program != nullptr && !llstar_has_errors(parser));

    if (!ok) {
        printf("    parse failed: %s\n", path);
        Location const location = llstar_error_location(parser);
        printf("      [line %zu] %s\n", location.line, llstar_error_message(parser));
    }

    llstar_parser_destroy(parser);
    arena_destroy(arena);
    return ok;
}

TEST_CASE("test_w15_lexer_parser_batch") {
    VjFileList files;
    collect_vj_files(&files);

    REQUIRE_MESSAGE(files.count > 0, "expected at least one .vj file in example directories");
    printf("\n    batch size: %zu files (max %d)\n", files.count, MAX_BATCH_FILES);

    size_t passed = 0;
    for (size_t i = 0; i < files.count; i++) {
        char* source = read_file(files.paths[i]);
        if (!source) {
            printf("    SKIP (unreadable): %s\n", files.paths[i]);
            continue;
        }

        bool const ok = parse_vj_source(source, files.paths[i]);
        free(source);

        if (ok) {
            passed++;
        } else {
            printf("    FAIL: %s\n", files.paths[i]);
        }
    }

    printf("    lexer+parser batch: %zu/%zu passed\n", passed, files.count);
    REQUIRE_MESSAGE(passed == files.count, "all batch files should parse without errors");
}

} // namespace

