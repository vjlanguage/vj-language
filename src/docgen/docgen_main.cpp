/**
 * @file docgen_main.cpp
 * @brief VJ docgen — docgen_main (C++20 migration, Week 14 Day 70)
 *
 * Stage 9 ownership warning: this is a dedicated auxiliary tool entrypoint,
 * not the canonical shipped release-line CLI. For `vj` or `release-*`
 * behavior, check the VJ Language C++ source-layer root cause in src/main.cpp first;
 * only edit this file when the docgen tool contract itself is the broken
 * surface.
 * Edit-frozen for shipped `vj` / `release-*` behavior: do not patch release-line
 * CLI behavior here unless the docgen tool contract itself is the broken
 * surface.
 *
 */

#include "vj/docgen.hpp"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/version.hpp"

#include <getopt.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

// ============================================================================
// CLI Options
// ============================================================================

struct CliOptions {
    const char* input_path;       // Source file or directory
    const char* output_dir;       // Output directory
    const char* project_name;     // Project name
    const char* project_version;  // Project version
    VjDocFormat format;           // Output format
    VjDocTheme theme;             // HTML theme
    const char* custom_css;       // Custom CSS file
    bool include_private;         // Include private items
    bool include_internal;        // Include internal items
    bool single_page;             // Single page HTML output
    bool recursive;               // Recurse into subdirectories
    bool verbose;                 // Verbose output
    bool help;                    // Show help
    bool version;                 // Show version
};

static void print_usage(const char* program) {
    printf("VJ Documentation Generator\n\n");
    printf("Usage: %s [OPTIONS] <input>\n\n", program);
    printf("Arguments:\n");
    printf("  <input>              Source file or directory\n\n");
    printf("Options:\n");
    printf("  -o, --output <dir>   Output directory (default: ./docs)\n");
    printf("  -n, --name <name>    Project name (default: VJ Project)\n");
    printf("  -V, --ver <version>  Project version (default: 1.0.0)\n");
    printf("  -f, --format <fmt>   Output format: html, markdown, json (default: html)\n");
    printf("  -t, --theme <theme>  HTML theme: default, dark, minimal (default: default)\n");
    printf("  -c, --css <file>     Custom CSS file for HTML output\n");
    printf("  -s, --single-page    Generate single-page HTML\n");
    printf("  -p, --private        Include private items\n");
    printf("  -i, --internal       Include internal (@internal) items\n");
    printf("  -r, --recursive      Recursively process directories\n");
    printf("  -v, --verbose        Verbose output\n");
    printf("  -h, --help           Show this help message\n");
    printf("      --version        Show version information\n");
    printf("\nExamples:\n");
    printf("  %s src/               Generate docs for all VJ files in src/\n", program);
    printf("  %s -f markdown src/   Generate Markdown documentation\n", program);
    printf("  %s -t dark -o api/    Use dark theme, output to api/\n", program);
}

static void print_version(void) {
    printf("vjdoc %s\n", VJ_RELEASE_TAG);
    printf("Part of VJ Language Toolchain\n");
}

static CliOptions parse_args(int argc, char** argv) {
    CliOptions opts = {.input_path = nullptr,
                       .output_dir = "./docs",
                       .project_name = "VJ Project",
                       .project_version = "1.0.0",
                       .format = VJ_DOC_FORMAT_HTML,
                       .theme = VJ_DOC_THEME_DEFAULT,
                       .custom_css = nullptr,
                       .include_private = false,
                       .include_internal = false,
                       .single_page = false,
                       .recursive = true,
                       .verbose = false,
                       .help = false,
                       .version = false};

    static struct option long_options[] = {
        {"output", required_argument, nullptr, 'o'}, {"name", required_argument, nullptr, 'n'},
        {"ver", required_argument, nullptr, 'V'},    {"format", required_argument, nullptr, 'f'},
        {"theme", required_argument, nullptr, 't'},  {"css", required_argument, nullptr, 'c'},
        {"single-page", no_argument, nullptr, 's'},  {"private", no_argument, nullptr, 'p'},
        {"internal", no_argument, nullptr, 'i'},     {"recursive", no_argument, nullptr, 'r'},
        {"verbose", no_argument, nullptr, 'v'},      {"help", no_argument, nullptr, 'h'},
        {"version", no_argument, nullptr, 'X'},      {nullptr, 0, nullptr, 0}};

    int opt;
    int option_index = 0;

    // NOLINTNEXTLINE(concurrency-mt-unsafe) -- getopt_long is the platform CLI parser.
    while ((opt = getopt_long(argc, argv, "o:n:V:f:t:c:spirvh", long_options, &option_index)) !=
           -1) {
        switch (opt) {
            case 'o':
                opts.output_dir = optarg;
                break;
            case 'n':
                opts.project_name = optarg;
                break;
            case 'V':
                opts.project_version = optarg;
                break;
            case 'f':
                if (strcmp(optarg, "html") == 0) {
                    opts.format = VJ_DOC_FORMAT_HTML;
                } else if (strcmp(optarg, "markdown") == 0 || strcmp(optarg, "md") == 0) {
                    opts.format = VJ_DOC_FORMAT_MARKDOWN;
                } else if (strcmp(optarg, "json") == 0) {
                    opts.format = VJ_DOC_FORMAT_JSON;
                } else {
                    fprintf(stderr, "Unknown format: %s\n", optarg);
                    opts.help = true;
                }
                break;
            case 't':
                if (strcmp(optarg, "default") == 0 || strcmp(optarg, "light") == 0) {
                    opts.theme = VJ_DOC_THEME_DEFAULT;
                } else if (strcmp(optarg, "dark") == 0) {
                    opts.theme = VJ_DOC_THEME_DARK;
                } else if (strcmp(optarg, "minimal") == 0) {
                    opts.theme = VJ_DOC_THEME_MINIMAL;
                } else {
                    fprintf(stderr, "Unknown theme: %s\n", optarg);
                    opts.help = true;
                }
                break;
            case 'c':
                opts.custom_css = optarg;
                opts.theme = VJ_DOC_THEME_CUSTOM;
                break;
            case 's':
                opts.single_page = true;
                break;
            case 'p':
                opts.include_private = true;
                break;
            case 'i':
                opts.include_internal = true;
                break;
            case 'r':
                opts.recursive = true;
                break;
            case 'v':
                opts.verbose = true;
                break;
            case 'h':
                opts.help = true;
                break;
            case 'X':
                opts.version = true;
                break;
            default:
                opts.help = true;
                break;
        }
    }

    if (optind < argc) {
        opts.input_path = argv[optind];
    }

    return opts;
}

// ============================================================================
// File Processing
// ============================================================================

static bool is_vj_file(const char* path) {
    size_t const len = strlen(path);
    return (len > 3 && strcmp(path + len - 3, ".vj") == 0);
}

static void add_vj_files_recursive(VjDocProject* project, const char* dir_path, bool recursive,
                                   bool verbose) {
    DIR* dir = opendir(dir_path);
    if (!dir) {
        fprintf(stderr, "Cannot open directory: %s\n", dir_path);
        return;
    }

    // NOLINTNEXTLINE(misc-include-cleaner) -- dirent is owned by the POSIX SDK header.
    struct dirent* entry;
    // NOLINTNEXTLINE(concurrency-mt-unsafe) -- readdir is used on this private DIR stream.
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_name[0] == '.') {
            continue;
        }

        char full_path[1024];
        snprintf(full_path, sizeof(full_path), "%s/%s", dir_path, entry->d_name);

        struct stat st;
        if (stat(full_path, &st) != 0) {
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            if (recursive) {
                add_vj_files_recursive(project, full_path, recursive, verbose);
            }
        } else if (S_ISREG(st.st_mode) && is_vj_file(entry->d_name)) {
            if (verbose) {
                printf("Processing: %s\n", full_path);
            }
            vj_doc_project_add_file(project, full_path, nullptr);
        }
    }

    closedir(dir);
}

// ============================================================================
// Main Entry Point
// ============================================================================


int main(int argc, char** argv) {
    CliOptions const opts = parse_args(argc, argv);

    if (opts.version) {
        print_version();
        return 0;
    }

    if (opts.help || !opts.input_path) {
        print_usage(argv[0]);
        return opts.help ? 0 : 1;
    }

    // Create arena and project
    Arena* arena = arena_create(size_t{16} * 1024 * 1024);  // 16MB
    if (!arena) {
        fprintf(stderr, "Failed to create memory arena\n");
        return 1;
    }

    const char* theme_name = "custom";
    switch (opts.theme) {
        case VJ_DOC_THEME_DEFAULT: theme_name = "default"; break;
        case VJ_DOC_THEME_DARK: theme_name = "dark"; break;
        case VJ_DOC_THEME_MINIMAL: theme_name = "minimal"; break;
        default: break;
    }

    // Configure project
    VjDocConfig const config = {.project_name = opts.project_name,
                                .project_version = opts.project_version,
                                .output_dir = opts.output_dir,
                                .template_dir = nullptr,
                                .theme = theme_name,
                                .include_internal = opts.include_internal,
                                .include_private = opts.include_private,
                                .include_source = false,
                                .generate_search_index = true,
                                .generate_toc = true,
                                .syntax_highlight = true,
                                .logo_path = nullptr,
                                .favicon_path = nullptr,
                                .custom_css = opts.custom_css,
                                .custom_js = nullptr,
                                .extra_links = nullptr,
                                .extra_link_count = 0};

    VjDocProject* project = vj_doc_project_create(arena, &config);
    if (!project) {
        fprintf(stderr, "Failed to create documentation project\n");
        arena_destroy(arena);
        return 1;
    }

    // Check input type
    struct stat st;
    if (stat(opts.input_path, &st) != 0) {
        fprintf(stderr, "Cannot access: %s\n", opts.input_path);
        arena_destroy(arena);
        return 1;
    }

    // Process files
    if (S_ISDIR(st.st_mode)) {
        if (opts.verbose) {
            printf("Processing directory: %s\n", opts.input_path);
        }
        add_vj_files_recursive(project, opts.input_path, opts.recursive, opts.verbose);
    } else if (S_ISREG(st.st_mode)) {
        if (opts.verbose) {
            printf("Processing file: %s\n", opts.input_path);
        }
        vj_doc_project_add_file(project, opts.input_path, nullptr);
    } else {
        fprintf(stderr, "Unsupported input type: %s\n", opts.input_path);
        arena_destroy(arena);
        return 1;
    }

    // Generate documentation
    bool success = false;

    switch (opts.format) {
        case VJ_DOC_FORMAT_HTML:
        case VJ_DOC_FORMAT_HTML_SINGLE:
            if (opts.single_page || opts.format == VJ_DOC_FORMAT_HTML_SINGLE) {
                char output_path[512];
                snprintf(output_path, sizeof(output_path), "%s/index.html", opts.output_dir);
                success = vj_doc_generate_html_single(project, output_path);
            } else {
                success = vj_doc_generate_html(project, opts.output_dir);
            }
            break;

        case VJ_DOC_FORMAT_MARKDOWN:
            success = vj_doc_generate_markdown(project, opts.output_dir);
            break;

        case VJ_DOC_FORMAT_JSON: {
            char output_path[512];
            snprintf(output_path, sizeof(output_path), "%s/api.json", opts.output_dir);
            success = vj_doc_generate_json(project, output_path);
            break;
        }

        case VJ_DOC_FORMAT_MAN:
            fprintf(stderr, "Man page format not yet implemented\n");
            success = false;
            break;

        default:
            fprintf(stderr, "Unknown output format\n");
            success = false;
            break;
    }

    // Print stats
    if (opts.verbose) {
        vj_doc_print_stats(project);
    }

    // Cleanup
    arena_destroy(arena);

    if (success) {
        printf("Documentation generated successfully!\n");
        return 0;
    }
    fprintf(stderr, "Documentation generation failed\n");
    return 1;
}
