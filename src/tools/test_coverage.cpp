/**
 * @file test_coverage.cpp
 * @brief Code coverage tracking implementation
 */

#include "../utils/vj_alloc.hpp"
#include "vj/test_runner.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <ctime>


// ============================================================================
// Internal Structures
// ============================================================================

struct CoverageFileEntry {
    char* file_path;
    int* line_hits;
    int line_capacity;
    char** function_names;
    int* function_hits;
    int function_count;
    int function_capacity;
    // Branch coverage: track (line, branch_id) -> (taken_count, not_taken_count)
    int* branch_lines;
    int* branch_ids;
    int* branch_taken;
    int* branch_not_taken;
    int branch_count;
    int branch_capacity;
};

struct CoverageInternal {
    CoverageFileEntry** entries;
    int entry_count;
    int entry_capacity;
};

// ============================================================================
// Helper Functions
// ============================================================================

static char* strdup_safe(const char* str) {
    if (!str) return nullptr;
    size_t const len = strlen(str);
    char* dup = static_cast<char*>(vj_heap_alloc(len + 1));
    if (dup) memcpy(dup, str, len + 1);
    return dup;
}

static CoverageFileEntry* find_or_create_file(VjCoverageContext* ctx, const char* file_path) {
    CoverageInternal* internal = (CoverageInternal*)ctx->internal;
    
    // Find existing
    for (int i = 0; i < internal->entry_count; i++) {
        if (strcmp(internal->entries[i]->file_path, file_path) == 0) {
            return internal->entries[i];
        }
    }
    
    // Create new
    if (internal->entry_count >= internal->entry_capacity) {
        internal->entry_capacity = internal->entry_capacity ? internal->entry_capacity * 2 : 16;
        internal->entries = static_cast<decltype(internal->entries)>(vj_heap_realloc(internal->entries, 
            internal->entry_capacity * sizeof(CoverageFileEntry*)));
    }
    
    CoverageFileEntry* entry = static_cast<CoverageFileEntry*>(vj_heap_calloc(1, sizeof(CoverageFileEntry)));
    entry->file_path = strdup_safe(file_path);
    entry->line_capacity = 1024;
    entry->line_hits = static_cast<decltype(entry->line_hits)>(vj_heap_calloc(entry->line_capacity, sizeof(int)));
    entry->function_capacity = 64;
    entry->function_names = static_cast<decltype(entry->function_names)>(vj_heap_calloc(entry->function_capacity, sizeof(char*)));
    entry->function_hits = static_cast<decltype(entry->function_hits)>(vj_heap_calloc(entry->function_capacity, sizeof(int)));
    entry->branch_capacity = 64;
    entry->branch_lines = static_cast<decltype(entry->branch_lines)>(vj_heap_calloc(entry->branch_capacity, sizeof(int)));
    entry->branch_ids = static_cast<decltype(entry->branch_ids)>(vj_heap_calloc(entry->branch_capacity, sizeof(int)));
    entry->branch_taken = static_cast<decltype(entry->branch_taken)>(vj_heap_calloc(entry->branch_capacity, sizeof(int)));
    entry->branch_not_taken = static_cast<decltype(entry->branch_not_taken)>(vj_heap_calloc(entry->branch_capacity, sizeof(int)));
    
    internal->entries[internal->entry_count++] = entry;
    return entry;
}

static void free_file_entry(CoverageFileEntry* entry) {
    if (!entry) return;
    vj_heap_free(entry->file_path);
    vj_heap_free(entry->line_hits);
    for (int i = 0; i < entry->function_count; i++) {
        vj_heap_free(entry->function_names[i]);
    }
    vj_heap_free(entry->function_names);
    vj_heap_free(entry->function_hits);
    vj_heap_free(entry->branch_lines);
    vj_heap_free(entry->branch_ids);
    vj_heap_free(entry->branch_taken);
    vj_heap_free(entry->branch_not_taken);
    vj_heap_free(entry);
}

// ============================================================================
// Coverage Context
// ============================================================================

VjCoverageContext* vj_coverage_create(void) {
    VjCoverageContext* ctx = static_cast<VjCoverageContext*>(vj_heap_calloc(1, sizeof(VjCoverageContext)));
    if (!ctx) return nullptr;

    ctx->internal = vj_heap_calloc(1, sizeof(CoverageInternal));
    ctx->enabled = false;
    ctx->output_dir = "./coverage";
    
    return ctx;
}

void vj_coverage_destroy(VjCoverageContext* ctx) {
    if (!ctx) return;
    
    CoverageInternal* internal = (CoverageInternal*)ctx->internal;
    if (internal) {
        for (int i = 0; i < internal->entry_count; i++) {
            free_file_entry(internal->entries[i]);
        }
        vj_heap_free(internal->entries);
        vj_heap_free(internal);
    }
    
    for (int i = 0; i < ctx->file_count; i++) {
        if (ctx->files[i]) {
            vj_heap_free(ctx->files[i]->file_path);
            vj_heap_free(ctx->files[i]->lines);
            for (int j = 0; j < ctx->files[i]->function_count; j++) {
                vj_heap_free(ctx->files[i]->functions[j].name);
            }
            vj_heap_free(ctx->files[i]->functions);
            vj_heap_free(ctx->files[i]->branches);
            vj_heap_free(ctx->files[i]);
        }
    }
    vj_heap_free(ctx->files);
    
    vj_heap_free(ctx);
}

void vj_coverage_start(VjCoverageContext* ctx) {
    if (ctx) ctx->enabled = true;
}

void vj_coverage_stop(VjCoverageContext* ctx) {
    if (ctx) ctx->enabled = false;
}

void vj_coverage_reset(VjCoverageContext* ctx) {
    if (!ctx) return;

    CoverageInternal const* internal = (CoverageInternal*)ctx->internal;
    if (!internal) return;
    
    for (int i = 0; i < internal->entry_count; i++) {
        CoverageFileEntry const* entry = internal->entries[i];
        memset(entry->line_hits, 0, entry->line_capacity * sizeof(int));
        memset(entry->function_hits, 0, entry->function_count * sizeof(int));
    }
}

void vj_coverage_hit(VjCoverageContext* ctx, const char* file_path, int line) {
    if (!ctx || !ctx->enabled || !file_path || line < 1) return;
    
    CoverageFileEntry* entry = find_or_create_file(ctx, file_path);
    
    // Grow if needed
    if (line >= entry->line_capacity) {
        int new_cap = entry->line_capacity;
        while (new_cap <= line) new_cap *= 2;
        entry->line_hits = static_cast<decltype(entry->line_hits)>(vj_heap_realloc(entry->line_hits, new_cap * sizeof(int)));
        memset(entry->line_hits + entry->line_capacity, 0, 
            (new_cap - entry->line_capacity) * sizeof(int));
        entry->line_capacity = new_cap;
    }
    
    entry->line_hits[line]++;
}

void vj_coverage_hit_function(VjCoverageContext* ctx, const char* file_path, const char* func_name) {
    if (!ctx || !ctx->enabled || !file_path || !func_name) return;
    
    CoverageFileEntry* entry = find_or_create_file(ctx, file_path);
    
    // Find function
    for (int i = 0; i < entry->function_count; i++) {
        if (strcmp(entry->function_names[i], func_name) == 0) {
            entry->function_hits[i]++;
            return;
        }
    }
    
    // Add new function
    if (entry->function_count >= entry->function_capacity) {
        entry->function_capacity *= 2;
        entry->function_names =
            vj_heap_realloc(entry->function_names, entry->function_capacity * sizeof(char*));
        entry->function_hits = static_cast<decltype(entry->function_hits)>(vj_heap_realloc(entry->function_hits,
            entry->function_capacity * sizeof(int)));
    }
    
    entry->function_names[entry->function_count] = strdup_safe(func_name);
    entry->function_hits[entry->function_count] = 1;
    entry->function_count++;
}

void vj_coverage_hit_branch(VjCoverageContext* ctx, const char* file_path, 
                            int line, int branch_id, bool taken) {
    if (!ctx || !ctx->enabled || !file_path) return;
    
    CoverageFileEntry* entry = find_or_create_file(ctx, file_path);
    
    // Find existing branch entry
    for (int i = 0; i < entry->branch_count; i++) {
        if (entry->branch_lines[i] == line && entry->branch_ids[i] == branch_id) {
            if (taken) {
                entry->branch_taken[i]++;
            } else {
                entry->branch_not_taken[i]++;
            }
            return;
        }
    }
    
    // Add new branch entry
    if (entry->branch_count >= entry->branch_capacity) {
        entry->branch_capacity *= 2;
        entry->branch_lines = static_cast<decltype(entry->branch_lines)>(vj_heap_realloc(entry->branch_lines, 
            entry->branch_capacity * sizeof(int)));
        entry->branch_ids = static_cast<decltype(entry->branch_ids)>(vj_heap_realloc(entry->branch_ids,
            entry->branch_capacity * sizeof(int)));
        entry->branch_taken = static_cast<decltype(entry->branch_taken)>(vj_heap_realloc(entry->branch_taken,
            entry->branch_capacity * sizeof(int)));
        entry->branch_not_taken = static_cast<decltype(entry->branch_not_taken)>(vj_heap_realloc(entry->branch_not_taken,
            entry->branch_capacity * sizeof(int)));
    }

    int const idx = entry->branch_count++;
    entry->branch_lines[idx] = line;
    entry->branch_ids[idx] = branch_id;
    entry->branch_taken[idx] = taken ? 1 : 0;
    entry->branch_not_taken[idx] = taken ? 0 : 1;
}

// ============================================================================
// Coverage Report
// ============================================================================

VjCoverageReport* vj_coverage_report(VjCoverageContext* ctx) {
    if (!ctx) return nullptr;

    CoverageInternal const* internal = (CoverageInternal*)ctx->internal;
    if (!internal) return nullptr;
    
    VjCoverageReport* report = static_cast<VjCoverageReport*>(vj_heap_calloc(1, sizeof(VjCoverageReport)));
    report->file_count = internal->entry_count;
    report->files = static_cast<decltype(report->files)>(vj_heap_calloc(report->file_count, sizeof(VjCoverageFileSummary)));
    report->timestamp = (double)time(nullptr);
    
    for (int i = 0; i < internal->entry_count; i++) {
        CoverageFileEntry const* entry = internal->entries[i];
        VjCoverageFileSummary* summary = &report->files[i];
        
        summary->file_path = strdup_safe(entry->file_path);
        
        // Count lines
        int max_line = 0;
        for (int l = 0; l < entry->line_capacity; l++) {
            if (entry->line_hits[l] > 0) max_line = l;
        }
        
        summary->line_count = max_line;
        summary->lines_executable = 0;
        summary->lines_covered = 0;
        
        summary->lines = static_cast<decltype(summary->lines)>(vj_heap_calloc(max_line + 1, sizeof(VjCoverageLine)));
        for (int l = 1; l <= max_line; l++) {
            summary->lines[l - 1].line_number = l;
            summary->lines[l - 1].hit_count = entry->line_hits[l];
            summary->lines[l - 1].is_executable = true; // Assume all lines are executable
            summary->lines_executable++;
            if (entry->line_hits[l] > 0) {
                summary->lines_covered++;
            }
        }
        
        if (summary->lines_executable > 0) {
            summary->line_coverage = (double)summary->lines_covered / summary->lines_executable * 100.0;
        }
        
        // Functions
        summary->function_count = entry->function_count;
        summary->functions = static_cast<decltype(summary->functions)>(vj_heap_calloc(entry->function_count, sizeof(VjCoverageFunction)));
        summary->functions_covered = 0;
        
        for (int f = 0; f < entry->function_count; f++) {
            summary->functions[f].name = strdup_safe(entry->function_names[f]);
            summary->functions[f].hit_count = entry->function_hits[f];
            if (entry->function_hits[f] > 0) {
                summary->functions_covered++;
            }
        }
        
        if (summary->function_count > 0) {
            summary->function_coverage = (double)summary->functions_covered / summary->function_count * 100.0;
        }
        
        // Aggregate totals
        report->lines_total += summary->lines_executable;
        report->lines_covered += summary->lines_covered;
        report->functions_total += summary->function_count;
        report->functions_covered += summary->functions_covered;
    }
    
    // Overall percentages
    if (report->lines_total > 0) {
        report->line_percentage = static_cast<double>(report->lines_covered) /
                                  static_cast<double>(report->lines_total) * 100.0;
    }
    if (report->functions_total > 0) {
        report->function_percentage = static_cast<double>(report->functions_covered) /
                                      static_cast<double>(report->functions_total) * 100.0;
    }
    
    return report;
}

void vj_coverage_report_free(VjCoverageReport* report) {
    if (!report) return;
    
    for (int i = 0; i < report->file_count; i++) {
        VjCoverageFileSummary const* summary = &report->files[i];
        vj_heap_free(summary->file_path);
        vj_heap_free(summary->lines);
        for (int f = 0; f < summary->function_count; f++) {
            vj_heap_free(summary->functions[f].name);
        }
        vj_heap_free(summary->functions);
        vj_heap_free(summary->branches);
    }
    vj_heap_free(report->files);
    vj_heap_free(report);
}

void vj_coverage_print_summary(const VjCoverageReport* report, FILE* stream) {
    if (!report || !stream) return;
    
    fprintf(stream, "\n");
    fprintf(stream, "╔══════════════════════════════════════════════════════════════╗\n");
    fprintf(stream, "║                    Code Coverage Report                      ║\n");
    fprintf(stream, "╠══════════════════════════════════════════════════════════════╣\n");
    fprintf(stream, "║ Lines:     %5zu / %5zu   (%5.1f%%)                           ║\n",
        report->lines_covered, report->lines_total, report->line_percentage);
    fprintf(stream, "║ Functions: %5zu / %5zu   (%5.1f%%)                           ║\n",
        report->functions_covered, report->functions_total, report->function_percentage);
    fprintf(stream, "║ Branches:  %5zu / %5zu   (%5.1f%%)                           ║\n",
        report->branches_covered, report->branches_total, report->branch_percentage);
    fprintf(stream, "╚══════════════════════════════════════════════════════════════╝\n");
    
    if (report->file_count > 0) {
        fprintf(stream, "\nPer-file coverage:\n");
        fprintf(stream, "%-40s %8s %8s\n", "File", "Lines", "Funcs");
        fprintf(stream, "─────────────────────────────────────────────────────────\n");
        
        for (int i = 0; i < report->file_count; i++) {
            VjCoverageFileSummary const* f = &report->files[i];
            fprintf(stream, "%-40s %5.1f%% %5.1f%%\n",
                f->file_path, f->line_coverage, f->function_coverage);
        }
    }
}

// ============================================================================
// Export Functions
// ============================================================================

bool vj_coverage_export_lcov(VjCoverageContext* ctx, const char* filepath) {
    if (!ctx || !filepath) return false;
    
    VjCoverageReport* report = vj_coverage_report(ctx);
    if (!report) return false;
    
    FILE* f = fopen(filepath, "w");
    if (!f) {
        vj_coverage_report_free(report);
        return false;
    }
    
    for (int i = 0; i < report->file_count; i++) {
        VjCoverageFileSummary const* summary = &report->files[i];

        fprintf(f, "TN:\n");
        fprintf(f, "SF:%s\n", summary->file_path);
        
        // Functions
        for (int j = 0; j < summary->function_count; j++) {
            fprintf(f, "FN:%d,%s\n", summary->functions[j].start_line, summary->functions[j].name);
        }
        for (int j = 0; j < summary->function_count; j++) {
            fprintf(f, "FNDA:%d,%s\n", summary->functions[j].hit_count, summary->functions[j].name);
        }
        fprintf(f, "FNF:%d\n", summary->function_count);
        fprintf(f, "FNH:%d\n", summary->functions_covered);
        
        // Lines
        for (int l = 0; l < summary->line_count; l++) {
            if (summary->lines[l].is_executable) {
                fprintf(f, "DA:%d,%d\n", summary->lines[l].line_number, summary->lines[l].hit_count);
            }
        }
        fprintf(f, "LF:%d\n", summary->lines_executable);
        fprintf(f, "LH:%d\n", summary->lines_covered);
        
        fprintf(f, "end_of_record\n");
    }
    
    fclose(f);
    vj_coverage_report_free(report);
    return true;
}

bool vj_coverage_export_html(VjCoverageContext* ctx, const char* output_dir) {
    if (!ctx || !output_dir) return false;
    
    VjCoverageReport* report = vj_coverage_report(ctx);
    if (!report) return false;
    
    // Create index.html
    char path[1024];
    snprintf(path, sizeof(path), "%s/index.html", output_dir);
    
    FILE* f = fopen(path, "w");
    if (!f) {
        vj_coverage_report_free(report);
        return false;
    }
    
    fprintf(f, "<!DOCTYPE html>\n<html>\n<head>\n");
    fprintf(f, "<title>Coverage Report</title>\n");
    fprintf(f, "<style>\n");
    fprintf(f, "body { font-family: sans-serif; margin: 20px; }\n");
    fprintf(f, "table { border-collapse: collapse; width: 100%%; }\n");
    fprintf(f, "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }\n");
    fprintf(f, "th { background-color: #4CAF50; color: white; }\n");
    fprintf(f, ".high { background-color: #90EE90; }\n");
    fprintf(f, ".medium { background-color: #FFD700; }\n");
    fprintf(f, ".low { background-color: #FF6347; }\n");
    fprintf(f, "</style>\n</head>\n<body>\n");
    
    fprintf(f, "<h1>Code Coverage Report</h1>\n");
    fprintf(f, "<h2>Summary</h2>\n");
    fprintf(f, "<p>Line Coverage: %.1f%% (%zu/%zu)</p>\n",
        report->line_percentage, report->lines_covered, report->lines_total);
    fprintf(f, "<p>Function Coverage: %.1f%% (%zu/%zu)</p>\n",
        report->function_percentage, report->functions_covered, report->functions_total);
    
    fprintf(f, "<h2>Files</h2>\n");
    fprintf(f, "<table>\n<tr><th>File</th><th>Lines</th><th>Functions</th></tr>\n");
    
    for (int i = 0; i < report->file_count; i++) {
        VjCoverageFileSummary const* s = &report->files[i];
        const char* line_class = "low";
        if (s->line_coverage >= 80) {
            line_class = "high";
        } else if (s->line_coverage >= 50) {
            line_class = "medium";
        }
        fprintf(f, "<tr><td>%s</td><td class=\"%s\">%.1f%%</td><td>%.1f%%</td></tr>\n",
            s->file_path, line_class, s->line_coverage, s->function_coverage);
    }
    
    fprintf(f, "</table>\n</body>\n</html>\n");
    fclose(f);
    
    vj_coverage_report_free(report);
    return true;
}

bool vj_coverage_export_json(VjCoverageContext* ctx, const char* filepath) {
    if (!ctx || !filepath) return false;
    
    VjCoverageReport* report = vj_coverage_report(ctx);
    if (!report) return false;
    
    FILE* f = fopen(filepath, "w");
    if (!f) {
        vj_coverage_report_free(report);
        return false;
    }
    
    fprintf(f, "{\n");
    fprintf(f, "  \"summary\": {\n");
    fprintf(f, "    \"line_coverage\": %.2f,\n", report->line_percentage);
    fprintf(f, "    \"function_coverage\": %.2f,\n", report->function_percentage);
    fprintf(f, "    \"branch_coverage\": %.2f,\n", report->branch_percentage);
    fprintf(f, "    \"total_lines\": %zu,\n", report->lines_total);
    fprintf(f, "    \"covered_lines\": %zu,\n", report->lines_covered);
    fprintf(f, "    \"total_functions\": %zu,\n", report->functions_total);
    fprintf(f, "    \"covered_functions\": %zu\n", report->functions_covered);
    fprintf(f, "  },\n");
    fprintf(f, "  \"files\": [\n");
    
    for (int i = 0; i < report->file_count; i++) {
        VjCoverageFileSummary const* s = &report->files[i];
        fprintf(f, "    {\n");
        fprintf(f, "      \"path\": \"%s\",\n", s->file_path);
        fprintf(f, "      \"line_coverage\": %.2f,\n", s->line_coverage);
        fprintf(f, "      \"function_coverage\": %.2f,\n", s->function_coverage);
        fprintf(f, "      \"lines_covered\": %d,\n", s->lines_covered);
        fprintf(f, "      \"lines_total\": %d\n", s->lines_executable);
        fprintf(f, "    }%s\n", i < report->file_count - 1 ? "," : "");
    }
    
    fprintf(f, "  ]\n");
    fprintf(f, "}\n");
    
    fclose(f);
    vj_coverage_report_free(report);
    return true;
}

void vj_coverage_merge(VjCoverageContext* dst, const VjCoverageContext* src) {
    if (!dst || !src) return;

    CoverageInternal const* src_internal = (CoverageInternal*)src->internal;
    if (!src_internal) return;
    
    for (int i = 0; i < src_internal->entry_count; i++) {
        CoverageFileEntry const* src_entry = src_internal->entries[i];
        CoverageFileEntry* dst_entry = find_or_create_file(dst, src_entry->file_path);
        
        // Merge line hits
        for (int l = 0; l < src_entry->line_capacity; l++) {
            if (src_entry->line_hits[l] > 0) {
                if (l >= dst_entry->line_capacity) {
                    int new_cap = dst_entry->line_capacity;
                    while (new_cap <= l) new_cap *= 2;
                    dst_entry->line_hits = static_cast<decltype(dst_entry->line_hits)>(vj_heap_realloc(dst_entry->line_hits, new_cap * sizeof(int)));
                    memset(dst_entry->line_hits + dst_entry->line_capacity, 0,
                        (new_cap - dst_entry->line_capacity) * sizeof(int));
                    dst_entry->line_capacity = new_cap;
                }
                dst_entry->line_hits[l] += src_entry->line_hits[l];
            }
        }
        
        // Merge function hits
        for (int f = 0; f < src_entry->function_count; f++) {
            vj_coverage_hit_function(dst, src_entry->file_path, src_entry->function_names[f]);
        }
    }
}
