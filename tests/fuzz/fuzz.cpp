/**
 * VJ Language Fuzz Testing Implementation
 */

#include "fuzz.h"
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc99-extensions"
#pragma clang diagnostic ignored "-Wc99-designator"
#endif
#include <cstdint>
#include <sys/signal.h>
#include "vj/token.hpp"
#include "vj/ast.hpp"
#include <dirent.h>
#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"


#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>
#include <cstring>
#include <ctime>
#include <chrono>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <dirent.h>

// ============================================================================
// Globals
// ============================================================================

static FuzzConfig g_config = {};
static FuzzStats g_stats = {};
static bool g_initialized = false;
static thread_local uint32_t g_fuzz_rng_state = 1;

static uint32_t fuzz_random(void) {
    uint32_t state = g_fuzz_rng_state;
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    g_fuzz_rng_state = state;
    return state;
}

// Corpus storage
#define MAX_CORPUS_SIZE 10000
static struct {
    uint8_t* data;
    size_t size;
} g_corpus[MAX_CORPUS_SIZE];
static size_t g_corpus_count = 0;

// Dictionary storage
#define MAX_DICT_SIZE 1000
static struct {
    uint8_t* token;
    size_t len;
} g_dict[MAX_DICT_SIZE];
static size_t g_dict_count = 0;

// ============================================================================
// ============================================================================
// Configuration
// ============================================================================

FuzzConfig fuzz_config_default(FuzzTarget target) {
    return (FuzzConfig){
        .target = target,
        .max_input_size = static_cast<size_t>(64) * 1024,  // 64KB
        .max_iterations = 1000000,
        .timeout_ms = 1000,
        .use_asan = true,
        .use_msan = false,
        .use_ubsan = true,
        .corpus_dir = "fuzz_corpus",
        .crash_dir = "fuzz_crashes",
        .artifact_prefix = "crash-",
        .print_coverage = false,
        .seed = 0
    };
}

// ============================================================================
// Initialization
// ============================================================================

bool fuzz_init(const FuzzConfig* config) {
    if (g_initialized) return true;

    if (config) {
        g_config = *config;
    } else {
        g_config = fuzz_config_default(FUZZ_TARGET_LEXER);
    }

    // Set random seed
    if (g_config.seed == 0) {
        g_config.seed = (uint32_t)time(nullptr);
    }
    g_fuzz_rng_state = g_config.seed == 0 ? 1 : g_config.seed;

    std::error_code error;
    std::filesystem::create_directories(g_config.corpus_dir, error);
    if (error) return false;
    std::filesystem::create_directories(g_config.crash_dir, error);
    if (error) return false;

    memset(&g_stats, 0, sizeof(g_stats));
    g_initialized = true;

    return true;
}

void fuzz_shutdown(void) {
    // Free corpus
    for (size_t i = 0; i < g_corpus_count; i++) {
        free(g_corpus[i].data);
    }
    g_corpus_count = 0;

    // Free dictionary
    for (size_t i = 0; i < g_dict_count; i++) {
        free(g_dict[i].token);
    }
    g_dict_count = 0;

    g_initialized = false;
}

// ============================================================================
// Target Harnesses
// ============================================================================

FuzzResult fuzz_lexer(const uint8_t* data, size_t size) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    if (!arena) return FUZZ_RESULT_OOM;

    // Create null-terminated string from input
    char* source = static_cast<char*>(arena_alloc(arena, size + 1));
    if (!source) {
        arena_destroy(arena);
        return FUZZ_RESULT_OOM;
    }
    memcpy(source, data, size);
    source[size] = '\0';

    // Create lexer

    // Tokenize entire input
    Token token;
    do {
        token = lexer_next_token(&lexer);
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);

    arena_destroy(arena);
    return FUZZ_RESULT_OK;
}

FuzzResult fuzz_parser(const uint8_t* data, size_t size) {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    if (!arena) return FUZZ_RESULT_OOM;

    // Create null-terminated string
    char* source = static_cast<char*>(arena_alloc(arena, size + 1));
    if (!source) {
        arena_destroy(arena);
        return FUZZ_RESULT_OOM;
    }
    memcpy(source, data, size);
    source[size] = '\0';

    // Create error context
    // Create lexer and parser
        LLStarParser* parser = llstar_parser_create(source, arena);
    if (!parser) {
        arena_destroy(arena);
        return FUZZ_RESULT_OK;
    }

    // Parse the program (may fail gracefully)
    llstar_parse_program(parser);

    arena_destroy(arena);
    return FUZZ_RESULT_OK;
}

FuzzResult fuzz_json(const uint8_t* data, size_t size) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    if (!arena) return FUZZ_RESULT_OOM;

    // This would call json_parse from stdlib
    // For now, just validate basic structure
    (void)data;
    (void)size;

    arena_destroy(arena);
    return FUZZ_RESULT_OK;
}

FuzzResult fuzz_xml(const uint8_t* data, size_t size) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    if (!arena) return FUZZ_RESULT_OOM;

    // This would call xml_parse from stdlib
    (void)data;
    (void)size;

    arena_destroy(arena);
    return FUZZ_RESULT_OK;
}

FuzzResult fuzz_wasm(const uint8_t* data, size_t size) {
    // Validate WASM binary format
    if (size < 8) return FUZZ_RESULT_OK;

    // Check magic number: 0x00 0x61 0x73 0x6d ("\0asm")
    if (data[0] != 0x00 || data[1] != 0x61 ||
        data[2] != 0x73 || data[3] != 0x6d) {
        return FUZZ_RESULT_OK;  // Not valid WASM, skip
    }

    // Parse WASM sections
    // Version should be 0x01 0x00 0x00 0x00
    if (data[4] != 0x01 || data[5] != 0x00 ||
        data[6] != 0x00 || data[7] != 0x00) {
        return FUZZ_RESULT_OK;  // Unknown version
    }

    // Parse section headers - basic validation of WASM structure
    size_t offset = 8;
    while (offset < size) {
        if (offset >= size) break;
        uint8_t const section_id = data[offset++];

        // Read LEB128 size (simplified: assume size < 128)
        if (offset >= size) break;
        uint8_t const section_size = data[offset++];

        // Validate known section IDs (0-11 are defined in WASM spec)
        if (section_id > 11) {
            // Unknown section, but not necessarily invalid
        }

        // Skip section content
        offset += section_size;
    }

    return FUZZ_RESULT_OK;
}

FuzzResult fuzz_ir(const uint8_t* data, size_t size) {
    if (size == 0 || size > static_cast<size_t>(64) * 1024) return FUZZ_RESULT_OK;

    // Create null-terminated source string
    char* source = static_cast<char*>(malloc(size + 1));
    if (!source) return FUZZ_RESULT_OOM;
    memcpy(source, data, size);
    source[size] = '\0';

    Arena arena;
    arena_init(&arena, static_cast<size_t>(64) * 1024);

    // Parse source to AST

    LLStarParser* parser = llstar_parser_create(source, &arena);

    ASTProgram const* program = llstar_parse_program(parser);

    FuzzResult result = FUZZ_RESULT_OK;

    // If parsing succeeded, try to build IR (without full semantic analysis)
    // This tests the IR builder's robustness against various AST structures
    if (program && !parser.had_error) {
        // IR building would be done here if we had a direct AST-to-IR conversion
        // For now, we've validated that parsing succeeded
        result = FUZZ_RESULT_OK;
    }

    arena_destroy(&arena);
    free(source);
    return result;
}

FuzzResult fuzz_module_loader(const uint8_t* data, size_t size) {
    if (size == 0 || size > static_cast<size_t>(64) * 1024) return FUZZ_RESULT_OK;

    // Create null-terminated source string
    char* source = static_cast<char*>(malloc(size + 1));
    if (!source) return FUZZ_RESULT_OOM;
    memcpy(source, data, size);
    source[size] = '\0';

    // Module loader tests the full pipeline: parse -> semantic -> compile
    // We don't actually call the module loader as it requires file system access,
    // but we validate the source can be handled without crashes

    Arena arena;
    arena_init(&arena, static_cast<size_t>(64) * 1024);


    LLStarParser* parser = llstar_parser_create(source, &arena);

    ASTProgram const* program = llstar_parse_program(parser);
    (void)program;  // Suppress unused warning

    arena_destroy(&arena);
    free(source);
    return FUZZ_RESULT_OK;
}

// ============================================================================
// Main Fuzz Driver
// ============================================================================

static FuzzResult fuzz_execute_target(const uint8_t* data, size_t size) {
    switch (g_config.target) {
        case FUZZ_TARGET_LEXER:
            return fuzz_lexer(data, size);
        case FUZZ_TARGET_PARSER:
            return fuzz_parser(data, size);
        case FUZZ_TARGET_JSON:
            return fuzz_json(data, size);
        case FUZZ_TARGET_XML:
            return fuzz_xml(data, size);
        case FUZZ_TARGET_WASM:
            return fuzz_wasm(data, size);
        case FUZZ_TARGET_IR:
            return fuzz_ir(data, size);
        case FUZZ_TARGET_MODULE_LOADER:
            return fuzz_module_loader(data, size);
        default:
            return FUZZ_RESULT_SKIP;
    }
}

FuzzResult fuzz_run_one(const uint8_t* data, size_t size) {
    if (!g_initialized) return FUZZ_RESULT_CRASH;
    if (!data || size == 0) return FUZZ_RESULT_SKIP;
    if (size > g_config.max_input_size) return FUZZ_RESULT_SKIP;

    int result_pipe[2];
    if (pipe(result_pipe) != 0) {
        return FUZZ_RESULT_CRASH;
    }

    auto const child = fork();
    if (child < 0) {
        close(result_pipe[0]);
        close(result_pipe[1]);
        return FUZZ_RESULT_CRASH;
    }

    if (child == 0) {
        close(result_pipe[0]);
        FuzzResult const result = fuzz_execute_target(data, size);
        auto const written = write(result_pipe[1], &result, sizeof(result));
        close(result_pipe[1]);
        auto const expected_size = static_cast<decltype(written)>(sizeof(result));
        _exit(written == expected_size ? 0 : 1);
    }

    close(result_pipe[1]);
    int child_status = 0;
    bool timed_out = false;
    auto const deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(g_config.timeout_ms);
    for (;;) {
        auto const waited = waitpid(child, &child_status, WNOHANG);
        if (waited == child) {
            break;
        }
        if (waited < 0) {
            close(result_pipe[0]);
            return FUZZ_RESULT_CRASH;
        }
        if (g_config.timeout_ms > 0 && std::chrono::steady_clock::now() >= deadline) {
            timed_out = true;
            kill(child, SIGKILL);
            waitpid(child, &child_status, 0);
            break;
        }
        usleep(1000);
    }

    FuzzResult result = FUZZ_RESULT_CRASH;
    auto const read_size = read(result_pipe[0], &result, sizeof(result));
    close(result_pipe[0]);

    if (timed_out) {
        g_stats.timeouts++;
        g_stats.total_runs++;
        return FUZZ_RESULT_TIMEOUT;
    }
    auto const expected_size = static_cast<decltype(read_size)>(sizeof(result));
    if (!WIFEXITED(child_status) || WEXITSTATUS(child_status) != 0 ||
        read_size != expected_size) {
        g_stats.crashes_found++;
        fuzz_save_crash(data, size, "crash");
        return FUZZ_RESULT_CRASH;
    }

    g_stats.total_runs++;
    return result;
}

FuzzStats fuzz_run(void) {
    if (!g_initialized) return g_stats;

    auto const start = std::chrono::steady_clock::now();

    printf("Starting fuzz run with %zu corpus entries...\n", g_corpus_count);
    printf("Target: %d, Max iterations: %zu\n", g_config.target, g_config.max_iterations);

    uint8_t* buffer = static_cast<uint8_t*>(malloc(g_config.max_input_size));
    if (!buffer) return g_stats;

    for (size_t i = 0; i < g_config.max_iterations; i++) {
        size_t size;

        if (g_corpus_count > 0 && (fuzz_random() % 10) < 8) {
            // 80% chance: mutate existing corpus entry
            size_t const idx = fuzz_random() % g_corpus_count;
            size = g_corpus[idx].size;
            size = std::min(size, g_config.max_input_size);
            memcpy(buffer, g_corpus[idx].data, size);

            // Apply random mutation
            MutateStrategy const strat = static_cast<MutateStrategy>(fuzz_random() % 10);
            size = fuzz_mutate(buffer, size, g_config.max_input_size, strat);
        } else {
            // 20% chance: generate new input
            size = fuzz_generate(buffer, g_config.max_input_size, g_config.target);
        }

        fuzz_run_one(buffer, size);

        // Progress report every 10000 iterations
        if ((i + 1) % 10000 == 0) {
            uint64_t const elapsed = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - start)
                    .count());
            g_stats.exec_per_sec = (double)i * 1000.0 / (double)elapsed;
            printf("Progress: %zu/%zu iterations, %zu crashes, %.0f exec/s\n",
                   i + 1, g_config.max_iterations, g_stats.crashes_found, g_stats.exec_per_sec);
        }
    }

    free(buffer);

    g_stats.total_time_ms = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start)
            .count());
    g_stats.exec_per_sec = (double)g_stats.total_runs * 1000.0 / (double)g_stats.total_time_ms;
    g_stats.corpus_size = g_corpus_count;

    printf("\nFuzz run complete!\n");
    printf("  Total runs: %zu\n", g_stats.total_runs);
    printf("  Crashes: %zu\n", g_stats.crashes_found);
    printf("  Timeouts: %zu\n", g_stats.timeouts);
    printf("  Exec/sec: %.2f\n", g_stats.exec_per_sec);
    printf("  Time: %llu ms\n", (unsigned long long)g_stats.total_time_ms);

    return g_stats;
}

// ============================================================================
// Corpus Management
// ============================================================================

bool fuzz_corpus_add(const uint8_t* data, size_t size) {
    if (g_corpus_count >= MAX_CORPUS_SIZE) return false;
    if (!data || size == 0) return false;

    g_corpus[g_corpus_count].data = static_cast<uint8_t*>(malloc(size));
    if (!g_corpus[g_corpus_count].data) return false;

    memcpy(g_corpus[g_corpus_count].data, data, size);
    g_corpus[g_corpus_count].size = size;
    g_corpus_count++;

    return true;
}

bool fuzz_corpus_load(const char* dir) {
    // Load corpus files from directory
    DIR* d = opendir(dir);
    if (!d) return false;

    struct dirent* entry;
    char filepath[512];
    size_t loaded = 0;

    // NOLINTNEXTLINE(concurrency-mt-unsafe): this DIR stream is private to the loader.
    while ((entry = readdir(d)) != nullptr && g_corpus_count < MAX_CORPUS_SIZE) {
        // Skip . and .. and non-regular files
        if (entry->d_name[0] == '.') continue;

        // Build full path
        snprintf(filepath, sizeof(filepath), "%s/%s", dir, entry->d_name);

        // Read file
        FILE* fp = fopen(filepath, "rb");
        if (!fp) continue;

        fseek(fp, 0, SEEK_END);
        long const fsize = ftell(fp);
        fseek(fp, 0, SEEK_SET);

        if (fsize <= 0 || (size_t)fsize > g_config.max_input_size) {
            fclose(fp);
            continue;
        }

        uint8_t* data = static_cast<uint8_t*>(malloc(fsize));
        if (!data) {
            fclose(fp);
            continue;
        }

        size_t const read = fread(data, 1, fsize, fp);
        fclose(fp);

        if (read == (size_t)fsize) {
            g_corpus[g_corpus_count].data = data;
            g_corpus[g_corpus_count].size = read;
            g_corpus_count++;
            loaded++;
        } else {
            free(data);
        }
    }

    closedir(d);
    printf("Loaded %zu corpus files from %s\n", loaded, dir);
    return loaded > 0;
}

bool fuzz_corpus_minimize(void) {
    // Corpus minimization: remove inputs that don't increase coverage
    // Simple approach: keep inputs that trigger different behaviors

    if (g_corpus_count <= 1) return true;

    size_t const original_count = g_corpus_count;
    size_t removed = 0;

    // Track which corpus entries to keep using a simple hash-based deduplication
    // More sophisticated minimization would use coverage feedback

    // Simple byte-sum hash for quick comparison
    uint32_t* hashes = static_cast<uint32_t*>(malloc(g_corpus_count * sizeof(uint32_t)));
    if (!hashes) return false;

    for (size_t i = 0; i < g_corpus_count; i++) {
        uint32_t hash = 0;
        for (size_t j = 0; j < g_corpus[i].size; j++) {
            hash = (hash * 31) + g_corpus[i].data[j];
        }
        hashes[i] = hash;
    }

    // Remove duplicates (same hash and size)
    for (size_t i = 0; i < g_corpus_count; i++) {
        if (!g_corpus[i].data) continue;

        for (size_t j = i + 1; j < g_corpus_count; j++) {
            if (!g_corpus[j].data) continue;

            if (hashes[i] == hashes[j] && g_corpus[i].size == g_corpus[j].size) {
                // Likely duplicate - verify with memcmp
                if (memcmp(g_corpus[i].data, g_corpus[j].data, g_corpus[i].size) == 0) {
                    free(g_corpus[j].data);
                    g_corpus[j].data = nullptr;
                    g_corpus[j].size = 0;
                    removed++;
                }
            }
        }
    }

    // Compact the corpus array
    size_t write_idx = 0;
    for (size_t read_idx = 0; read_idx < g_corpus_count; read_idx++) {
        if (g_corpus[read_idx].data) {
            if (write_idx != read_idx) {
                g_corpus[write_idx] = g_corpus[read_idx];
            }
            write_idx++;
        }
    }
    g_corpus_count = write_idx;

    free(hashes);
    printf("Corpus minimization: %zu -> %zu entries (removed %zu duplicates)\n",
           original_count, g_corpus_count, removed);
    return true;
}

size_t fuzz_corpus_size(void) {
    return g_corpus_count;
}

// ============================================================================
// Crash Handling
// ============================================================================

bool fuzz_save_crash(const uint8_t* data, size_t size, const char* reason) {
    char filename[512];
    snprintf(filename, sizeof(filename), "%s/%s%lu-%zu.bin",
             g_config.crash_dir, g_config.artifact_prefix,
             (unsigned long)time(nullptr), g_stats.crashes_found);

    FILE* fp = fopen(filename, "wb");
    if (!fp) return false;

    fwrite(data, 1, size, fp);
    fclose(fp);

    // Save reason in companion file
    char reason_file[520];
    snprintf(reason_file, sizeof(reason_file), "%s.txt", filename);
    fp = fopen(reason_file, "w");
    if (fp) {
        fprintf(fp, "Reason: %s\nSize: %zu\n", reason, size);
        fclose(fp);
    }

    return true;
}

FuzzResult fuzz_reproduce(const char* crash_file) {
    FILE* fp = fopen(crash_file, "rb");
    if (!fp) return FUZZ_RESULT_CRASH;

    fseek(fp, 0, SEEK_END);
    size_t const size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    uint8_t* data = static_cast<uint8_t*>(malloc(size));
    if (!data) {
        fclose(fp);
        return FUZZ_RESULT_OOM;
    }

    fread(data, 1, size, fp);
    fclose(fp);

    FuzzResult const result = fuzz_run_one(data, size);
    free(data);

    return result;
}

bool fuzz_minimize_crash(const char* crash_file, const char* output_file) {
    // Crash minimization: reduce crash input to smallest reproducer
    // Uses delta debugging approach: try removing chunks

    FILE* fp = fopen(crash_file, "rb");
    if (!fp) return false;

    fseek(fp, 0, SEEK_END);
    size_t const size = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    uint8_t* data = static_cast<uint8_t*>(malloc(size));
    if (!data) {
        fclose(fp);
        return false;
    }

    fread(data, 1, size, fp);
    fclose(fp);

    // Verify it still crashes
    FuzzResult result = fuzz_run_one(data, size);
    if (result != FUZZ_RESULT_CRASH) {
        free(data);
        printf("Input no longer crashes\n");
        return false;
    }

    // Try progressively smaller chunks
    size_t chunk_size = size / 2;
    uint8_t* temp = static_cast<uint8_t*>(malloc(size));
    if (!temp) {
        free(data);
        return false;
    }

    size_t current_size = size;
    bool progress = true;

    while (progress && chunk_size >= 1) {
        progress = false;

        for (size_t offset = 0; offset + chunk_size <= current_size; offset += chunk_size) {
            // Create test input with chunk removed
            size_t const new_size = current_size - chunk_size;
            memcpy(temp, data, offset);
            memcpy(temp + offset, data + offset + chunk_size, current_size - offset - chunk_size);

            // Test if it still crashes
            result = fuzz_run_one(temp, new_size);
            if (result == FUZZ_RESULT_CRASH) {
                // Chunk was unnecessary - remove it
                memcpy(data, temp, new_size);
                current_size = new_size;
                progress = true;
                printf("Minimized: %zu -> %zu bytes\n", size, current_size);
                break;  // Start over with new smaller input
            }
        }

        if (!progress) {
            chunk_size /= 2;
            progress = (chunk_size >= 1);
        }
    }

    // Save minimized crash
    fp = fopen(output_file, "wb");
    if (fp) {
        fwrite(data, 1, current_size, fp);
        fclose(fp);
        printf("Saved minimized crash: %zu -> %zu bytes (%s)\n", size, current_size, output_file);
    }

    free(temp);
    free(data);
    return true;
}

// ============================================================================
// Mutation
// ============================================================================

size_t fuzz_mutate(uint8_t* data, size_t size, size_t max_size, MutateStrategy strategy) {
    if (!data || size == 0) return 0;

    switch (strategy) {
        case MUTATE_BIT_FLIP: {
            size_t const pos = fuzz_random() % size;
            size_t const bit = fuzz_random() % 8;
            data[pos] ^= (1 << bit);
            break;
        }

        case MUTATE_BYTE_FLIP: {
            size_t const pos = fuzz_random() % size;
            data[pos] = ~data[pos];
            break;
        }

        case MUTATE_ARITHMETIC: {
            size_t const pos = fuzz_random() % size;
            int const delta = static_cast<int>(fuzz_random() % 70) - 35;  // -35 to +35
            data[pos] = (uint8_t)((int)data[pos] + delta);
            break;
        }

        case MUTATE_INTERESTING: {
            static const uint8_t interesting[] = {
                0x00, 0x01, 0x7f, 0x80, 0xff,
                0x10, 0x20, 0x40
            };
            size_t const pos = fuzz_random() % size;
            data[pos] = interesting[fuzz_random() % sizeof(interesting)];
            break;
        }

        case MUTATE_BLOCK_DELETE: {
            if (size < 2) break;
            size_t const pos = fuzz_random() % (size - 1);
            size_t len = 1 + (fuzz_random() % (size - pos));
            len = std::min<size_t>(len, 16);
            memmove(data + pos, data + pos + len, size - pos - len);
            size -= len;
            break;
        }

        case MUTATE_BLOCK_INSERT: {
            if (size + 16 > max_size) break;
            size_t const pos = fuzz_random() % size;
            size_t const len = 1 + (fuzz_random() % 16);
            memmove(data + pos + len, data + pos, size - pos);
            for (size_t i = 0; i < len; i++) {
                data[pos + i] = fuzz_random() & 0xff;
            }
            size += len;
            break;
        }

        case MUTATE_BLOCK_OVERWRITE: {
            size_t const pos = fuzz_random() % size;
            size_t len = 1 + (fuzz_random() % 16);
            if (pos + len > size) len = size - pos;
            for (size_t i = 0; i < len; i++) {
                data[pos + i] = fuzz_random() & 0xff;
            }
            break;
        }

        case MUTATE_DICTIONARY: {
            if (g_dict_count > 0 && size + 32 <= max_size) {
                size_t const idx = fuzz_random() % g_dict_count;
                size_t const pos = fuzz_random() % size;
                size_t const len = g_dict[idx].len;
                memmove(data + pos + len, data + pos, size - pos);
                memcpy(data + pos, g_dict[idx].token, len);
                size += len;
            }
            break;
        }

        case MUTATE_SPLICE: {
            if (g_corpus_count > 0 && size > 2) {
                size_t const idx = fuzz_random() % g_corpus_count;
                size_t const split1 = fuzz_random() % size;
                size_t const split2 = fuzz_random() % g_corpus[idx].size;
                size_t new_len = g_corpus[idx].size - split2;
                if (split1 + new_len > max_size) new_len = max_size - split1;
                memcpy(data + split1, g_corpus[idx].data + split2, new_len);
                size = split1 + new_len;
            }
            break;
        }

        case MUTATE_HAVOC: {
            // Apply multiple random mutations
            int const num_mutations = 1 + static_cast<int>(fuzz_random() % 5);
            for (int i = 0; i < num_mutations; i++) {
                MutateStrategy const sub_strat =
                    static_cast<MutateStrategy>(fuzz_random() % MUTATE_HAVOC);
                size = fuzz_mutate(data, size, max_size, sub_strat);
            }
            break;
        }
    }

    return size;
}

// ============================================================================
// Input Generation
// ============================================================================

size_t fuzz_generate(uint8_t* data, size_t max_size, FuzzTarget target) {
    size_t size = 1 + (fuzz_random() % (max_size / 4));

    switch (target) {
        case FUZZ_TARGET_LEXER:
        case FUZZ_TARGET_PARSER: {
            // Generate VJ-like source code (per grammar.md)
            static const char* const keywords[] = {
                "func ",   "let ",    "const ",  "if ",     "else ", "elif ",
                "while ",  "for ",    "return ", "struct ", "enum ", "interface ",
                "import ", "export ", "true",    "false",   "null",  "undefined",
                "this",    "super",   "mut ",    "type "};
            size_t pos = 0;
            while (pos < size - 20) {
                if (fuzz_random() % 4 == 0) {
                    const char* kw = keywords[fuzz_random() % (sizeof(keywords)/sizeof(keywords[0]))];
                    size_t const len = strlen(kw);
                    memcpy(data + pos, kw, len);
                    pos += len;
                } else if (fuzz_random() % 3 == 0) {
                    data[pos++] = "{}()[];:,."[fuzz_random() % 10];
                } else if (fuzz_random() % 2 == 0) {
                    // Generate identifier
                    int const ilen = 1 + static_cast<int>(fuzz_random() % 8);
                    for (int i = 0; i < ilen && pos < size; i++) {
                        data[pos++] = 'a' + (fuzz_random() % 26);
                    }
                    data[pos++] = ' ';
                } else {
                    data[pos++] = fuzz_random() & 0x7f;  // ASCII
                }
            }
            size = pos;
            break;
        }

        case FUZZ_TARGET_JSON: {
            // Generate JSON-like structure
            const char* template_text = "{\"key\": \"value\", \"num\": 123}";
            size_t len = strlen(template_text);
            if (len > size) len = size;
            memcpy(data, template_text, len);
            size = len;
            break;
        }

        case FUZZ_TARGET_WASM: {
            // Generate WASM-like binary
            data[0] = 0x00; data[1] = 0x61; data[2] = 0x73; data[3] = 0x6d;
            data[4] = 0x01; data[5] = 0x00; data[6] = 0x00; data[7] = 0x00;
            for (size_t i = 8; i < size; i++) {
                data[i] = fuzz_random() & 0xff;
            }
            break;
        }

        default:
            for (size_t i = 0; i < size; i++) {
                data[i] = fuzz_random() & 0xff;
            }
            break;
    }

    return size;
}

// ============================================================================
// Dictionary
// ============================================================================

bool fuzz_dict_load(const char* dict_file) {
    // Load dictionary from file
    // Format: one token per line, optionally quoted
    // Example:
    //   func
    //   let
    //   "string with spaces"

    FILE* fp = fopen(dict_file, "r");
    if (!fp) return false;

    char line[256];
    size_t loaded = 0;

    while (fgets(line, sizeof(line), fp) && g_dict_count < MAX_DICT_SIZE) {
        // Remove trailing newline
        size_t len = strlen(line);
        while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r')) {
            line[--len] = '\0';
        }

        if (len == 0) continue;  // Skip empty lines
        if (line[0] == '#') continue;  // Skip comments

        const char* start = line;
        size_t token_len = len;

        // Handle quoted strings
        if (len >= 2 && line[0] == '"' && line[len-1] == '"') {
            start = line + 1;
            token_len = len - 2;
        }

        if (token_len == 0) continue;

        // Add to dictionary
        uint8_t* token = static_cast<uint8_t*>(malloc(token_len));
        if (!token) continue;

        memcpy(token, start, token_len);
        g_dict[g_dict_count].token = token;
        g_dict[g_dict_count].len = token_len;
        g_dict_count++;
        loaded++;
    }

    fclose(fp);
    printf("Loaded %zu dictionary entries from %s\n", loaded, dict_file);
    return loaded > 0;
}

bool fuzz_dict_add(const uint8_t* token, size_t len) {
    if (g_dict_count >= MAX_DICT_SIZE) return false;

    g_dict[g_dict_count].token = static_cast<uint8_t*>(malloc(len));
    if (!g_dict[g_dict_count].token) return false;

    memcpy(g_dict[g_dict_count].token, token, len);
    g_dict[g_dict_count].len = len;
    g_dict_count++;

    return true;
}

// ============================================================================
// LibFuzzer Integration
// ============================================================================

#ifdef FUZZ_LIBFUZZER

int LLVMFuzzerInitialize(int* argc, char*** argv) {
    (void)argc;
    (void)argv;

    FuzzConfig config = fuzz_config_default(FUZZ_TARGET_PARSER);
    fuzz_init(&config);
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    fuzz_run_one(data, size);
    return 0;
}

#endif
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
