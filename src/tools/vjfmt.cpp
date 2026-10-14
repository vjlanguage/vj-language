/**
 * @file vjfmt.cpp
 * @brief VJ Code Formatter - Format VJ source code
 * @author VJ Language Team
 * @version 1.0.0
 * @date 2026-02-09
 *
 * Stage 9 ownership warning: this is a dedicated auxiliary tool entrypoint,
 * not the canonical shipped release-line CLI. For `vj` or `release-*`
 * behavior, check the VJ Language C++ source-layer root cause in src/main.cpp first;
 * only edit this file when the formatter tool contract itself is the broken
 * surface.
 * Edit-frozen for shipped `vj` / `release-*` behavior: do not patch release-line
 * CLI behavior here unless the formatter tool contract itself is the broken
 * surface.
 *
 * Command-line interface for the VJ code formatter.
 * Formats VJ source files according to style guidelines.
 *
 * Usage:
 *   vjfmt source.vj                 Format file in-place
 *   vjfmt --check source.vj         Check if formatted
 *   vjfmt --diff source.vj          Show formatting diff
 *   vjfmt -r src/                   Format directory recursively
 *   vjfmt --config .vjfmt.toml      Use config file
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <getopt.h>
#include <dirent.h>
#include <sys/stat.h>
#include <cctype>
#include <string>
#include "vj/ast.hpp"
#include "vj/version.hpp"

#include "../utils/vj_alloc.hpp"
#include "vj/formatter.hpp"
#include "vj/preprocessor.hpp"
#include "vj/arena.hpp"
#include "vj/parser_comments.hpp"

#include "vj/parser/parser_session.hpp"



// ============================================================================
// Formatter Options
// ============================================================================

struct FormatterOptions {
    const char** input_files;       // Files to format (array)
    size_t input_file_count;        // Number of input files
    const char* config_file;        // Configuration file (.vjfmt.toml)
    bool check_mode;                // --check: only check, don't modify
    bool diff_mode;                 // --diff: show diff
    bool recursive;                 // -r: recursive directory formatting
    bool write_in_place;            // Default: format in-place
    bool verbose;                   // Verbose output
};

// ============================================================================
// Utility Functions
// ============================================================================

static char* read_file(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        fprintf(stderr, "Error: Cannot open file '%s'\n", filename);
        return nullptr;
    }

    fseek(file, 0, SEEK_END);
    long const file_size = ftell(file);
    if (file_size < 0) {
        fclose(file);
        return nullptr;
    }
    size_t const size = static_cast<size_t>(file_size);
    fseek(file, 0, SEEK_SET);

    char* buffer = static_cast<char*>(vj_heap_alloc(size + 1));
    if (!buffer) {
        fprintf(stderr, "Error: Out of memory\n");
        fclose(file);
        return nullptr;
    }

    size_t const chunks_read = fread(buffer, size, 1, file);
    if (chunks_read != 1 && size != 0) {
        vj_heap_free(buffer);
        fclose(file);
        return nullptr;
    }
    buffer[size] = '\0';
    fclose(file);

    return buffer;
}

static bool write_file(const char* filename, const char* content) {
    FILE* file = fopen(filename, "wb");
    if (!file) {
        fprintf(stderr, "Error: Cannot write to file '%s'\n", filename);
        return false;
    }

    size_t const len = strlen(content);
    size_t const written = fwrite(content, 1, len, file);
    fclose(file);

    return written == len;
}

static bool is_vj_file(const char* filename) {
    size_t const len = strlen(filename);
    return len > 3 && strcmp(filename + len - 3, ".vj") == 0;
}

// The compiler preprocessor intentionally removes inactive branches before
// parsing. A formatter must retain those branches, so directive lines are
// temporarily represented as uniquely marked comments and all branches are
// parsed together. The markers are restored after AST formatting.
static bool has_preprocessor_directives(const char* source) {
    if (!source) return false;
    const char* line = source;
    while (*line) {
        const char* first = line;
        while (*first == ' ' || *first == '\t') ++first;
        if (*first == '#') return true;
        const char* newline = std::strchr(line, '\n');
        if (!newline) break;
        line = newline + 1;
    }
    return false;
}

static bool source_line_ends_with_continuation(const char* begin, const char* end) {
    while (end > begin && (end[-1] == '\r' || end[-1] == ' ' || end[-1] == '\t')) --end;
    return end > begin && end[-1] == '\\';
}

static std::string neutralize_preprocessor_directives(const char* source) {
    constexpr const char* marker = "//__vjfmt_pp__";
    std::string result;
    const size_t source_length = std::strlen(source);
    result.reserve(source_length + 64);

    const char* line = source;
    bool continuation = false;
    while (*line) {
        const char* newline = std::strchr(line, '\n');
        const char* end = newline ? newline : line + std::strlen(line);
        const char* first = line;
        while (first < end && (*first == ' ' || *first == '\t')) ++first;
        const bool directive = continuation || (first < end && *first == '#');
        if (directive) {
            result.append(line, static_cast<size_t>(first - line));
            result.append(marker);
            result.append(first, static_cast<size_t>(end - first));
            if (newline) result.push_back('\n');
            continuation = source_line_ends_with_continuation(first, end);
        } else {
            result.append(line, static_cast<size_t>(end - line));
            if (newline) result.push_back('\n');
            continuation = false;
        }
        if (!newline) break;
        line = newline + 1;
    }
    return result;
}

static std::string restore_preprocessor_directives(const char* formatted) {
    constexpr const char* marker = "//__vjfmt_pp__";
    constexpr size_t marker_length = 14;
    std::string result;
    const size_t formatted_length = std::strlen(formatted);
    result.reserve(formatted_length);

    const char* line = formatted;
    while (*line) {
        const char* newline = std::strchr(line, '\n');
        const char* end = newline ? newline : line + std::strlen(line);
        const char* first = line;
        while (first < end && (*first == ' ' || *first == '\t')) ++first;
        if (static_cast<size_t>(end - first) >= marker_length &&
            std::strncmp(first, marker, marker_length) == 0) {
            result.append(line, static_cast<size_t>(first - line));
            result.append(first + marker_length,
                          static_cast<size_t>(end - first) - marker_length);
        } else {
            result.append(line, static_cast<size_t>(end - line));
        }
        if (newline) result.push_back('\n');
        if (!newline) break;
        line = newline + 1;
    }
    return result;
}

static bool is_directory(const char* path) {
    struct stat st;
    if (stat(path, &st) != 0) return false;
    return S_ISDIR(st.st_mode);
}

// ============================================================================
// Unified Diff
// ============================================================================

// Split text into an array of lines. Returns number of lines.
// Each line is a pointer into a copy of text (caller owns the copy).
static char** split_lines(const char* text, size_t* count) {
    *count = 0;
    if (!text || !*text) {
        char** empty = static_cast<char**>(vj_heap_alloc(sizeof(char*)));
        if (empty) empty[0] = nullptr;
        return empty;
    }

    // Count lines
    size_t n = 0;
    const char* p = text;
    while (*p) {
        if (*p == '\n') n++;
        p++;
    }
    // Last line without trailing newline
    if (p > text && *(p - 1) != '\n') n++;

    char** lines = static_cast<char**>(vj_heap_alloc((n + 1) * sizeof(char*)));
    if (!lines) return nullptr;

    char* buf = vj_heap_strdup(text);
    if (!buf) { vj_heap_free(lines); return nullptr; }

    size_t i = 0;
    char* start = buf;
    for (char* c = buf; ; c++) {
        if (*c == '\n' || *c == '\0') {
            char const saved = *c;
            *c = '\0';
            lines[i++] = start;
            if (saved == '\0') break;
            start = c + 1;
        }
    }
    *count = i;
    lines[i] = nullptr;
    return lines;  // lines[0..i-1] are pointers into buf; buf must stay alive
}

// Compute LCS length table for Myers-style unified diff.
// Returns a (rows+1) x (cols+1) table (caller must free).
static size_t* lcs_table(char** a, size_t rows, char** b, size_t cols) {
    // Cap size to avoid huge allocations
    if (rows > 10000 || cols > 10000) return nullptr;

    size_t* dp = static_cast<size_t*>(vj_heap_calloc((rows + 1) * (cols + 1), sizeof(size_t)));
    if (!dp) return nullptr;

    for (size_t i = rows; i-- > 0;) {
        for (size_t j = cols; j-- > 0;) {
            if (strcmp(a[i], b[j]) == 0) {
                dp[(i * (cols + 1)) + j] = 1 + dp[((i + 1) * (cols + 1)) + (j + 1)];
            } else {
                size_t const skip_a = dp[((i + 1) * (cols + 1)) + j];
                size_t const skip_b = dp[(i * (cols + 1)) + (j + 1)];
                dp[(i * (cols + 1)) + j] = skip_a > skip_b ? skip_a : skip_b;
            }
        }
    }
    return dp;
}

#define CONTEXT_LINES 3

struct DiffEdit {
    char op;
    size_t original_index;
    size_t formatted_index;
};

static void emit_diff_hunks(char** original_lines, size_t original_count,
                            char** formatted_lines, size_t formatted_count,
                            const size_t* lcs) {
    const size_t max_edits = original_count + formatted_count + 2;
    auto* edits = static_cast<DiffEdit*>(vj_heap_alloc(max_edits * sizeof(DiffEdit)));
    if (edits == nullptr) return;
    size_t edit_count = 0;
    size_t original_index = 0;
    size_t formatted_index = 0;
    while (original_index < original_count || formatted_index < formatted_count) {
        if (original_index < original_count && formatted_index < formatted_count &&
            strcmp(original_lines[original_index], formatted_lines[formatted_index]) == 0) {
            edits[edit_count++] = DiffEdit{'=', original_index++, formatted_index++};
        } else if (formatted_index < formatted_count &&
                   (original_index >= original_count ||
                    lcs[(original_index * (formatted_count + 1)) + formatted_index + 1] >=
                        lcs[((original_index + 1) * (formatted_count + 1)) + formatted_index])) {
            edits[edit_count++] = DiffEdit{'+', original_index, formatted_index++};
        } else {
            edits[edit_count++] = DiffEdit{'-', original_index++, formatted_index};
        }
    }

    size_t edit_index = 0;
    while (edit_index < edit_count) {
        if (edits[edit_index].op == '=') { ++edit_index; continue; }
        const size_t hunk_start = edit_index;
        const size_t context_start = hunk_start >= CONTEXT_LINES ? hunk_start - CONTEXT_LINES : 0;
        size_t hunk_end = edit_index;
        while (hunk_end < edit_count) {
            if (edits[hunk_end].op != '=') { ++hunk_end; continue; }
            size_t look = hunk_end + 1;
            bool has_following_change = false;
            while (look < edit_count && look < hunk_end + CONTEXT_LINES + 1) {
                if (edits[look].op != '=') { has_following_change = true; break; }
                ++look;
            }
            if (!has_following_change) break;
            hunk_end = look;
        }
        const size_t context_end = hunk_end + CONTEXT_LINES < edit_count
            ? hunk_end + CONTEXT_LINES : edit_count;
        size_t original_count_in_hunk = 0;
        size_t formatted_count_in_hunk = 0;
        for (size_t index = context_start; index < context_end; ++index) {
            if (edits[index].op == '=' || edits[index].op == '-') ++original_count_in_hunk;
            if (edits[index].op == '=' || edits[index].op == '+') ++formatted_count_in_hunk;
        }
        printf("@@ -%zu,%zu +%zu,%zu @@\n",
               edits[context_start].original_index + 1, original_count_in_hunk,
               edits[context_start].formatted_index + 1, formatted_count_in_hunk);
        for (size_t index = context_start; index < context_end; ++index) {
            if (edits[index].op == '=') {
                printf(" %s\n", original_lines[edits[index].original_index]);
            } else if (edits[index].op == '-') {
                printf("-%s\n", original_lines[edits[index].original_index]);
            } else {
                printf("+%s\n", formatted_lines[edits[index].formatted_index]);
            }
        }
        edit_index = context_end;
    }
    vj_heap_free(edits);
}

// Print unified diff between original and formatted to stdout.
// filename is used for the diff header.
static void print_unified_diff(const char* filename,
                               const char* original, const char* formatted) {
    size_t na = 0;
    size_t nb = 0;
    char** a_lines_arr = split_lines(original, &na);
    char** b_lines_arr = split_lines(formatted, &nb);

    if (!a_lines_arr || !b_lines_arr) {
        // Fallback: just print formatted
        printf("--- %s (original)\n+++ %s (formatted)\n", filename, filename);
        if (formatted) printf("%s\n", formatted);
        vj_heap_free(a_lines_arr);
        vj_heap_free(b_lines_arr);
        return;
    }

    // Header
    printf("--- %s (original)\n", filename);
    printf("+++ %s (formatted)\n", filename);

    size_t* dp = lcs_table(a_lines_arr, na, b_lines_arr, nb);
    if (!dp) {
        // Fallback for very large files
        for (size_t i = 0; i < na; i++) printf("-%s\n", a_lines_arr[i]);
        for (size_t j = 0; j < nb; j++) printf("+%s\n", b_lines_arr[j]);
        vj_heap_free(a_lines_arr[0] ? (void*)a_lines_arr[0] : nullptr);  // suppress warning; freed below
        vj_heap_free(a_lines_arr);
        if (nb > 0 && b_lines_arr[0]) vj_heap_free(b_lines_arr[0]);
        vj_heap_free(b_lines_arr);
        return;
    }

    emit_diff_hunks(a_lines_arr, na, b_lines_arr, nb, dp);

    vj_heap_free(dp);
    // The line arrays point into strdup'd buffers; free the first element of each
    if (na > 0 && a_lines_arr[0]) vj_heap_free(a_lines_arr[0]);
    if (nb > 0 && b_lines_arr[0]) vj_heap_free(b_lines_arr[0]);
    vj_heap_free(a_lines_arr);
    vj_heap_free(b_lines_arr);
}

// ============================================================================
// Format File
// ============================================================================

static int format_file(const char* filename, FormatterOptions* opts, VjFormatterConfig* config) {
    if (opts->verbose) {
        printf("Formatting: %s\n", filename);
    }

    // Read source file
    char* source = read_file(filename);
    if (!source) {
        return 1;
    }

    // Create arena for parser
    Arena arena = {};
    arena_init(&arena, static_cast<size_t>(1024) * 1024);  // 1 MB initial

    const bool has_directives = has_preprocessor_directives(source);
    const std::string neutralized_source = has_directives
                                               ? neutralize_preprocessor_directives(source)
                                               : std::string();
    const char* parse_source = has_directives ? neutralized_source.c_str() : source;

    Preprocessor* pp = nullptr;
    if (!has_directives) {
        pp = preprocessor_create(&arena);
        if (pp) {
            preprocessor_add_predefined_macros(pp, filename);
        }
    }

    vj::parser::ParserSession* parser =
        vj::parser::ParserSession::create(parse_source, &arena, pp);
    if (!parser) {
        fprintf(stderr, "Error: Failed to create LL(*) parser for '%s'\n", filename);
        vj_heap_free(source);
        arena_destroy_contents(&arena);
        return 1;
    }

    ASTProgram* program = parser->parse_program();

    if (parser->has_errors() || !program) {
        fprintf(stderr, "Error: Failed to parse '%s'\n", filename);
        vj_heap_free(source);
        arena_destroy_contents(&arena);
        return 1;
    }

    // Create formatter
    VjFormatter* formatter = vj_formatter_create_with_config(&arena, config);
    if (!formatter) {
        fprintf(stderr, "Error: Failed to create formatter\n");
        vj_heap_free(source);
        arena_destroy_contents(&arena);
        return 1;
    }

    // Format program (comments are now embedded in AST)
    const char* formatted_ast = vj_formatter_format_ast_program(formatter, program, parse_source);
    if (!formatted_ast) {
        fprintf(stderr, "Error: Formatting failed for '%s'\n", filename);
        vj_heap_free(source);
        arena_destroy_contents(&arena);
        return 1;
    }

    const std::string restored = has_directives
                                     ? restore_preprocessor_directives(formatted_ast)
                                     : std::string(formatted_ast);
    const char* formatted = restored.c_str();

    // Check if formatting is needed
    bool const needs_format = vj_formatter_needs_formatting(source, formatted);

    if (opts->check_mode) {
        if (needs_format) {
            printf("Would reformat: %s\n", filename);
            vj_heap_free(source);
            arena_destroy_contents(&arena);
            return 1;  // Exit code  1 to indicate file needs formatting
        }
        if (opts->verbose) {
            printf("Already formatted: %s\n", filename);
        }
        vj_heap_free(source);
        arena_destroy_contents(&arena);
        return 0;
    }

    if (opts->diff_mode) {
        if (needs_format) {
            print_unified_diff(filename, source, formatted);
        } else {
            if (opts->verbose) {
                printf("No changes: %s\n", filename);
            }
        }
        vj_heap_free(source);
        arena_destroy_contents(&arena);
        return needs_format ? 1 : 0;
    }

    // Write formatted code
    if (needs_format) {
        if (write_file(filename, formatted)) {
            if (opts->verbose) {
                printf("Formatted: %s\n", filename);
            }
        } else {
            fprintf(stderr, "Error: Failed to write formatted code to '%s'\n", filename);
            vj_heap_free(source);
            arena_destroy_contents(&arena);
            return 1;
        }
    } else {
        if (opts->verbose) {
            printf("Already formatted: %s\n", filename);
        }
    }
    vj_heap_free(source);
    arena_destroy_contents(&arena);
    return 0;
}

// ============================================================================
// Format Directory
// ============================================================================

static int format_directory(const char* dirname, FormatterOptions* opts, VjFormatterConfig* config) {
    DIR* dir = opendir(dirname);
    if (!dir) {
        fprintf(stderr, "Error: Cannot open directory '%s'\n", dirname);
        return 1;
    }

    int error_count = 0;
    struct dirent* entry;

    while ((entry = readdir(dir)) != nullptr) { // NOLINT(concurrency-mt-unsafe): synchronous directory scan
        // Skip . and ..
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }

        // Build full path
        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", dirname, entry->d_name);

        if (is_directory(path)) {
            if (opts->recursive) {
                error_count += format_directory(path, opts, config);
            }
        } else if (is_vj_file(entry->d_name)) {
            error_count += format_file(path, opts, config);
        }
    }

    closedir(dir);
    return error_count;
}

// ============================================================================
// Main
// ============================================================================

static void print_usage(const char* program_name) {
    printf("VJ Code Formatter %s\n\n", VJ_RELEASE_TAG);
    printf("Usage: %s [options] <file.vj>...\n\n", program_name);
    printf("Options:\n");
    printf("  -c, --check          Check if files are formatted (exit 1 if not)\n");
    printf("  -d, --diff           Show formatting diff\n");
    printf("  -r, --recursive      Format directories recursively\n");
    printf("      --config <file>  Use configuration file (.vjfmt.toml)\n");
    printf("  -v, --verbose        Verbose output\n");
    printf("  -h, --help           Show this help message\n");
    printf("      --version        Show version information\n");
    printf("\n");
    printf("Examples:\n");
    printf("  %s source.vj                 # Format file in-place\n", program_name);
    printf("  %s --check source.vj         # Check if formatted\n", program_name);
    printf("  %s --diff source.vj          # Show diff\n", program_name);
    printf("  %s -r src/                   # Format directory recursively\n", program_name);
    printf("  %s --config .vjfmt.toml *.vj # Use custom config\n", program_name);
    printf("\n");
}

static void print_version(void) {
    printf("vjfmt %s\n", VJ_RELEASE_TAG);
    printf("VJ Language Code Formatter\n");
}

int main(int argc, char** argv) {
    FormatterOptions opts = {
        .input_files = nullptr,
        .input_file_count = 0,
        .config_file = nullptr,
        .check_mode = false,
        .diff_mode = false,
        .recursive = false,
        .write_in_place = true,
        .verbose = false,
    };

    // Parse command line options
    static struct option long_options[] = {
        {"check", no_argument, nullptr, 'c'},     {"diff", no_argument, nullptr, 'd'},
        {"recursive", no_argument, nullptr, 'r'}, {"config", required_argument, nullptr, 'C'},
        {"verbose", no_argument, nullptr, 'v'},   {"help", no_argument, nullptr, 'h'},
        {"version", no_argument, nullptr, 'V'},   {nullptr, 0, nullptr, 0}};

    int opt;
    while ((opt = getopt_long(argc, argv, "cdrC:vh", long_options, nullptr)) != -1) { // NOLINT(concurrency-mt-unsafe): single-threaded CLI parsing
        switch (opt) {
            case 'c':
                opts.check_mode = true;
                break;
            case 'd':
                opts.diff_mode = true;
                break;
            case 'r':
                opts.recursive = true;
                break;
            case 'C':
                opts.config_file = optarg;
                break;
            case 'v':
                opts.verbose = true;
                break;
            case 'h':
                print_usage(argv[0]);
                return 0;
            case 'V':
                print_version();
                return 0;
            default:
                print_usage(argv[0]);
                return 1;
        }
    }

    // Collect input files
    if (optind >= argc) {
        fprintf(stderr, "Error: No input files specified\n\n");
        print_usage(argv[0]);
        return 1;
    }

    opts.input_files = (const char**)(argv + optind);
    opts.input_file_count = argc - optind;

    // Load configuration
    Arena config_arena = {};
    arena_init(&config_arena, 1024);

    VjFormatterConfig config;
    if (opts.config_file) {
        config = vj_formatter_load_config(opts.config_file, &config_arena);
    } else {
        config = vj_formatter_default_config();
    }

    // Format files
    int error_count = 0;

    for (size_t i = 0; i < opts.input_file_count; i++) {
        const char* path = opts.input_files[i];

        if (is_directory(path)) {
            if (opts.recursive) {
                error_count += format_directory(path, &opts, &config);
            } else {
                fprintf(stderr, "Error: '%s' is a directory (use -r for recursive)\n", path);
                error_count++;
            }
        } else if (is_vj_file(path)) {
            error_count += format_file(path, &opts, &config);
        } else {
            fprintf(stderr, "Error: '%s' is not a .vj file\n", path);
            error_count++;
        }
    }

    arena_destroy_contents(&config_arena);

    if (opts.check_mode && error_count > 0) {
        printf("\n%d file(s) need formatting\n", error_count);
    }

    return error_count > 0 ? 1 : 0;
}
