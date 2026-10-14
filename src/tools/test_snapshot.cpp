/**
 * @file test_snapshot.cpp
 * @brief Snapshot testing implementation
 */

#include <dirent.h>
#include <cstdio>
#include "../utils/vj_alloc.hpp"
#include "vj/test_runner.hpp"

#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <sys/stat.h>
#include <dirent.h>
#include <cerrno>


#ifdef _WIN32
#include <direct.h>
#ifndef mkdir
#define mkdir(path, mode) _mkdir(path)
#endif
#endif

// ============================================================================
// Internal Structures
// ============================================================================

struct SnapshotEntry {
    char* name;
    char* content;
    bool used;
};

struct SnapshotInternal {
    SnapshotEntry** entries;
    int entry_count;
    int entry_capacity;
    char* current_file;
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

static bool ensure_dir_exists(const char* path) {
    struct stat st;
    if (stat(path, &st) == 0) {
        return S_ISDIR(st.st_mode);
    }
    return mkdir(path, 0755) == 0;
}

static char* build_snapshot_path(VjSnapshotContext* ctx, const char* name) {
    char* path = static_cast<char*>(vj_heap_alloc(VJ_TEST_MAX_PATH));
    if (!path) return nullptr;
    
    // Create snapshot file path: snapshot_dir/test_file/test_name/name.snap
    snprintf(path, VJ_TEST_MAX_PATH, "%s/%s_%s.snap",
        ctx->snapshot_dir,
        ctx->test_name ? ctx->test_name : "unknown",
        name);
    
    return path;
}

static char* read_file_contents(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return nullptr;
    
    fseek(f, 0, SEEK_END);
    long const file_size = ftell(f);
    if (file_size < 0) {
        fclose(f);
        return nullptr;
    }
    size_t const size = static_cast<size_t>(file_size);
    fseek(f, 0, SEEK_SET);
    
    char* content = static_cast<char*>(vj_heap_alloc(size + 1));
    if (content) {
        size_t const chunks_read = fread(content, size, 1, f);
        if (chunks_read != 1 && size != 0) {
            vj_heap_free(content);
            content = nullptr;
        } else {
            content[size] = '\0';
        }
    }
    
    fclose(f);
    return content;
}

static bool write_file_contents(const char* path, const char* content) {
    FILE* f = fopen(path, "w");
    if (!f) return false;
    
    fputs(content, f);
    fclose(f);
    return true;
}

static char* compute_diff(const char* expected, const char* actual) {
    // Simple line-by-line diff
    size_t const diff_size = strlen(expected) + strlen(actual) + 1024;
    char* diff = static_cast<char*>(vj_heap_alloc(diff_size));
    if (!diff) return nullptr;
    
    int pos = 0;
    pos += snprintf(diff + pos, diff_size - pos, "--- expected\n+++ actual\n");
    
    // Split into lines and compare
    const char* exp_line = expected;
    const char* act_line = actual;
    int line_num = 1;
    
    while (*exp_line || *act_line) {
        // Find end of current lines
        const char* exp_end = strchr(exp_line, '\n');
        const char* act_end = strchr(act_line, '\n');

        size_t const exp_len = exp_end ? (size_t)(exp_end - exp_line) : strlen(exp_line);
        size_t const act_len = act_end ? (size_t)(act_end - act_line) : strlen(act_line);

        bool const same = (exp_len == act_len) && (strncmp(exp_line, act_line, exp_len) == 0);

        if (!same) {
            if (*exp_line) {
                pos += snprintf(diff + pos, diff_size - pos, "@@ line %d @@\n", line_num);
                pos += snprintf(diff + pos, diff_size - pos, "-%.*s\n", (int)exp_len, exp_line);
            }
            if (*act_line) {
                pos += snprintf(diff + pos, diff_size - pos, "+%.*s\n", (int)act_len, act_line);
            }
        }
        
        exp_line = exp_end ? exp_end + 1 : exp_line + exp_len;
        act_line = act_end ? act_end + 1 : act_line + act_len;
        line_num++;
        
        if (pos >= (int)diff_size - 100) break;
    }
    
    return diff;
}

static void mark_snapshot_used(VjSnapshotContext* ctx, const char* name) {
    SnapshotInternal* internal = (SnapshotInternal*)ctx->internal;
    if (!internal) return;
    
    // Find existing entry
    for (int i = 0; i < internal->entry_count; i++) {
        if (strcmp(internal->entries[i]->name, name) == 0) {
            internal->entries[i]->used = true;
            return;
        }
    }
    
    // Create new entry
    if (internal->entry_count >= internal->entry_capacity) {
        internal->entry_capacity *= 2;
        internal->entries = static_cast<decltype(internal->entries)>(vj_heap_realloc(internal->entries, 
            internal->entry_capacity * sizeof(SnapshotEntry*)));
    }
    
    SnapshotEntry* entry = static_cast<SnapshotEntry*>(vj_heap_calloc(1, sizeof(SnapshotEntry)));
    entry->name = strdup_safe(name);
    entry->used = true;
    internal->entries[internal->entry_count++] = entry;
}

// ============================================================================
// Snapshot Context
// ============================================================================

VjSnapshotContext* vj_snapshot_create(const char* snapshot_dir) {
    VjSnapshotContext* ctx = static_cast<VjSnapshotContext*>(vj_heap_calloc(1, sizeof(VjSnapshotContext)));
    if (!ctx) return nullptr;
    
    ctx->snapshot_dir = snapshot_dir ? snapshot_dir : VJ_TEST_DEFAULT_SNAPSHOT_DIR;
    ctx->update_mode = false;
    ctx->ci_mode = false;

    ctx->internal = vj_heap_calloc(1, sizeof(SnapshotInternal));
    SnapshotInternal* internal = (SnapshotInternal*)ctx->internal;
    internal->entry_capacity = 64;
    internal->entries = static_cast<decltype(internal->entries)>(vj_heap_calloc(internal->entry_capacity, sizeof(SnapshotEntry*)));
    
    ensure_dir_exists(ctx->snapshot_dir);
    
    return ctx;
}

void vj_snapshot_destroy(VjSnapshotContext* ctx) {
    if (!ctx) return;
    
    SnapshotInternal* internal = (SnapshotInternal*)ctx->internal;
    if (internal) {
        for (int i = 0; i < internal->entry_count; i++) {
            vj_heap_free(internal->entries[i]->name);
            vj_heap_free(internal->entries[i]->content);
            vj_heap_free(internal->entries[i]);
        }
        vj_heap_free(internal->entries);
        vj_heap_free(internal->current_file);
        vj_heap_free(internal);
    }
    
    for (int i = 0; i < ctx->diff_count; i++) {
        vj_snapshot_diff_free(ctx->diffs[i]);
    }
    vj_heap_free(ctx->diffs);
    
    vj_heap_free(ctx);
}

void vj_snapshot_set_test(VjSnapshotContext* ctx, const char* test_file, const char* test_name) {
    if (!ctx) return;
    
    ctx->test_file = test_file;
    ctx->test_name = test_name;
}

VjSnapshotResult vj_snapshot_assert(VjSnapshotContext* ctx, const char* name, const char* value) {
    if (!ctx || !name || !value) return VJ_SNAPSHOT_ERROR;
    
    // Mark this snapshot as used for pruning
    mark_snapshot_used(ctx, name);
    
    char* path = build_snapshot_path(ctx, name);
    if (!path) return VJ_SNAPSHOT_ERROR;
    
    char* expected = read_file_contents(path);
    
    if (!expected) {
        // New snapshot
        if (ctx->ci_mode) {
            // In CI mode, new snapshots are failures
            vj_heap_free(path);
            ctx->snapshots_failed++;
            return VJ_SNAPSHOT_NEW;
        }
        
        // Create new snapshot
        if (write_file_contents(path, value)) {
            ctx->snapshots_added++;
            vj_heap_free(path);
            return VJ_SNAPSHOT_NEW;
        }
        vj_heap_free(path);
        return VJ_SNAPSHOT_ERROR;
    }
    
    // Compare
    if (strcmp(expected, value) == 0) {
        ctx->snapshots_matched++;
        vj_heap_free(expected);
        vj_heap_free(path);
        return VJ_SNAPSHOT_MATCH;
    }
    
    // Mismatch
    if (ctx->update_mode) {
        // Update snapshot
        if (write_file_contents(path, value)) {
            ctx->snapshots_updated++;
            vj_heap_free(expected);
            vj_heap_free(path);
            return VJ_SNAPSHOT_UPDATED;
        }
        vj_heap_free(expected);
        vj_heap_free(path);
        return VJ_SNAPSHOT_ERROR;
    }
    
    // Record diff
    VjSnapshotDiff* diff = static_cast<VjSnapshotDiff*>(vj_heap_calloc(1, sizeof(VjSnapshotDiff)));
    diff->snapshot_name = strdup_safe(name);
    diff->expected = expected;
    diff->actual = strdup_safe(value);
    diff->diff_text = compute_diff(expected, value);
    
    // Count lines
    for (const char* p = diff->diff_text; *p; p++) {
        if (*p == '+' && (p == diff->diff_text || p[-1] == '\n')) diff->added_lines++;
        if (*p == '-' && (p == diff->diff_text || p[-1] == '\n')) diff->removed_lines++;
    }
    
    ctx->diffs = static_cast<decltype(ctx->diffs)>(vj_heap_realloc(ctx->diffs, (ctx->diff_count + 1) * sizeof(VjSnapshotDiff*)));
    ctx->diffs[ctx->diff_count++] = diff;
    
    ctx->snapshots_failed++;
    vj_heap_free(path);
    return VJ_SNAPSHOT_MISMATCH;
}

VjSnapshotResult vj_snapshot_assert_inline(VjSnapshotContext* ctx, const char* value, const char* expected) {
    if (!ctx || !value || !expected) return VJ_SNAPSHOT_ERROR;
    
    if (strcmp(expected, value) == 0) {
        ctx->snapshots_matched++;
        return VJ_SNAPSHOT_MATCH;
    }
    
    ctx->snapshots_failed++;
    return VJ_SNAPSHOT_MISMATCH;
}

bool vj_snapshot_update(VjSnapshotContext* ctx, const char* name, const char* value) {
    if (!ctx || !name || !value) return false;
    
    char* path = build_snapshot_path(ctx, name);
    if (!path) return false;

    bool const result = write_file_contents(path, value);
    vj_heap_free(path);
    
    if (result) ctx->snapshots_updated++;
    return result;
}

VjSnapshotDiff* vj_snapshot_diff(VjSnapshotContext* ctx, const char* name) {
    if (!ctx || !name) return nullptr;
    
    for (int i = 0; i < ctx->diff_count; i++) {
        if (strcmp(ctx->diffs[i]->snapshot_name, name) == 0) {
            return ctx->diffs[i];
        }
    }
    
    return nullptr;
}

void vj_snapshot_diff_free(VjSnapshotDiff* diff) {
    if (!diff) return;
    
    vj_heap_free(diff->snapshot_name);
    vj_heap_free(diff->expected);
    vj_heap_free(diff->actual);
    vj_heap_free(diff->diff_text);
    vj_heap_free(diff);
}

void vj_snapshot_print_summary(VjSnapshotContext* ctx, FILE* stream) {
    if (!ctx || !stream) return;
    
    fprintf(stream, "\nSnapshot Summary:\n");
    fprintf(stream, "  %d matched\n", ctx->snapshots_matched);
    
    if (ctx->snapshots_added > 0) {
        fprintf(stream, "  %d added\n", ctx->snapshots_added);
    }
    if (ctx->snapshots_updated > 0) {
        fprintf(stream, "  %d updated\n", ctx->snapshots_updated);
    }
    if (ctx->snapshots_failed > 0) {
        fprintf(stream, "  %d failed\n", ctx->snapshots_failed);
    }
    
    // Print diffs
    for (int i = 0; i < ctx->diff_count; i++) {
        VjSnapshotDiff const* diff = ctx->diffs[i];
        fprintf(stream, "\n  Snapshot '%s' does not match:\n", diff->snapshot_name);
        fprintf(stream, "    -%d lines, +%d lines\n", diff->removed_lines, diff->added_lines);
        if (diff->diff_text) {
            fprintf(stream, "%s\n", diff->diff_text);
        }
    }
}

int vj_snapshot_prune(VjSnapshotContext* ctx) {
    if (!ctx) return 0;

    SnapshotInternal const* internal = (SnapshotInternal*)ctx->internal;
    if (!internal) return 0;
    
    int pruned = 0;
    
    // Scan snapshot directory for .snap files
    DIR* dir = opendir(ctx->snapshot_dir);
    if (!dir) return 0;
    
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) { // NOLINT(concurrency-mt-unsafe): synchronous snapshot scan
        // Check if it's a .snap file
        size_t const name_len = strlen(entry->d_name);
        if (name_len < 5) continue;
        if (strcmp(entry->d_name + name_len - 5, ".snap") != 0) continue;
        
        // Check if this snapshot was used
        bool was_used = false;
        for (int i = 0; i < internal->entry_count; i++) {
            if (internal->entries[i]->used) {
                // Extract snapshot name from file name
                // Format: testname_snapshotname.snap
                char check_name[VJ_TEST_MAX_PATH];
                snprintf(check_name, sizeof(check_name), "%s_%s.snap",
                    ctx->test_name ? ctx->test_name : "unknown",
                    internal->entries[i]->name);
                
                if (strcmp(entry->d_name, check_name) == 0) {
                    was_used = true;
                    break;
                }
            }
        }
        
        // Remove unused snapshot file
        if (!was_used) {
            char path[VJ_TEST_MAX_PATH];
            snprintf(path, sizeof(path), "%s/%s", ctx->snapshot_dir, entry->d_name);
            if (remove(path) == 0) {
                pruned++;
            }
        }
    }
    
    closedir(dir);
    return pruned;
}
