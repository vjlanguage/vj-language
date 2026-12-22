#include "../module/binary_stdlib.hpp"
#include "vj/semantic_body_store.hpp"
#include "semantic_pack_owner.hpp"
/**
 * @file module.cpp
 * @brief Module system implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ast.hpp"
#include "vj/ast_visitor.hpp"
using enum ASTDeclType;
#include "vj/arena.hpp"
#include "vj/symbol_table.hpp"
#include "vj/symbol_table_impl.hpp"
#include "vj/ast.hpp"
#include "vj/hashtable.hpp"
#include "vj/utils/hashtable.hpp"
#include "vj/token.hpp"
#include "vj/type.hpp"
#include "vj/type_impl.hpp"
#include "vj/scope.hpp"
#include "package_resolver.hpp"
#include "intrinsic_module_provider.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/preprocessor.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/module.hpp"
#include "module_internal.hpp"
#include "vj/package_compilation.hpp"
#include "vj/platform.hpp"

#include <algorithm>
#include <cstdio>
#include <cerrno>
#include <limits>
#include <memory>
#include <chrono>
#include <filesystem>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <condition_variable>
#include <mutex>
#include <new>
#include <string>
#include <sys/stat.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <thread>


#ifdef VJ_USE_XXHASH
#include "vj_xxhash.hpp"
#endif

#ifdef _WIN32
#include <direct.h>
#define PATH_SEPARATOR '\\'
#define getcwd _getcwd
#else
#define PATH_SEPARATOR '/'
#endif
// ============================================================================
// Helper Functions
// ============================================================================

static bool module_finalize_loaded_state(VJModule* module,
                                         Arena* arena);
static char* read_file_contents(const char* path, size_t* out_length,
                                std::string* error = nullptr);

static char* string_dup(Arena* arena, const char* str, size_t len) {
    if (!str || len == std::numeric_limits<size_t>::max()) return nullptr;
    char* dup = static_cast<char*>(arena_alloc(arena, len + 1));
    if (dup) {
        memcpy(dup, str, len);
        dup[len] = '\0';
    }
    return dup;
}

static bool module_load_profile_enabled() {
    const char* value = std::getenv("VJ_MODULE_LOAD_PROFILE");
    return value && strcmp(value, "1") == 0;
}

static bool string_equals(const char* a, size_t a_len, const char* b, size_t b_len) {
    if (a_len != b_len) return false;
    return memcmp(a, b, a_len) == 0;
}

static const char* module_canonical_sort_path(const VJModule* module) {
    if (!module) {
        return "";
    }
    if (module->resolved_path && module->resolved_path[0] != '\0') {
        return module->resolved_path;
    }
    if (module->path && module->path[0] != '\0') {
        return module->path;
    }
    return "";
}

static const char* module_symbol_preferred_path(const Symbol* module_sym) {
    if (!module_sym || module_sym->kind != SYMBOL_MODULE) {
        return nullptr;
    }

    if (module_sym->module_path && module_sym->module_path[0] != '\0') {
        return module_sym->module_path;
    }

    VJModule const* raw_module = module_sym->module;
    if (raw_module && raw_module->resolved_path && raw_module->resolved_path[0] != '\0') {
        return raw_module->resolved_path;
    }
    if (raw_module && raw_module->path && raw_module->path[0] != '\0') {
        return raw_module->path;
    }
    return nullptr;
}

static bool module_raw_module_path_conflicts_with_symbol_path(const Symbol* module_sym) {
    if (!module_sym || module_sym->kind != SYMBOL_MODULE || !module_sym->module ||
        !module_sym->module_path || module_sym->module_path[0] == '\0') {
        return false;
    }

    VJModule const* raw_module = module_sym->module;
    if (!raw_module || !raw_module->resolved_path || raw_module->resolved_path[0] != '/') {
        return false;
    }

    if (module_sym->module_path[0] != '/') {
        return false;
    }

    return strcmp(raw_module->resolved_path, module_sym->module_path) != 0;
}

static const char* module_loader_symbol_owner_error(VJModuleLoader* loader,
                                                    const Symbol* module_sym) {
    if (!loader || !module_sym || module_sym->kind != SYMBOL_MODULE) {
        return nullptr;
    }

    VJModule const* raw_module = module_sym->module;
    if (const char* raw_error = module_get_loader_owned_error(raw_module)) {
        return raw_error;
    }

    const char* candidates[3] = {
        module_sym->module_path,
        module_symbol_preferred_path(module_sym),
        raw_module ? raw_module->resolved_path : nullptr,
    };
    for (const char* candidate : candidates) {
        if (!candidate || candidate[0] == '\0') {
            continue;
        }
        VJModule const* cached = module_loader_get_cached(loader, candidate);
        if (const char* cached_error = module_get_loader_owned_error(cached)) {
            return cached_error;
        }
    }

    const char* loader_error = module_loader_get_error(loader);
    return loader_error && loader_error[0] != '\0' ? loader_error : nullptr;
}

static ASTDecl* module_unwrap_export_decl(ASTDecl* decl) {
    if (!decl || decl->type != DECL_EXPORT || !decl->as.export_decl) {
        return decl;
    }

    VJExportDecl const* export_decl = decl->as.export_decl;
    if (export_decl->kind != EXPORT_DECLARATION) {
        return decl;
    }

    return export_decl->as.decl.declaration ? export_decl->as.decl.declaration : decl;
}

// Source hydration workers already have an authenticated semantic interface
// for the module they are opening.  Keep the source AST for bodies, but bind
// its declarations to a clone of that interface instead of running the full
// declaration/import collection pass again.  This is the implementation-side
// equivalent of loading a code-cache record with a source identity check.
static const char* module_source_decl_name(ASTDecl* declaration, size_t* length_out) {
    if (length_out) *length_out = 0;
    ASTDecl* decl = module_unwrap_export_decl(declaration);
    if (!decl) return nullptr;
    const char* name = nullptr;
    size_t length = 0;
    switch (decl->type) {
        case DECL_FUNCTION:
            name = decl->as.func.name;
            length = decl->as.func.name_length;
            break;
        case DECL_VARIABLE:
            name = decl->as.var.name;
            length = decl->as.var.name_length;
            break;
        case DECL_STRUCT:
            name = decl->as.struct_decl.name;
            length = decl->as.struct_decl.name_length;
            break;
        case DECL_ENUM:
            name = decl->as.enum_decl.name;
            length = decl->as.enum_decl.name_length;
            break;
        case DECL_INTERFACE:
            name = decl->as.interface_decl.name;
            length = decl->as.interface_decl.name_length;
            break;
        case DECL_TYPE_ALIAS:
            name = decl->as.type_alias.name;
            length = decl->as.type_alias.name_length;
            break;
        default:
            break;
    }
    if (length_out) *length_out = length;
    return name;
}

static bool module_bind_source_declarations_to_interface(
    VJModuleLoader* loader, VJModule* module, SemanticAnalyzer* analyzer,
    VJModule* interface_module) {
    if (!loader || !module || !module->ast || !analyzer || !interface_module ||
        !interface_module->semantic_symbol_table) {
        return false;
    }
    const bool profile = module_load_profile_enabled();
    const auto bind_started = std::chrono::steady_clock::now();
    auto phase_ms = [&](const auto& started) -> double {
        return std::chrono::duration<double, std::milli>(
                   std::chrono::steady_clock::now() - started)
            .count();
    };
    SymbolTable* interface_symbols = static_cast<SymbolTable*>(
        interface_module->semantic_symbol_table);
    const auto clone_started = std::chrono::steady_clock::now();
    SymbolTable* cloned_symbols = symbol_table_clone_for_worker(interface_symbols);
    if (!cloned_symbols) {
        return false;
    }
    const double clone_ms = phase_ms(clone_started);

    if (analyzer->owns_module_loader && analyzer->module_loader && analyzer->module_loader != loader) {
        module_loader_free(static_cast<VJModuleLoader*>(analyzer->module_loader));
    }
    if (analyzer->symbol_table) {
        symbol_table_destroy(analyzer->symbol_table);
    }
    analyzer->symbol_table = cloned_symbols;
    analyzer->module_loader = loader;
    analyzer->owns_module_loader = false;
    analyzer->canonical_stdlib_path = loader->config.std_lib_path;
    analyzer->source_path = module->resolved_path;
    analyzer->config.defer_function_bodies = true;

    // Reapply the source-level transformations that normally precede semantic
    // passes. In particular, async/await must be lowered before IR sees a
    // deferred body; the interface pack stores types and declarations, not a
    // mutated source AST.
    const auto prepare_started = std::chrono::steady_clock::now();
    if (!semantic_prepare_deferred_source_program(analyzer, module->ast)) {
        symbol_table_destroy(cloned_symbols);
        analyzer->symbol_table = nullptr;
        return false;
    }
    const double prepare_ms = phase_ms(prepare_started);

    // Builtins belong to the worker analyzer's execution context rather than
    // to a module's persisted interface table. Restore them before imports so
    // deferred bodies see the same global baseline as a normal analysis.
    const auto imports_started = std::chrono::steady_clock::now();
    semantic_register_builtins(analyzer);

    // The semantic interface pack deliberately excludes imported aliases from
    // the exported symbol table. Recollect only source import declarations so
    // deferred bodies can resolve names such as `db` without replaying the
    // module's complete declaration collection pass.
    semantic_collect_import_declarations(analyzer, module->ast);
    const double imports_ms = phase_ms(imports_started);

    const auto declarations_started = std::chrono::steady_clock::now();
    for (size_t index = 0; index < module->ast->decl_count; ++index) {
        ASTDecl* declaration = module->ast->declarations[index];
        size_t name_length = 0;
        const char* name = module_source_decl_name(declaration, &name_length);
        if (!name || name_length == 0 || name_length >= 256) continue;
        char name_buffer[256];
        memcpy(name_buffer, name, name_length);
        name_buffer[name_length] = '\0';
        Symbol* symbol = symbol_table_lookup(cloned_symbols, name_buffer);
        if (symbol) {
            symbol->declaration = module_unwrap_export_decl(declaration);
        }
    }
    if (profile) {
        std::fprintf(stderr,
                     "[VJ_MODULE_BIND_PROFILE] path=%s clone_ms=%.3f prepare_ms=%.3f "
                     "imports_ms=%.3f declarations_ms=%.3f total_ms=%.3f decl_count=%zu\n",
                     module->resolved_path ? module->resolved_path : "<unknown>", clone_ms,
                     prepare_ms, imports_ms, phase_ms(declarations_started),
                     phase_ms(bind_started), module->ast->decl_count);
    }

    module->semantic_symbol_table = cloned_symbols;
    return true;
}

static bool path_is_absolute(const char* path) {
    if (!path || path[0] == '\0') return false;
#ifdef _WIN32
    // Windows: C:\ or \\server
    return (path[1] == ':' && (path[2] == '/' || path[2] == '\\')) ||
           (path[0] == '\\' && path[1] == '\\');
#else
    // Unix: starts with /
    return path[0] == '/';
#endif
}

static bool module_path_looks_like_filesystem_path(const char* module_path) {
    if (!module_path || module_path[0] == '\0') {
        return false;
    }

    if (path_is_absolute(module_path) || module_is_relative_path(module_path)) {
        return true;
    }

    return strchr(module_path, '/') != nullptr ||
           strchr(module_path, '\\') != nullptr ||
           strstr(module_path, ".vj") != nullptr;
}

static void path_normalize(char* path) {
    // Convert backslashes to forward slashes
    if (!path) return;

    char fixed_path[1024];
    size_t fixed_len = 0;
    for (const char* p = path; *p && fixed_len + 1 < sizeof(fixed_path); p++) {
        fixed_path[fixed_len++] = (*p == '\\') ? '/' : *p;
    }
    fixed_path[fixed_len] = '\0';

    // Split into normalized components and collapse . / .. segments.
    const char* components[256];
    size_t component_lengths[256];
    bool const absolute_path = fixed_path[0] == '/';
    size_t depth = 0;
    const char* cursor = fixed_path;
    while (*cursor) {
        while (*cursor == '/') cursor++;
        if (!*cursor) break;

        const char* segment_end = cursor;
        while (*segment_end && *segment_end != '/') segment_end++;
        size_t const segment_len = (size_t)(segment_end - cursor);

        if (segment_len == 1 && cursor[0] == '.') {
            // Skip current directory segment
        } else if (segment_len == 2 && cursor[0] == '.' && cursor[1] == '.') {
            if (depth > 0 && (component_lengths[depth - 1] != 2 ||
                              components[depth - 1][0] != '.' || components[depth - 1][1] != '.')) {
                depth--;
            } else if (!absolute_path) {
                components[depth] = cursor;
                component_lengths[depth] = segment_len;
                depth++;
            }
        } else if (segment_len > 0) {
            if (depth < 256) {
                components[depth] = cursor;
                component_lengths[depth] = segment_len;
                depth++;
            }
        }

        cursor = segment_end;
    }

    char* write = path;
    size_t write_len = 0;
    if (absolute_path) {
        write[write_len++] = '/';
    }

    for (size_t i = 0; i < depth; i++) {
        if ((write_len > 0 && write[write_len - 1] != '/') ||
            (!absolute_path && i > 0)) {
            write[write_len++] = '/';
        }

        for (size_t j = 0; j < component_lengths[i] && write_len + 1 < 1024; j++) {
            write[write_len++] = components[i][j];
        }
    }

    if (write_len == 0) {
        write[write_len++] = '.';
    }
    write[write_len] = '\0';
}

static bool module_cache_key(const char* input_path, char* out_path, size_t out_size) {
    if (!input_path || !out_path || out_size == 0) return false;

    char normalized[1024];
    strncpy(normalized, input_path, sizeof(normalized) - 1);
    normalized[sizeof(normalized) - 1] = '\0';
    path_normalize(normalized);

#ifdef _WIN32
    char absolute_path[1024];
    if (_fullpath(absolute_path, normalized, sizeof(absolute_path)) != nullptr) {
        if (strlen(absolute_path) >= out_size) return false;
        snprintf(out_path, out_size, "%s", absolute_path);
        return true;
    }
#else
    char absolute_path[1024];
    if (realpath(normalized, absolute_path) != nullptr) {
        if (strlen(absolute_path) >= out_size) return false;
        snprintf(out_path, out_size, "%s", absolute_path);
        return true;
    }
#endif

    if (strlen(normalized) >= out_size) return false;
    snprintf(out_path, out_size, "%s", normalized);
    return true;
}

static bool module_paths_share_cache_key(const char* lhs, const char* rhs) {
    if (!lhs || !rhs) {
        return false;
    }

    char lhs_key[1024];
    char rhs_key[1024];
    if (!module_cache_key(lhs, lhs_key, sizeof(lhs_key)) ||
        !module_cache_key(rhs, rhs_key, sizeof(rhs_key))) {
        return strcmp(lhs, rhs) == 0;
    }

    return strcmp(lhs_key, rhs_key) == 0;
}

// Path resolution is deterministic for a loader lifetime: the resolver
// configuration and search roots are immutable after construction. Cache only
// the resolved path, never module contents, fingerprints, or semantic state.
// This removes repeated package probing and realpath calls while preserving
// all source/cache authentication checks performed by the caller.
struct VJModuleResolutionCache {
    std::shared_ptr<VjPackageResolutionSession> packages =
        std::make_shared<VjPackageResolutionSession>();
    // Source hydration workers can resolve through their shared interface loader.
    // Protect both tables as one canonical identity publication boundary.
    std::mutex mutex;
    std::unordered_map<std::string, std::string> paths;
    // Canonicalize each resolved filesystem path once per loader lifetime.
    // The ordinary path cache is keyed by (import text, importer), but many
    // importers point at the same target and would otherwise repeat realpath.
    std::unordered_map<std::string, std::string> canonical_paths;
};

static std::string module_resolution_cache_key(const char* module_path,
                                               const char* from_path) {
    std::string key = module_path ? module_path : "";
    key.push_back('\0');
    if (from_path) {
        // Module resolution depends on the importing directory, not on the
        // importing filename. Reusing this key prevents every source file in
        // one directory from repeating package-manifest and filesystem
        // probing for the same import text.
        const char* last_slash = strrchr(from_path, '/');
        if (!last_slash) {
            key.append(from_path);
        } else {
            key.append(from_path, static_cast<size_t>(last_slash - from_path + 1));
        }
    }
    return key;
}

static char* module_read_resolved_source(const char* resolved_path, size_t* source_length,
                                         std::string* error = nullptr) {
    if (!resolved_path || !source_length) return nullptr;
    const VJIntrinsicModuleSource* intrinsic =
        vj_intrinsic_module_by_virtual_path(resolved_path);
    if (!intrinsic) return read_file_contents(resolved_path, source_length, error);

    char* source = static_cast<char*>(vj_heap_alloc(intrinsic->source_length + 1));
    if (!source) return nullptr;
    memcpy(source, intrinsic->source, intrinsic->source_length);
    source[intrinsic->source_length] = '\0';
    *source_length = intrinsic->source_length;
    return source;
}

bool module_loader_resolution_inputs(const VJModuleLoader* loader, VjResolutionInputs& output) {
    if (!loader || !loader->resolution_cache) return false;
    auto* cache = static_cast<VJModuleResolutionCache*>(loader->resolution_cache);
    if (!cache->packages) return false;
    output = cache->packages->snapshot_inputs();
    return true;
}

int module_loader_nearest_manifest(const VJModuleLoader* loader,
    const char* canonical_source, std::string& root,
    std::shared_ptr<const VjPackageManifest>& manifest) {
    if (!loader || !loader->resolution_cache) return -1;
    auto* cache = static_cast<VJModuleResolutionCache*>(loader->resolution_cache);
    if (!cache->packages) return -1;
    return cache->packages->nearest_manifest(canonical_source, root, manifest);
}

static bool module_loader_resolve_cache_key(const VJModuleLoader* loader, const char* module_path,
                                            const char* from_path, char* canonical_path,
                                            size_t canonical_path_size) {
    if (!loader || !module_path || !canonical_path || canonical_path_size == 0) {
        return false;
    }

    auto* resolution_cache = static_cast<VJModuleResolutionCache*>(loader->resolution_cache);
    std::unique_lock<std::mutex> resolution_lock;
    if (resolution_cache) resolution_lock = std::unique_lock<std::mutex>(resolution_cache->mutex);
    const std::string resolution_key = module_resolution_cache_key(module_path, from_path);
    if (resolution_cache) {
        const auto cached = resolution_cache->paths.find(resolution_key);
        if (cached != resolution_cache->paths.end()) {
            if (cached->second.size() >= canonical_path_size) return false;
            snprintf(canonical_path, canonical_path_size, "%s", cached->second.c_str());
            return true;
        }
    }

    if (const VJIntrinsicModuleSource* intrinsic =
            vj_intrinsic_module_by_import_path(module_path)) {
        if (strlen(intrinsic->virtual_path) >= canonical_path_size) return false;
        snprintf(canonical_path, canonical_path_size, "%s", intrinsic->virtual_path);
        if (resolution_cache) {
            resolution_cache->paths.emplace(resolution_key, intrinsic->virtual_path);
            resolution_cache->canonical_paths.emplace(intrinsic->virtual_path,
                                                       intrinsic->virtual_path);
        }
        return true;
    }

    // Qualified runtime lookups normally pass the exact absolute path stored
    // in the authenticated module cache and have no import-relative origin.
    // Preserve the canonical identity directly in that case; falling through
    // to module resolution would invoke package probing and realpath for every
    // dynamic function/member lookup during lazy startup.
    if (!from_path && module_path[0] == '/' && loader->cache &&
        module_cache_get(loader->cache, module_path)) {
        if (strlen(module_path) >= canonical_path_size) return false;
        snprintf(canonical_path, canonical_path_size, "%s", module_path);
        if (resolution_cache) {
            resolution_cache->paths.emplace(resolution_key, module_path);
        }
        return true;
    }

    char resolved_path[1024];
    if (!module_resolve_path(&loader->config, module_path, from_path, resolved_path,
                             sizeof(resolved_path),
                             resolution_cache ? resolution_cache->packages.get() : nullptr)) {
        // Policy failure is terminal. A filesystem spelling or a remembered
        // canonical path cannot confer import authority after rejection.
        return false;
    }

    if (resolution_cache) {
        auto canonical = resolution_cache->canonical_paths.find(resolved_path);
        if (canonical != resolution_cache->canonical_paths.end()) {
            if (canonical->second.size() >= canonical_path_size) return false;
            snprintf(canonical_path, canonical_path_size, "%s",
                     canonical->second.c_str());
            resolution_cache->paths.emplace(resolution_key, canonical->second);
            return true;
        }
    }

    if (!module_cache_key(resolved_path, canonical_path, canonical_path_size)) {
        return false;
    }
    if (resolution_cache) {
        resolution_cache->canonical_paths.emplace(resolved_path, canonical_path);
        resolution_cache->paths.emplace(resolution_key, canonical_path);
    }
    return true;
}

bool module_loader_paths_share_cache_key(VJModuleLoader* loader, const char* lhs,
                                         const char* rhs) {
    if (!lhs || !rhs) {
        return false;
    }
    if (strcmp(lhs, rhs) == 0) {
        return true;
    }

    auto* resolution_cache = loader
        ? static_cast<VJModuleResolutionCache*>(loader->resolution_cache) : nullptr;
    if (resolution_cache) {
        std::lock_guard<std::mutex> lock(resolution_cache->mutex);
        const auto left = resolution_cache->canonical_paths.find(lhs);
        const auto right = resolution_cache->canonical_paths.find(rhs);
        if (left != resolution_cache->canonical_paths.end() &&
            right != resolution_cache->canonical_paths.end()) {
            return left->second == right->second;
        }
    }

    char lhs_key[1024];
    char rhs_key[1024];
    if (loader &&
        module_loader_resolve_cache_key(loader, lhs, nullptr, lhs_key, sizeof(lhs_key)) &&
        module_loader_resolve_cache_key(loader, rhs, nullptr, rhs_key, sizeof(rhs_key))) {
        return strcmp(lhs_key, rhs_key) == 0;
    }

    // Preserve alias detection for malformed or non-resolvable filesystem
    // spellings. The normal module-load path above uses the loader-lifetime
    // canonical identity cache instead of repeating realpath for each import.
    if (!module_cache_key(lhs, lhs_key, sizeof(lhs_key)) ||
        !module_cache_key(rhs, rhs_key, sizeof(rhs_key))) {
        return strcmp(lhs, rhs) == 0;
    }
    return strcmp(lhs_key, rhs_key) == 0;
}

static const char* module_store_error_message(VJModule* module, const char* message) {
    if (!module) return message;

    module->status = MODULE_STATUS_ERROR;
    if (!message || message[0] == '\0') {
        module->error_message = "Semantic error";
        return module->error_message;
    }

    const char* duplicated = string_dup(module->arena, message, strlen(message));
    module->error_message = duplicated ? duplicated : message;
    return module->error_message;
}

static void module_mark_loading(VJModule* module) {
    if (!module) {
        return;
    }
    module->status = MODULE_STATUS_LOADING;
    module->error_message = nullptr;
    module->semantic_diagnostics = nullptr;
}

static void module_capture_semantic_diagnostics(VJModule* module, SemanticAnalyzer* analyzer) {
    if (!module || !analyzer || !module->arena) {
        return;
    }

    module->semantic_diagnostics = nullptr;
    VJModuleDiagnostic* tail = nullptr;
    for (const SemanticError* err = semantic_first_error(analyzer); err; err = err->next) {
        if (err->severity != SEMANTIC_SEVERITY_ERROR &&
            (err->severity != SEMANTIC_SEVERITY_WARNING || !analyzer->config.warnings_as_errors)) {
            continue;
        }
        VJModuleDiagnostic* diag = static_cast<VJModuleDiagnostic*>(
            arena_alloc(module->arena, sizeof(VJModuleDiagnostic)));
        if (!diag) {
            continue;
        }
        memset(diag, 0, sizeof(*diag));
        const char* path = err->file_path;
        if (!path || path[0] == '\0') {
            path = module->resolved_path;
        }
        if (path) {
            diag->file_path = string_dup(module->arena, path, strlen(path));
        }
        diag->line = err->line;
        diag->column = err->column;
        if (err->message) {
            diag->message = string_dup(module->arena, err->message, strlen(err->message));
        }
        if (!diag->message) {
            diag->message = "Semantic error";
        }
        if (tail) {
            tail->next = diag;
        } else {
            module->semantic_diagnostics = diag;
        }
        tail = diag;
    }
}

static void module_loader_clear_error(VJModuleLoader* loader) {
    if (!loader) {
        return;
    }
    loader->last_error = nullptr;
}

static bool module_loader_debug_enabled(void) {
    const char* env = vj_platform_getenv("VJ_DEBUG_MODULE_LOADS");
    return (env != nullptr) && env[0] != '\0' && strcmp(env, "0") != 0;
}

static void module_loader_debug_log(const VJModuleLoader* loader, const char* phase,
                                    const char* module_path, const char* from_path,
                                    const VJModule* module) {
    if (!module_loader_debug_enabled()) {
        return;
    }

    FILE* log = fopen("/tmp/vj-module-load.log", "a");
    if (!log) {
        return;
    }

    const size_t depth = loader ? loader->loading_stack_size : 0;
    fprintf(log, "[module-load depth=%zu] %s path=%s", depth, phase,
            module_path ? module_path : "<null>");
    if (from_path && from_path[0] != '\0') {
        fprintf(log, " from=%s", from_path);
    }
    if (module) {
        fprintf(log, " status=%d phase=%d", (int)module->status, (int)module->compile_phase);
        if (module->resolved_path && module->resolved_path[0] != '\0') {
            fprintf(log, " resolved=%s", module->resolved_path);
        }
    }
    fprintf(log, "\n");
    fclose(log);
}

static void module_loader_clear_cli_entry_identity(VJModuleLoader* loader) {
    if (!loader) {
        return;
    }

    loader->cli_entry_path = nullptr;
    loader->cli_entry_ast = nullptr;
    loader->cli_entry_symbol_table = nullptr;
}

static void module_loader_invalidate_cli_entry_for_module(VJModuleLoader* loader,
                                                          const VJModule* module) {
    if (!loader || !module || !module->resolved_path || !loader->cli_entry_path) {
        return;
    }

    if (!module_paths_share_cache_key(loader->cli_entry_path, module->resolved_path)) {
        return;
    }

    if (loader->cli_entry_ast == module->ast &&
        loader->cli_entry_symbol_table == module->semantic_symbol_table) {
        return;
    }

    module_loader_clear_cli_entry_identity(loader);
}

static const VJCanonicalModulePhaseInfo kCanonicalModulePhaseTable[] = { // NOLINT(readability-identifier-naming): internal canonical phase table
    {MODULE_CANONICAL_PHASE_LOADER_PARSE, "loader.parse", "src/module/module.cpp"},
    {MODULE_CANONICAL_PHASE_LOADER_SEMANTIC_BIND, "loader.semantic_bind",
     "src/module/module.cpp"},
    {MODULE_CANONICAL_PHASE_LOADER_FINALIZE, "loader.finalize", "src/module/module.cpp"},
    {MODULE_CANONICAL_PHASE_IR_GLOBALS, "ir.globals", "src/ir/ir_builder.cpp"},
    {MODULE_CANONICAL_PHASE_IR_LOCAL_HELPERS, "ir.local_helpers", "src/ir/ir_builder.cpp"},
    {MODULE_CANONICAL_PHASE_IR_EXPORTED_FUNCTIONS, "ir.exported_functions",
     "src/ir/ir_builder.cpp"},
    {MODULE_CANONICAL_PHASE_IR_ENTRY_POINTS, "ir.entry_points", "src/ir/ir_builder.cpp"},
};

static const VJPublicModuleCompilePhaseInfo kPublicModuleCompilePhaseTable[] = { // NOLINT(readability-identifier-naming): internal public phase table
    {MODULE_PUBLIC_COMPILE_PHASE_PARSE,
     "parse",
     "loader.parse",
     "src/module/module.cpp"},
    {MODULE_PUBLIC_COMPILE_PHASE_SEMANTIC_BIND,
     "semantic_bind",
     "loader.semantic_bind",
     "src/module/module.cpp"},
    {MODULE_PUBLIC_COMPILE_PHASE_GLOBALS,
     "globals",
     "ir.globals",
     "src/ir/ir_builder.cpp"},
    {MODULE_PUBLIC_COMPILE_PHASE_LOCAL_HELPER_IR,
     "local_helper_ir",
     "ir.local_helpers",
     "src/ir/ir_builder.cpp"},
    {MODULE_PUBLIC_COMPILE_PHASE_EXPORTED_FUNCTION_IR,
     "exported_function_ir",
     "ir.exported_functions",
     "src/ir/ir_builder.cpp"},
    {MODULE_PUBLIC_COMPILE_PHASE_FINALIZE,
     "finalize",
     "loader.finalize | ir.entry_points | ir.runtime_init",
     "src/module/module.cpp | src/ir/ir_builder.cpp"},
};

static const VJModuleOwnershipStateInfo kModuleOwnershipStateTable[] = { // NOLINT(readability-identifier-naming): internal ownership table
    {MODULE_OWNERSHIP_STATE_LOADING,
     "loading",
     "parse_bound | error",
     "No semantic or IR reuse is legal while the loader still owns an in-flight build."},
    {MODULE_OWNERSHIP_STATE_PARSE_BOUND,
     "parse_bound",
     "semantic_bound | error",
     "Parsed-only cache entries fail closed for later semantic and IR reuse."},
    {MODULE_OWNERSHIP_STATE_SEMANTIC_BOUND,
     "semantic_bound",
     "finalized.semantic_ready | finalized.ir_ready | error",
     "Semantic-bound cache entries remain reclaimable and fail closed for later semantic and IR reuse until finalize completes."},
    {MODULE_OWNERSHIP_STATE_FINALIZED_SEMANTIC_READY,
     "finalized.semantic_ready",
     "finalized.ir_ready | error",
     "Later semantic reuse is legal, but IR/module collection still fails closed until the IR-visible symbol table exists."},
    {MODULE_OWNERSHIP_STATE_FINALIZED_IR_READY,
     "finalized.ir_ready",
     "error",
     "This is the only state that may feed later IR/module collection through the loader-owned reuse accessors."},
    {MODULE_OWNERSHIP_STATE_ERROR,
     "error",
     "loading | parse_bound",
     "Errored cache entries expose only loader-owned error evidence; semantic and IR reuse remain closed until the canonical source lane rebuilds the owner."},
};

static const VJModuleAccessorPolicyInfo kModuleAccessorPolicyTable[] = { // NOLINT(readability-identifier-naming): internal accessor table
    {MODULE_ACCESSOR_POLICY_READY_MODULE_DISCOVERY,
     "loader.ready_module_discovery",
     "module_loader_get_ready_module(...)",
     "finalized.ir_ready",
     "module_loader_get_cached(...)->status/compile_phase"},
    {MODULE_ACCESSOR_POLICY_CACHED_DIAGNOSTICS,
     "loader.diagnostics_and_recovery",
     "module_loader_get_cached(...)",
     "any cached owner; never semantic/IR reuse",
     "module->status / module->compile_phase / module->error_message"},
    {MODULE_ACCESSOR_POLICY_SEMANTIC_SYMBOL_REUSE,
     "semantic_and_ir.imported_symbol_lookup",
     "module_get_semantic_symbols_for_reuse(...)",
     "finalized.semantic_ready | finalized.ir_ready",
     "module->semantic_symbol_table"},
    {MODULE_ACCESSOR_POLICY_IR_AST_REUSE,
     "ir.imported_module_ast",
     "module_get_ast_for_reuse(...)",
     "finalized.ir_ready",
     "module->ast"},
    {MODULE_ACCESSOR_POLICY_IR_SYMBOL_REUSE,
     "ir.imported_module_symbols",
     "module_get_ir_symbol_table_for_reuse(...)",
     "finalized.ir_ready",
     "module->symbol_table"},
    {MODULE_ACCESSOR_POLICY_ERROR_REPORTING,
     "loader.error_reporting",
     "module_get_loader_owned_error(...)",
     "error",
     "module->error_message"},
};

const VJCanonicalModulePhaseInfo* module_get_canonical_phase_table(size_t* count) {
    if (count) {
        *count = sizeof(kCanonicalModulePhaseTable) / sizeof(kCanonicalModulePhaseTable[0]);
    }
    return kCanonicalModulePhaseTable;
}

const VJCanonicalModulePhaseInfo* module_get_canonical_phase_info(VJCanonicalModulePhase phase) {
    size_t count = 0;
    const VJCanonicalModulePhaseInfo* table = module_get_canonical_phase_table(&count);
    size_t const index = static_cast<size_t>(phase);
    if (!table || index >= count) {
        return nullptr;
    }
    return &table[index];
}

const VJPublicModuleCompilePhaseInfo* module_get_public_compile_phase_table(size_t* count) {
    if (count) {
        *count =
            sizeof(kPublicModuleCompilePhaseTable) / sizeof(kPublicModuleCompilePhaseTable[0]);
    }
    return kPublicModuleCompilePhaseTable;
}

const VJPublicModuleCompilePhaseInfo* module_get_public_compile_phase_info(
    VJPublicModuleCompilePhase phase) {
    size_t count = 0;
    const VJPublicModuleCompilePhaseInfo* table = module_get_public_compile_phase_table(&count);
    size_t const index = static_cast<size_t>(phase);
    if (!table || index >= count) {
        return nullptr;
    }
    return &table[index];
}

const VJModuleOwnershipStateInfo* module_get_ownership_state_table(size_t* count) {
    if (count) {
        *count = sizeof(kModuleOwnershipStateTable) / sizeof(kModuleOwnershipStateTable[0]);
    }
    return kModuleOwnershipStateTable;
}

const VJModuleAccessorPolicyInfo* module_get_accessor_policy_table(size_t* count) {
    if (count) {
        *count = sizeof(kModuleAccessorPolicyTable) / sizeof(kModuleAccessorPolicyTable[0]);
    }
    return kModuleAccessorPolicyTable;
}

const VJModuleAccessorPolicyInfo* module_get_accessor_policy_info(
    VJModuleAccessorPolicy policy) {
    size_t count = 0;
    const VJModuleAccessorPolicyInfo* table = module_get_accessor_policy_table(&count);
    size_t const index = static_cast<size_t>(policy);
    if (!table || index >= count) {
        return nullptr;
    }
    return &table[index];
}

const VJModuleOwnershipStateInfo* module_get_ownership_state_info(VJModuleOwnershipState state) {
    size_t count = 0;
    const VJModuleOwnershipStateInfo* table = module_get_ownership_state_table(&count);
    size_t const index = static_cast<size_t>(state);
    if (!table || index >= count) {
        return nullptr;
    }
    return &table[index];
}

VJCanonicalModulePhase module_loader_phase_to_canonical(VJModuleCompilePhase phase) {
    switch (phase) {
        case MODULE_COMPILE_PHASE_PARSED:
            return MODULE_CANONICAL_PHASE_LOADER_PARSE;
        case MODULE_COMPILE_PHASE_SEMANTIC_BOUND:
            return MODULE_CANONICAL_PHASE_LOADER_SEMANTIC_BIND;
        case MODULE_COMPILE_PHASE_FINALIZED:
            return MODULE_CANONICAL_PHASE_LOADER_FINALIZE;
        case MODULE_COMPILE_PHASE_NONE:
        default:
            return MODULE_CANONICAL_PHASE_LOADER_PARSE;
    }
}

VJPublicModuleCompilePhase module_canonical_phase_to_public(VJCanonicalModulePhase phase) {
    switch (phase) {
        case MODULE_CANONICAL_PHASE_LOADER_PARSE:
            return MODULE_PUBLIC_COMPILE_PHASE_PARSE;
        case MODULE_CANONICAL_PHASE_LOADER_SEMANTIC_BIND:
            return MODULE_PUBLIC_COMPILE_PHASE_SEMANTIC_BIND;
        case MODULE_CANONICAL_PHASE_IR_GLOBALS:
            return MODULE_PUBLIC_COMPILE_PHASE_GLOBALS;
        case MODULE_CANONICAL_PHASE_IR_LOCAL_HELPERS:
            return MODULE_PUBLIC_COMPILE_PHASE_LOCAL_HELPER_IR;
        case MODULE_CANONICAL_PHASE_IR_EXPORTED_FUNCTIONS:
            return MODULE_PUBLIC_COMPILE_PHASE_EXPORTED_FUNCTION_IR;
        case MODULE_CANONICAL_PHASE_LOADER_FINALIZE:
        case MODULE_CANONICAL_PHASE_IR_ENTRY_POINTS:
        default:
            return MODULE_PUBLIC_COMPILE_PHASE_FINALIZE;
    }
}

bool module_canonical_phase_is_ordered(VJCanonicalModulePhase current_phase,
                                       VJCanonicalModulePhase next_phase) {
    return static_cast<size_t>(next_phase) >= static_cast<size_t>(current_phase);
}

static bool module_advance_compile_phase(VJModule* module, VJModuleCompilePhase next_phase) {
    if (!module) {
        return false;
    }

    if (module->compile_phase != MODULE_COMPILE_PHASE_NONE &&
        !module_canonical_phase_is_ordered(module_loader_phase_to_canonical(module->compile_phase),
                                           module_loader_phase_to_canonical(next_phase))) {
        return false;
    }

    module->compile_phase = next_phase;
    return true;
}

static bool module_ensure_symbol_table(VJModule* module) {
    if (!module) {
        return false;
    }

    if (module->symbol_table) {
        return true;
    }

    module->symbol_table = hashtable_create(64);
    return module->symbol_table != nullptr;
}

static bool module_mark_parsed(VJModule* module, ASTProgram* ast) {
    if (!module || !ast) {
        return false;
    }

    module->ast = ast;
    return module_advance_compile_phase(module, MODULE_COMPILE_PHASE_PARSED);
}

static bool module_mark_semantic_bound(VJModule* module, SymbolTable* semantic_symbol_table) {
    if (!module || !semantic_symbol_table) {
        return false;
    }

    module->semantic_symbol_table = semantic_symbol_table;
    return module_advance_compile_phase(module, MODULE_COMPILE_PHASE_SEMANTIC_BOUND);
}

static const char* module_transition_to_error(VJModule* module, const char* message) {
    return module_store_error_message(module, message);
}

static bool module_resolve_reexports(VJModule* module, Arena* arena);
static bool module_finalize_loaded_state(VJModule* module, Arena* arena);

static bool module_prepare_cli_entry_for_ready_state(VJModuleLoader* loader, VJModule* module,
                                                     Arena* arena,
                                                     ASTProgram* ast,
                                                     SymbolTable* semantic_symbol_table,
                                                     const char** error_message) {
    (void)loader;
    if (error_message) {
        *error_message = nullptr;
    }

    if (!module || !arena || !ast || !semantic_symbol_table) {
        if (error_message) {
            *error_message = "Invalid CLI module registration state";
        }
        return false;
    }

    module_mark_loading(module);
    if (!module_mark_parsed(module, ast)) {
        if (error_message) {
            *error_message = "CLI module could not enter parse-bound state";
        }
        return false;
    }

    if (!module_mark_semantic_bound(module, semantic_symbol_table)) {
        if (error_message) {
            *error_message = "CLI module could not enter semantic-bound state";
        }
        return false;
    }

    if (!module_finalize_loaded_state(module, arena)) {
        if (error_message && !*error_message) {
            *error_message = module->error_message ? module->error_message
                                                   : "CLI module export finalization failed";
        }
        return false;
    }
    if (!module_is_ready_for_ir_reuse(module)) {
        if (error_message) {
            *error_message = "CLI module did not reach finalized loader state";
        }
        return false;
    }

    return true;
}

static void module_copy_exports_from_ast(VJModule* module, Arena* arena) {
    if (!module || !arena || !module->ast || module->exports || module->ast->export_count == 0) {
        return;
    }

    module->exports = static_cast<decltype(module->exports)>(
        arena_alloc(arena, module->ast->export_count * sizeof(VJExportDecl)));
    if (!module->exports) {
        return;
    }

    for (size_t i = 0; i < module->ast->export_count; i++) {
        module->exports[i] = *module->ast->exports[i];
    }
    module->export_count = module->ast->export_count;
}

static bool module_finalize_loaded_state(VJModule* module, Arena* arena) {
    if (!module || !arena || !module->ast || !module->semantic_symbol_table) {
        return false;
    }

    if (module->compile_phase < MODULE_COMPILE_PHASE_SEMANTIC_BOUND) {
        return false;
    }

    if (module->semantic_analyzer &&
        module->semantic_analyzer->checked_export_program == module->ast) {
        auto* surface = module->semantic_analyzer->checked_export_surface;
        if (surface) {
            if (!surface->symbol_table) {
                if (module->compile_phase >= MODULE_COMPILE_PHASE_FINALIZED &&
                    module->status == MODULE_STATUS_LOADED) return true;
                module_transition_to_error(module, "Checked export table was already transferred");
                return false;
            }
            if (module->symbol_table) hashtable_destroy(module->symbol_table);
            module->symbol_table = surface->symbol_table;
            module->symbols = surface->symbols;
            module->symbol_count = surface->symbol_count;
            module->exports = surface->exports;
            module->export_count = surface->export_count;
            surface->symbol_table = nullptr;
        }
        module_advance_compile_phase(module, MODULE_COMPILE_PHASE_FINALIZED);
        module->status = MODULE_STATUS_LOADED;
        module->error_message = nullptr;
        return true;
    }

    if (!module_ensure_symbol_table(module)) {
        return false;
    }

    module_copy_exports_from_ast(module, arena);
    if (module->symbol_count == 0) {
        if (!module_build_symbol_table(module, arena)) {
            module_transition_to_error(module,
                                       "Named export references a missing local declaration");
            return false;
        }
    }
    if (!module_resolve_reexports(module, arena)) {
        return false;
    }
    module_advance_compile_phase(module, MODULE_COMPILE_PHASE_FINALIZED);
    module->status = MODULE_STATUS_LOADED;
    module->error_message = nullptr;
    return true;
}

static void module_reset_cached_build_state(VJModule* module) {
    if (!module) {
        return;
    }

    module->status = MODULE_STATUS_UNLOADED;
    module->compile_phase = MODULE_COMPILE_PHASE_NONE;
    module->source = nullptr;
    module->source_length = 0;
    module->checked_context_identity = nullptr;
    module->checked_manifest_identity = nullptr;
    module->checked_manifest_digest = nullptr;
    module->checked_source_digest = nullptr;
    module->ast = nullptr;
    module->imports = nullptr;
    module->import_count = 0;
    module->semantic_symbol_table = nullptr;
    module->semantic_signatures_validated = false;
    module->exports = nullptr;
    module->export_count = 0;
    module->symbols = nullptr;
    module->symbol_count = 0;
    module->dependencies = nullptr;
    module->dependency_count = 0;
    module->error_message = nullptr;
    if (module->symbol_table) {
        hashtable_clear(module->symbol_table);
    }
}

VJModuleOwnershipState module_get_ownership_state(const VJModule* module) {
    if (!module) {
        return MODULE_OWNERSHIP_STATE_ERROR;
    }

    if (module->status == MODULE_STATUS_ERROR) {
        return MODULE_OWNERSHIP_STATE_ERROR;
    }

    if (module->status == MODULE_STATUS_LOADING) {
        return MODULE_OWNERSHIP_STATE_LOADING;
    }

    if (module->status != MODULE_STATUS_LOADED) {
        return MODULE_OWNERSHIP_STATE_ERROR;
    }

    switch (module->compile_phase) {
        case MODULE_COMPILE_PHASE_PARSED:
            return MODULE_OWNERSHIP_STATE_PARSE_BOUND;
        case MODULE_COMPILE_PHASE_SEMANTIC_BOUND:
            return MODULE_OWNERSHIP_STATE_SEMANTIC_BOUND;
        case MODULE_COMPILE_PHASE_FINALIZED:
            return module->semantic_interface_only || !module->symbol_table
                       ? MODULE_OWNERSHIP_STATE_FINALIZED_SEMANTIC_READY
                       : MODULE_OWNERSHIP_STATE_FINALIZED_IR_READY;
        case MODULE_COMPILE_PHASE_NONE:
        default:
            return MODULE_OWNERSHIP_STATE_ERROR;
    }
}

bool module_is_ready_for_semantic_reuse(const VJModule* module) {
    const VJModuleOwnershipState state = module_get_ownership_state(module);
    return state == MODULE_OWNERSHIP_STATE_FINALIZED_SEMANTIC_READY ||
           state == MODULE_OWNERSHIP_STATE_FINALIZED_IR_READY;
}

bool module_is_body_complete_owner(const VJModule* module) noexcept {
    if (!module || module->status != MODULE_STATUS_LOADED ||
        module->compile_phase != MODULE_COMPILE_PHASE_FINALIZED ||
        module->semantic_interface_only || module->function_bodies_deferred ||
        !module->ast || !module->semantic_analyzer ||
        module->semantic_analyzer->config.defer_function_bodies) {
        return false;
    }
    const auto* analyzer = module->semantic_analyzer;
    return analyzer->analysis_complete && !analyzer->has_errors &&
           analyzer->current_program == module->ast &&
           analyzer->checked_module_program == module->ast &&
           analyzer->checked_export_program == module->ast &&
           analyzer->symbol_table == module->semantic_symbol_table &&
           analyzer->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status == PASS_STATUS_COMPLETED &&
           analyzer->pass_results[SEMANTIC_PASS_VALIDATION].status == PASS_STATUS_COMPLETED;
}

bool module_is_authenticated_executable_owner(const VJModule* module) noexcept {
    return module && module->status == MODULE_STATUS_LOADED &&
        module->semantic_interface_only && module->semantic_pack_owner_path &&
        (module->semantic_pack_ownership == VJSemanticPackOwnership::INSTALLED_AGGREGATE ||
         module->semantic_pack_ownership == VJSemanticPackOwnership::MODULE_BYTECODE_ARTIFACT);
}

void* module_get_semantic_symbols_for_reuse(const VJModule* module) {
    return module_is_ready_for_semantic_reuse(module) ? module->semantic_symbol_table : nullptr;
}

SymbolTable* module_get_semantic_symbols_for_reuse_typed(const VJModule* module) {
    return static_cast<SymbolTable*>(module_get_semantic_symbols_for_reuse(module));
}

const char* module_get_loader_owned_error(const VJModule* module) {
    if (!module || module->status != MODULE_STATUS_ERROR || !module->error_message ||
        module->error_message[0] == '\0') {
        return nullptr;
    }

    return module->error_message;
}

bool module_is_ready_for_ir_reuse(const VJModule* module) {
    return module_get_ownership_state(module) == MODULE_OWNERSHIP_STATE_FINALIZED_IR_READY;
}

ASTProgram* module_get_ast_for_reuse(const VJModule* module) {
    return module_is_ready_for_ir_reuse(module) ? (ASTProgram*)module->ast : nullptr;
}

void* module_get_ir_symbol_table_for_reuse(const VJModule* module) {
    return module_is_ready_for_ir_reuse(module) ? module->symbol_table : nullptr;
}

static void path_join(char* dest, size_t dest_size, const char* base, const char* rel) {
    size_t base_len;
    struct stat base_stat;
    bool const base_is_directory = stat(base, &base_stat) == 0 && S_ISDIR(base_stat.st_mode);

    // If base ends with a file, get its directory
    const char* last_slash = strrchr(base, '/');
    if (!last_slash) last_slash = strrchr(base, '\\');

    if (base_is_directory) {
        base_len = strlen(base);
    } else if (last_slash) {
        base_len = last_slash - base;
    } else {
        // No directory component — base is a bare filename like "main.vj".
        // Use the relative path as-is (current directory).
        if (strlen(rel) >= dest_size) { dest[0] = '\0'; return; }
        memcpy(dest, rel, strlen(rel) + 1);
        path_normalize(dest);
        return;
    }

    if (base_len + 1 + strlen(rel) >= dest_size) {
        // Path too long
        dest[0] = '\0';
        return;
    }

    memcpy(dest, base, base_len);
    dest[base_len] = '/';
    memcpy(dest + base_len + 1, rel, strlen(rel) + 1);

    path_normalize(dest);
}


static void module_name_from_path(const char* path, const char** out_name, size_t* out_name_len) {
    if (!out_name || !out_name_len) {
        return;
    }

    const char* name = path ? strrchr(path, '/') : nullptr;
    name = name ? name + 1 : path;
    if (!name) {
        *out_name = "";
        *out_name_len = 0;
        return;
    }

    size_t name_len = strlen(name);
    if (name_len > 3 && strcmp(name + name_len - 3, ".vj") == 0) {
        name_len -= 3;
    }

    *out_name = name;
    *out_name_len = name_len;
}

// ============================================================================
// Module Creation
// ============================================================================

VJModule* module_create(Arena* arena, const char* name, size_t name_len,
                        const char* path, size_t path_len) {
    VJModule* module = static_cast<VJModule*>(arena_alloc(arena, sizeof(VJModule)));
    if (!module) return nullptr;

    memset(module, 0, sizeof(VJModule));

    module->name = string_dup(arena, name, name_len);
    module->name_length = name_len;
    module->path = string_dup(arena, path, path_len);
    module->path_length = path_len;
    module->status = MODULE_STATUS_UNLOADED;
    module->compile_phase = MODULE_COMPILE_PHASE_NONE;
    module->arena = arena;

    // Initialize symbol table
    module->symbol_table = hashtable_create(64);

    return module;
}

void module_free(VJModule* module) {
    if (!module) return;

    if (module->symbol_table) {
        hashtable_destroy(module->symbol_table);
        module->symbol_table = nullptr;
    }

    // Arena will handle other allocations
}

// ============================================================================
// Import/Export Helpers
// ============================================================================

VJImportSpecifier* import_specifier_create(Arena* arena, const char* name, size_t name_len,
                                           const char* alias, size_t alias_len) {
    VJImportSpecifier* spec = static_cast<VJImportSpecifier*>(arena_alloc(arena, sizeof(VJImportSpecifier)));
    if (!spec) return nullptr;

    spec->name = string_dup(arena, name, name_len);
    spec->name_length = name_len;
    spec->alias = alias ? string_dup(arena, alias, alias_len) : nullptr;
    spec->alias_length = alias_len;

    return spec;
}

VJImportDecl* import_decl_create(Arena* arena, VJImportKind kind,
                                  const char* module_path, size_t module_path_len,
                                  Location loc) {
    VJImportDecl* decl = static_cast<VJImportDecl*>(arena_alloc(arena, sizeof(VJImportDecl)));
    if (!decl) return nullptr;

    memset(decl, 0, sizeof(VJImportDecl));
    decl->kind = kind;
    decl->module_path = string_dup(arena, module_path, module_path_len);
    decl->module_path_length = module_path_len;
    decl->location = loc;

    return decl;
}

VJExportSpecifier* export_specifier_create(Arena* arena, const char* name, size_t name_len,
                                           const char* alias, size_t alias_len) {
    VJExportSpecifier* spec = static_cast<VJExportSpecifier*>(arena_alloc(arena, sizeof(VJExportSpecifier)));
    if (!spec) return nullptr;

    spec->name = string_dup(arena, name, name_len);
    spec->name_length = name_len;
    spec->alias = alias ? string_dup(arena, alias, alias_len) : nullptr;
    spec->alias_length = alias_len;

    return spec;
}

VJExportDecl* export_decl_named_create(Arena* arena, VJExportSpecifier* specs,
                                        size_t spec_count, Location loc) {
    VJExportDecl* decl = static_cast<VJExportDecl*>(arena_alloc(arena, sizeof(VJExportDecl)));
    if (!decl) return nullptr;

    memset(decl, 0, sizeof(VJExportDecl));
    decl->kind = EXPORT_NAMED;
    decl->as.named.specifiers = specs;
    decl->as.named.specifier_count = spec_count;
    decl->as.named.from_module = nullptr;
    decl->as.named.from_module_length = 0;
    decl->location = loc;

    return decl;
}

VJExportDecl* export_decl_declaration_create(Arena* arena, ASTDecl* decl_node, Location loc) {
    VJExportDecl* decl = static_cast<VJExportDecl*>(arena_alloc(arena, sizeof(VJExportDecl)));
    if (!decl) return nullptr;

    memset(decl, 0, sizeof(VJExportDecl));
    decl->kind = EXPORT_DECLARATION;
    decl->as.decl.declaration = decl_node;
    decl->location = loc;

    return decl;
}

VJExportDecl* export_decl_reexport_create(Arena* arena, const char* from_module,
                                          size_t from_module_len, const char* alias,
                                          size_t alias_len, Location loc) {
    VJExportDecl* decl = static_cast<VJExportDecl*>(arena_alloc(arena, sizeof(VJExportDecl)));
    if (!decl) return nullptr;

    memset(decl, 0, sizeof(VJExportDecl));
    decl->kind = alias ? EXPORT_ALL_AS : EXPORT_ALL;
    decl->as.reexport.from_module = string_dup(arena, from_module, from_module_len);
    decl->as.reexport.from_module_length = from_module_len;
    if (alias) {
        decl->as.reexport.alias = string_dup(arena, alias, alias_len);
        decl->as.reexport.alias_length = alias_len;
    }
    decl->location = loc;

    return decl;
}

// ============================================================================
// Module Import/Export Management
// ============================================================================

void module_add_import(VJModule* module, VJImportDecl* import, Arena* arena) {
    if (!module || !import) return;

    size_t const new_count = module->import_count + 1;
    VJImportDecl* new_imports = static_cast<VJImportDecl*>(arena_alloc(arena, new_count * sizeof(VJImportDecl)));

    if (module->imports && module->import_count > 0) {
        memcpy(new_imports, module->imports, module->import_count * sizeof(VJImportDecl));
    }

    new_imports[module->import_count] = *import;
    module->imports = new_imports;
    module->import_count = new_count;
}

void module_add_export(VJModule* module, VJExportDecl* export_decl, Arena* arena) {
    if (!module || !export_decl) return;

    size_t const new_count = module->export_count + 1;
    VJExportDecl* new_exports = static_cast<VJExportDecl*>(arena_alloc(arena, new_count * sizeof(VJExportDecl)));

    if (module->exports && module->export_count > 0) {
        memcpy(new_exports, module->exports, module->export_count * sizeof(VJExportDecl));
    }

    new_exports[module->export_count] = *export_decl;
    module->exports = new_exports;
    module->export_count = new_count;
}

VJModuleSymbol* module_get_symbol(VJModule* module, const char* name, size_t name_len) {
    if (!module || !module->symbol_table || !name) return nullptr;

    // Create null-terminated key
    char key[256];
    if (name_len >= sizeof(key)) return nullptr;
    memcpy(key, name, name_len);
    key[name_len] = '\0';

    auto* symbol = static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, key));
    return symbol;
}

struct ModuleSymbolSyncContext {
    VJModule* module;
    VJModuleSymbol* symbols;
    size_t index;
    bool initialize_origin;
    bool valid;
    const std::unordered_set<const ASTDecl*>* exported_declarations;
    const std::unordered_set<std::string_view>* exported_bindings;
};

static void module_foreach_symbol(
    HashTable* table, const std::function<void(const char*, VJModuleSymbol*)>& visitor) {
    if (!table || !visitor) {
        return;
    }
    vj::utils::hashtable_foreach_impl(table, [&visitor](const char* key, void* value) {
        visitor(key, static_cast<VJModuleSymbol*>(value));
    });
}

static void module_sync_symbol(const char* key, VJModuleSymbol* symbol,
                               ModuleSymbolSyncContext* context) {
    if (!context || !context->module || !context->symbols || !key || !symbol) {
        return;
    }

    if (context->initialize_origin) {
        const char* original_name = symbol->name ? symbol->name : key;
        size_t const original_length = symbol->name ? symbol->name_length : strlen(key);
        bool resolved_local_symbol = symbol->declaration != nullptr;
        if (context->module->semantic_symbol_table) {
            char original_key[256];
            if (original_length < sizeof(original_key)) {
                memcpy(original_key, original_name, original_length);
                original_key[original_length] = '\0';
                Symbol* semantic_symbol = symbol_table_lookup(
                    static_cast<SymbolTable*>(context->module->semantic_symbol_table),
                    original_key);
                if (semantic_symbol) {
                    resolved_local_symbol = true;
                    if (!symbol->declaration) {
                        symbol->declaration = semantic_symbol->declaration;
                    }
                    symbol->is_function = semantic_symbol->kind == SYMBOL_FUNCTION;
                    if (symbol->is_function) {
                        symbol->checked_binding = semantic_symbol;
                        for (auto* candidate = semantic_symbol; candidate;
                             candidate = candidate->overload_next) {
                            if (candidate->declaration &&
                                (context->exported_declarations->contains(candidate->declaration) ||
                                 context->exported_bindings->contains(original_key)))
                                candidate->flags |= SYMBOL_FLAG_EXPORTED;
                        }
                    }
                    symbol->is_type = semantic_symbol->kind == SYMBOL_STRUCT ||
                                      semantic_symbol->kind == SYMBOL_ENUM ||
                                      semantic_symbol->kind == SYMBOL_INTERFACE ||
                                      semantic_symbol->kind == SYMBOL_TYPE ||
                                      semantic_symbol->kind == SYMBOL_TYPE_ALIAS;
                    symbol->is_variable = semantic_symbol->kind == SYMBOL_VARIABLE ||
                                          semantic_symbol->kind == SYMBOL_CONSTANT;
                    symbol->compiler_host_identity = semantic_symbol->compiler_host_identity;
                    if (semantic_symbol->definition_owner) {
                        symbol->origin_module_path = semantic_symbol->definition_owner->resolved_path;
                        symbol->origin_module_path_length = semantic_symbol->definition_owner->resolved_path_length;
                    }
                }
            }
        }
        if (!resolved_local_symbol) {
            context->valid = false;
            return;
        }
        symbol->link_name = string_dup(context->module->arena, original_name, original_length);
        if (!symbol->link_name) {
            context->valid = false;
            return;
        }
        symbol->link_name_length = original_length;
        symbol->origin_module_path = context->module->resolved_path;
        symbol->origin_module_path_length = context->module->resolved_path_length;
        symbol->is_module = false;
        symbol->module = nullptr;
    } else if (!symbol->link_name) {
        symbol->link_name = symbol->name ? symbol->name : key;
        symbol->link_name_length = symbol->name ? symbol->name_length : strlen(key);
    }

    symbol->name = string_dup(context->module->arena, key, strlen(key));
    if (!symbol->name) {
        context->valid = false;
        return;
    }
    symbol->name_length = strlen(key);
    symbol->alias = symbol->name;
    symbol->alias_length = symbol->name_length;
    context->symbols[context->index++] = *symbol;
}

static ASTDecl* module_find_local_export_declaration(const VJModule* module,
                                                      const char* name,
                                                      size_t name_length) {
    if (!module || !module->ast || !name || name_length == 0) {
        return nullptr;
    }

    for (size_t index = 0; index < module->ast->decl_count; ++index) {
        ASTDecl* const declaration =
            module_unwrap_export_decl(module->ast->declarations[index]);
        if (!declaration) {
            continue;
        }

        const char* declared_name = nullptr;
        size_t declared_name_length = 0;
        switch (declaration->type) {
            case DECL_FUNCTION:
                declared_name = declaration->as.func.name;
                declared_name_length = declaration->as.func.name_length;
                break;
            case DECL_VARIABLE:
                declared_name = declaration->as.var.name;
                declared_name_length = declaration->as.var.name_length;
                break;
            case DECL_STRUCT:
                declared_name = declaration->as.struct_decl.name;
                declared_name_length = declaration->as.struct_decl.name_length;
                break;
            case DECL_ENUM:
                declared_name = declaration->as.enum_decl.name;
                declared_name_length = declaration->as.enum_decl.name_length;
                break;
            case DECL_INTERFACE:
                declared_name = declaration->as.interface_decl.name;
                declared_name_length = declaration->as.interface_decl.name_length;
                break;
            case DECL_TYPE_ALIAS:
                declared_name = declaration->as.type_alias.name;
                declared_name_length = declaration->as.type_alias.name_length;
                break;
            default:
                break;
        }
        if (declared_name && declared_name_length == name_length &&
            memcmp(declared_name, name, name_length) == 0) {
            return declaration;
        }
    }
    return nullptr;
}

static void module_set_export_symbol_declaration(VJModuleSymbol* symbol,
                                                  ASTDecl* declaration) {
    if (!symbol || !declaration) {
        return;
    }
    symbol->declaration = declaration;
    symbol->is_function = declaration->type == DECL_FUNCTION;
    symbol->is_type = declaration->type == DECL_STRUCT ||
                      declaration->type == DECL_ENUM ||
                      declaration->type == DECL_INTERFACE ||
                      declaration->type == DECL_TYPE_ALIAS;
    symbol->is_variable = declaration->type == DECL_VARIABLE;
}

static bool module_sync_export_symbols(VJModule* module, Arena* arena, bool initialize_origin) {
    if (!module || !arena || !module->symbol_table) {
        return false;
    }

    size_t const count = hashtable_size(module->symbol_table);
    module->symbol_count = count;
    if (count == 0) {
        module->symbols = nullptr;
        return true;
    }

    VJModuleSymbol* symbols = static_cast<VJModuleSymbol*>(
        arena_alloc(arena, count * sizeof(VJModuleSymbol)));
    if (!symbols) {
        return false;
    }
    memset(symbols, 0, count * sizeof(VJModuleSymbol));

    std::unordered_set<const ASTDecl*> exported_declarations;
    std::unordered_set<std::string_view> exported_bindings;
    if (initialize_origin) {
        for (size_t i = 0; i < module->export_count; ++i) {
            const auto& exported = module->exports[i];
            if (exported.kind == EXPORT_DECLARATION) {
                exported_declarations.insert(module_unwrap_export_decl(exported.as.decl.declaration));
            } else if (exported.kind == EXPORT_NAMED && !exported.as.named.from_module) {
                for (size_t j = 0; j < exported.as.named.specifier_count; ++j) {
                    const auto& specifier = exported.as.named.specifiers[j];
                    if (specifier.name)
                        exported_bindings.emplace(specifier.name, specifier.name_length);
                }
            }
        }
        if (module->ast) for (size_t i = 0; i < module->ast->decl_count; ++i) {
            const auto* declaration = module_unwrap_export_decl(module->ast->declarations[i]);
            if (declaration && declaration->type == DECL_FUNCTION && declaration->as.func.is_exported)
                exported_declarations.insert(declaration);
        }
    }
    ModuleSymbolSyncContext context = {module, symbols, 0, initialize_origin, true,
                                      &exported_declarations, &exported_bindings};
    module_foreach_symbol(module->symbol_table, [&context](const char* key,
                                                            VJModuleSymbol* symbol) {
        module_sync_symbol(key, symbol, &context);
    });
    if (!context.valid || context.index != count) {
        return false;
    }

    std::sort(symbols, symbols + count, [](const VJModuleSymbol& left, const VJModuleSymbol& right) {
        return strcmp(left.name, right.name) < 0;
    });

    module->symbols = symbols;
    return true;
}

bool module_build_symbol_table(VJModule* module, Arena* arena) {
    if (!module || !arena || !module_ensure_symbol_table(module)) return false;
    hashtable_clear(module->symbol_table);
    module->symbols = nullptr;
    module->symbol_count = 0;
    const auto fail = [&](const char* message) {
        module_transition_to_error(module, message);
        return false;
    };
    const auto insert = [&](const char* name, size_t name_length,
                            const char* public_name, size_t public_length,
                            ASTDecl* declaration, bool implicit_or_overload) {
        if (!name || !name_length || !public_name || !public_length || public_length >= 256)
            return fail("Invalid exported symbol name");
        char key[256];
        memcpy(key, public_name, public_length);
        key[public_length] = '\0';
        auto* existing = static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, key));
        if (existing) {
            if (implicit_or_overload && declaration && existing->declaration &&
                (existing->declaration == declaration ||
                 (existing->declaration->type == DECL_FUNCTION && declaration->type == DECL_FUNCTION &&
                  existing->name_length == name_length &&
                  memcmp(existing->name, name, name_length) == 0))) return true;
            return fail("Conflicting local export");
        }
        auto* symbol = static_cast<VJModuleSymbol*>(arena_alloc(arena, sizeof(VJModuleSymbol)));
        if (!symbol) return fail("Could not allocate exported symbol");
        *symbol = VJModuleSymbol{};
        symbol->name = name;
        symbol->name_length = name_length;
        symbol->alias = public_name;
        symbol->alias_length = public_length;
        module_set_export_symbol_declaration(symbol, declaration);
        if (!hashtable_set(module->symbol_table, key, symbol))
            return fail("Could not publish exported symbol");
        return true;
    };
    for (size_t index = 0; index < module->export_count; ++index) {
        const auto& exported = module->exports[index];
        if (exported.kind == EXPORT_NAMED && !exported.as.named.from_module) {
            if (exported.as.named.specifier_count && !exported.as.named.specifiers)
                return fail("Local export specifier table is missing");
            for (size_t item = 0; item < exported.as.named.specifier_count; ++item) {
                const auto& specifier = exported.as.named.specifiers[item];
                auto* declaration = module_find_local_export_declaration(
                    module, specifier.name, specifier.name_length);
                if (!insert(specifier.name, specifier.name_length,
                    specifier.alias ? specifier.alias : specifier.name,
                    specifier.alias ? specifier.alias_length : specifier.name_length,
                    declaration, false)) return false;
            }
        } else if (exported.kind == EXPORT_DECLARATION) {
            auto* declaration = module_unwrap_export_decl(exported.as.decl.declaration);
            size_t length = 0;
            const char* name = module_source_decl_name(declaration, &length);
            if (!insert(name, length, name, length, declaration, true)) return false;
        }
    }
    if (module->ast) {
        for (size_t index = 0; index < module->ast->decl_count; ++index) {
            auto* declaration = module_unwrap_export_decl(module->ast->declarations[index]);
            if (declaration && declaration->type == DECL_FUNCTION && declaration->as.func.is_exported) {
                if (!insert(declaration->as.func.name, declaration->as.func.name_length,
                    declaration->as.func.name, declaration->as.func.name_length,
                    declaration, true)) return false;
            }
        }
    }
    return module_sync_export_symbols(module, arena, true);
}

static bool module_reexport_symbols_match(const VJModuleSymbol* a,
                                          const VJModuleSymbol* b) {
    if (!a || !b) return false;
    return string_equals(a->link_name, a->link_name_length,
                         b->link_name, b->link_name_length) &&
           string_equals(a->origin_module_path, a->origin_module_path_length,
                         b->origin_module_path, b->origin_module_path_length);
}

static bool module_insert_reexport(VJModule* module, const VJModuleSymbol* source,
                                   const char* public_name, size_t public_name_length,
                                   bool allow_identical) {
    if (!module || !source || !public_name || public_name_length == 0) {
        return false;
    }

    VJModuleSymbol const* existing = module_get_symbol(module, public_name, public_name_length);
    if (existing) {
        return allow_identical && module_reexport_symbols_match(existing, source);
    }

    VJModuleSymbol* exported = static_cast<VJModuleSymbol*>(
        arena_alloc(module->arena, sizeof(VJModuleSymbol)));
    if (!exported) return false;
    *exported = *source;
    exported->name = string_dup(module->arena, public_name, public_name_length);
    if (!exported->name) return false;
    exported->name_length = public_name_length;
    exported->alias = exported->name;
    exported->alias_length = public_name_length;
    if (!exported->link_name) {
        exported->link_name = source->name;
        exported->link_name_length = source->name_length;
    }

    char key[256];
    if (public_name_length >= sizeof(key)) return false;
    memcpy(key, public_name, public_name_length);
    key[public_name_length] = '\0';
    return hashtable_set(module->symbol_table, key, exported);
}

static bool module_resolve_reexports(VJModule* module, Arena* arena) {
    if (!module || !arena) {
        return (module != nullptr) && module->export_count == 0;
    }

    for (size_t i = 0; i < module->export_count; i++) {
        VJExportDecl const* export_decl = &module->exports[i];
        const char* from_module = nullptr;
        size_t from_module_length = 0;
        if (export_decl->kind == EXPORT_NAMED && export_decl->as.named.from_module) {
            from_module = export_decl->as.named.from_module;
            from_module_length = export_decl->as.named.from_module_length;
        } else if (export_decl->kind == EXPORT_ALL ||
                   export_decl->kind == EXPORT_ALL_AS) {
            from_module = export_decl->as.reexport.from_module;
            from_module_length = export_decl->as.reexport.from_module_length;
        } else {
            continue;
        }

        if (!from_module || from_module_length == 0 || !module->semantic_analyzer ||
            !module->ast || i >= module->ast->export_count) {
            module_transition_to_error(module, "Static re-export has no checked source context");
            return false;
        }
        const VJModule* checked_owner = nullptr;
        const auto* source_export = module->ast->exports[i];
        for (const auto& edge : module->semantic_analyzer->checked_module_edges) {
            if (edge.declaration && edge.declaration->type == DECL_EXPORT &&
                edge.declaration->as.export_decl == source_export) {
                checked_owner = edge.definition_owner;
                break;
            }
        }
        // Reading an exported symbol table does not mutate its canonical owner.
        VJModule* dependency = const_cast<VJModule*>(checked_owner);
        if (!dependency || !module_is_ready_for_semantic_reuse(dependency)) {
            module_transition_to_error(module, "Static re-export has no checked dependency owner");
            return false;
        }

        if (export_decl->kind == EXPORT_NAMED) {
            for (size_t j = 0; j < export_decl->as.named.specifier_count; j++) {
                VJExportSpecifier const* specifier = &export_decl->as.named.specifiers[j];
                VJModuleSymbol const* source =
                    module_get_symbol(dependency, specifier->name, specifier->name_length);
                if (!source) {
                    module_transition_to_error(module,
                                               "Named re-export references a missing export");
                    return false;
                }
                const char* public_name = specifier->alias ? specifier->alias : specifier->name;
                size_t const public_name_length =
                    specifier->alias ? specifier->alias_length : specifier->name_length;
                if (!module_insert_reexport(module, source, public_name,
                                            public_name_length, false)) {
                    module_transition_to_error(module, "Conflicting named re-export");
                    return false;
                }
            }
        } else if (export_decl->kind == EXPORT_ALL) {
            for (size_t j = 0; j < dependency->symbol_count; j++) {
                VJModuleSymbol const* source = &dependency->symbols[j];
                if (source->name_length == 7 &&
                    memcmp(source->name, "default", 7) == 0) {
                    continue;
                }
                if (!module_insert_reexport(module, source, source->name,
                                            source->name_length, true)) {
                    module_transition_to_error(module, "Conflicting export-all symbol");
                    return false;
                }
            }
        } else {
            VJModuleSymbol namespace_symbol = {};
            namespace_symbol.name = export_decl->as.reexport.alias;
            namespace_symbol.name_length = export_decl->as.reexport.alias_length;
            namespace_symbol.alias = namespace_symbol.name;
            namespace_symbol.alias_length = namespace_symbol.name_length;
            namespace_symbol.link_name = namespace_symbol.name;
            namespace_symbol.link_name_length = namespace_symbol.name_length;
            namespace_symbol.origin_module_path = dependency->resolved_path;
            namespace_symbol.origin_module_path_length = dependency->resolved_path_length;
            namespace_symbol.is_module = true;
            namespace_symbol.module = dependency;
            if (!module_insert_reexport(module, &namespace_symbol,
                                        namespace_symbol.name,
                                        namespace_symbol.name_length, false)) {
                module_transition_to_error(module, "Conflicting namespace re-export");
                return false;
            }
        }
    }

    if (!module_sync_export_symbols(module, arena, false)) {
        module_transition_to_error(module, "Failed to materialize module export table");
        return false;
    }
    return true;
}


bool module_check_source_exports(SemanticAnalyzer* analyzer, ASTProgram* program,
                                 const char** error) {
    if (error) *error = nullptr;
    if (!analyzer || !program || !analyzer->arena || !analyzer->symbol_table ||
        (program->export_count && !program->exports)) return false;
    if (!program->export_count) {
        analyzer->checked_export_program = program;
        return true;
    }
    auto* surface = static_cast<VJModule*>(arena_alloc(analyzer->arena, sizeof(VJModule)));
    if (!surface) return false;
    ::new (surface) VJModule{};
    surface->arena = analyzer->arena;
    surface->ast = program;
    surface->semantic_analyzer = analyzer;
    surface->semantic_symbol_table = analyzer->symbol_table;
    const char* source_path = analyzer->source_path ? analyzer->source_path : "<anonymous>";
    surface->resolved_path = string_dup(analyzer->arena, source_path, strlen(source_path));
    surface->resolved_path_length = strlen(source_path);
    if (!surface->resolved_path || !module_ensure_symbol_table(surface)) return false;
    module_copy_exports_from_ast(surface, analyzer->arena);
    if (surface->export_count != program->export_count ||
        !module_build_symbol_table(surface, analyzer->arena) ||
        !module_resolve_reexports(surface, analyzer->arena)) {
        if (error) *error = surface->error_message ? surface->error_message
            : "Named export references a missing local declaration";
        module_free(surface);
        return false;
    }
    analyzer->checked_export_surface = surface;
    analyzer->checked_export_program = program;
    return true;
}

// ============================================================================
// Module Cache
// ============================================================================

VJModuleCache* module_cache_create(Arena* arena) {
    VJModuleCache* cache = static_cast<VJModuleCache*>(arena_alloc(arena, sizeof(VJModuleCache)));
    if (!cache) return nullptr;

    cache->arena = arena;
    cache->modules = hashtable_create(64);
    cache->module_list = static_cast<decltype(cache->module_list)>(arena_alloc(arena, 16 * sizeof(VJModule*)));
    cache->module_count = 0;
    cache->module_capacity = 16;
    if (!cache->modules || !cache->module_list) {
        module_cache_free(cache);
        return nullptr;
    }

    return cache;
}

void module_cache_free(VJModuleCache* cache) {
    if (!cache) return;

    if (cache->modules) {
        hashtable_destroy(cache->modules);
        cache->modules = nullptr;
    }
}

void module_cache_add(VJModuleCache* cache, VJModule* module) {
    if (!cache || !module || !module->resolved_path) return;

    char cache_key[1024];
    const char* stored_key = module->resolved_path;
    if (module_cache_key(module->resolved_path, cache_key, sizeof(cache_key))) {
        module->resolved_path = string_dup(module->arena, cache_key, strlen(cache_key));
        module->resolved_path_length = strlen(cache_key);
        hashtable_set(cache->modules, cache_key, module);
        stored_key = cache_key;
    } else {
        hashtable_set(cache->modules, module->resolved_path, module);
    }

    bool replaced_existing = false;
    for (size_t read_index = 0, write_index = 0; read_index < cache->module_count; read_index++) {
        VJModule* existing = cache->module_list[read_index];
        if (!existing || !existing->resolved_path) {
            cache->module_list[write_index++] = existing;
            continue;
        }

        // module_cache_add canonicalizes every normal filesystem path before
        // it reaches the list. Re-running realpath for both sides here made
        // pack publication O(n^2) in filesystem canonicalization; the
        // canonical cache key is already the ownership identity.
        if (strcmp(existing->resolved_path, stored_key) != 0) {
            cache->module_list[write_index++] = existing;
            continue;
        }

        if (!replaced_existing) {
            cache->module_list[write_index++] = module;
            replaced_existing = true;
        }
    }

    if (replaced_existing) {
        size_t deduped_count = 0;
        for (size_t i = 0; i < cache->module_count; i++) {
            if (cache->module_list[i]) {
                cache->module_list[deduped_count++] = cache->module_list[i];
            }
        }
        cache->module_count = deduped_count;
        return;
    }

    // Add to list (grow if needed)
    if (cache->module_count >= cache->module_capacity) {
        size_t const new_cap = cache->module_capacity * 2;
        VJModule** new_list = static_cast<VJModule**>(arena_alloc(cache->arena, new_cap * sizeof(VJModule*)));
        if (!new_list) return;

        memcpy(reinterpret_cast<void*>(new_list), reinterpret_cast<const void*>(cache->module_list),
               cache->module_count * sizeof(VJModule*));
        cache->module_list = new_list;
        cache->module_capacity = new_cap;
    }

    cache->module_list[cache->module_count++] = module;
}

bool module_cache_borrow_checked(VJModuleCache* cache, const VJModule* module) {
    if (!cache || !cache->modules || !module || !module->resolved_path ||
        !module_is_ready_for_semantic_reuse(module) || module->semantic_interface_only ||
        module->function_bodies_deferred || !module->semantic_analyzer ||
        !module->semantic_analyzer->analysis_complete || module->semantic_analyzer->has_errors)
        return false;
    const auto* existing = static_cast<const VJModule*>(hashtable_get(cache->modules, module->resolved_path));
    if (existing) return existing == module;
    if (cache->module_count >= cache->module_capacity) {
        const size_t capacity = cache->module_capacity * 2;
        auto** list = static_cast<VJModule**>(arena_alloc(cache->arena, capacity * sizeof(VJModule*)));
        if (!list) return false;
        memcpy(list, cache->module_list, cache->module_count * sizeof(VJModule*));
        cache->module_list = list;
        cache->module_capacity = capacity;
    }
    // Legacy cache lookup returns mutable pointers. This insertion neither
    // transfers destruction ownership nor invokes path normalization on module.
    auto* borrowed = const_cast<VJModule*>(module);
    if (!hashtable_set(cache->modules, module->resolved_path, borrowed)) return false;
    cache->module_list[cache->module_count++] = borrowed;
    return true;
}

VJModule* module_cache_get(VJModuleCache* cache, const char* resolved_path) {
    if (!cache || !resolved_path) return nullptr;
    // Most compiler/runtime lookups already carry the loader's canonical
    // absolute path. Probe that immutable key before calling realpath; the
    // fallback canonicalization is still required for relative paths and
    // symlinked aliases, but must not sit on every qualified call boundary.
    VJModule* direct = static_cast<VJModule*>(hashtable_get(cache->modules, resolved_path));
    if (direct) return direct;
    char cache_key[1024];
    if (module_cache_key(resolved_path, cache_key, sizeof(cache_key))) {
        VJModule* module = static_cast<VJModule*>(hashtable_get(cache->modules, cache_key));
        if (module) return module;
    }
    return static_cast<VJModule*>(hashtable_get(cache->modules, resolved_path));
}

void module_cache_clear(VJModuleCache* cache) {
    if (!cache) return;

    if (cache->modules) {
        hashtable_clear(cache->modules);
    }
    cache->module_count = 0;
}

// ============================================================================
// Module Resolution
// ============================================================================

bool module_is_stdlib(const char* module_path) {
    if (!module_path) return false;

    // Standard library modules may appear either as logical package names or
    // as canonical source paths after module resolution. Keep the ownership
    // predicate representation-independent so source-graph admission does not
    // reparse an installed aggregate merely because the path is absolute.
    if (strncmp(module_path, "stdlib/", 7) == 0 ||
        strstr(module_path, "/stdlib/") != nullptr) {
        return true;
    }

    // Standard library modules start with "std:" or "std/" or "std."
    if (strncmp(module_path, "std:", 4) == 0) return true;
    if (strncmp(module_path, "std/", 4) == 0) return true;
    if (strncmp(module_path, "std.", 4) == 0) return true;

    // Check for known standard library modules
    const char* stdlib_modules[] = {"io",     "math", "string", "array",       "map", // NOLINT(misc-const-correctness): module table passed to mutable C API.
                                                "set",    "time", "fs",     "json",        "http",
                                                "crypto", "os",   "net",    "collections", nullptr};

    for (const char* const* mod = stdlib_modules; *mod; mod++) {
        if (strcmp(module_path, *mod) == 0) return true;
    }

    return false;
}

// Only the reserved `std` namespace is closed over the canonical product
// standard library. Published packages must resolve through the package
// resolver below; retired product packages are not standard-library owners.
static bool module_is_canonical_std_namespace(const char* module_path,
                                              const char* normalized_path) {
    if (!module_path || !normalized_path) return false;
    return strncmp(module_path, "std.", 4) == 0 ||
           strncmp(module_path, "std/", 4) == 0 ||
           strncmp(module_path, "std:", 4) == 0 ||
           strcmp(normalized_path, "std") == 0 ||
           strncmp(normalized_path, "std/", 4) == 0 ||
           strncmp(normalized_path, "std:", 4) == 0;
}

bool module_is_relative_path(const char* module_path) {
    if (!module_path) return false;

    // Relative paths start with ./ or ../
    return (strncmp(module_path, "./", 2) == 0 ||
            strncmp(module_path, "../", 3) == 0 ||
            strncmp(module_path, ".\\", 2) == 0 ||
            strncmp(module_path, "..\\", 3) == 0);
}

bool module_resolve_path(const VJModuleResolverConfig* config, // NOLINT(readability-function-size): path resolution keeps platform, cache, and fallback ownership in one transaction.
                         const char* module_path, const char* from_path,
                         char* out_path, size_t out_path_size,
                         VjPackageResolutionSession* package_session) {
    if (!config || !module_path || !out_path || out_path_size == 0) {
        return false;
    }

    // Check for empty module path
    if (module_path[0] == '\0') {
        return false;
    }

    // Check if path is too long
    size_t const module_path_len = strlen(module_path);
    if (module_path_len >= 512) {
        return false; // Path too long
    }

    // Normalize module path: convert dots to slashes for file system
    // e.g., "std.io" -> "std/io", "std.math.trig" -> "std/math/trig"
    // But preserve dots in file extensions
    char normalized_path[512];
    size_t normalized_len = 0;
    bool after_slash = true; // Track if we're at path component start
    const bool filesystem_path = module_path_looks_like_filesystem_path(module_path);

    for (const char* p = module_path; *p && normalized_len < sizeof(normalized_path) - 1; p++) {
        if (*p == '/' || *p == '\\') { // NOLINT(bugprone-branch-clone): separator and dot branches have distinct path-state semantics
            normalized_path[normalized_len++] = '/';
            after_slash = true;
        } else if (*p == '.' && after_slash && p[1] == '.' &&
                   (p[2] == '\0' || p[2] == '/' || p[2] == '\\')) {
            normalized_path[normalized_len++] = '.';
            if (normalized_len < sizeof(normalized_path) - 1) {
                normalized_path[normalized_len++] = '.';
            }
            after_slash = false;
            p++;
        } else if (*p == '.' &&
                   (filesystem_path || after_slash || strstr(p, ".vj") == p)) {
            // Preserve filesystem dots, component prefixes, and .vj extensions.
            normalized_path[normalized_len++] = '.';
            after_slash = false;
        } else if (*p == '.') {
            // Convert module separator dots to slashes (e.g., "std.io" -> "std/io")
            normalized_path[normalized_len++] = '/';
            after_slash = true;
        } else {
            normalized_path[normalized_len++] = *p;
            after_slash = false;
        }
    }
    normalized_path[normalized_len] = '\0';

    // Handle standard library modules
    if (module_is_stdlib(module_path) &&
        module_is_canonical_std_namespace(module_path, normalized_path)) {
        if (config->std_lib_path) {
            const char* module_name = normalized_path;
            if (strncmp(normalized_path, "std:", 4) == 0 ||
                strncmp(normalized_path, "std/", 4) == 0) {
                module_name = normalized_path + 4;
            }

            char std_path[1024];
            snprintf(std_path, sizeof(std_path), "%s/%s.vj",
                     config->std_lib_path, module_name);

            // Product builds reserve the std namespace for the canonical
            // standard library. A missing canonical module is a migration
            // error; falling through to a legacy search path would mix
            // incompatible host contracts in one product graph.
            if (vj_binary_stdlib(config->std_lib_path)) {
                snprintf(out_path, out_path_size, "%s", std_path);
                return true;
            }
            FILE* f = fopen(std_path, "r");
            if (f) {
                fclose(f);
                snprintf(out_path, out_path_size, "%s", std_path);
                return true;
            }
#ifdef VJ_CPP_PRODUCT_EXECUTION
            return false;
#endif
        }
#ifdef VJ_CPP_PRODUCT_EXECUTION
        // A product build without a configured canonical stdlib must not
        // resolve reserved std modules from package or legacy search paths.
        return false;
#endif
        // Fall through to search paths if stdlib not found
    }

    // Standard library ownership is handled above. Every remaining source or
    // package import is authorized by the same manifest resolution session.
    if (path_is_absolute(module_path) && !config->allow_absolute) return false;
    if (module_is_relative_path(module_path) && !config->allow_relative) return false;
    VjPackageResolverConfig const package_config = {
        .project_root = config->project_root,
        .search_paths = config->search_paths,
        .search_path_count = config->search_path_count,
        .session = package_session,
    };
    return vj_package_resolve(&package_config, module_path, from_path, out_path,
                              out_path_size);
}

// ============================================================================
// Module Loader
// ============================================================================

struct VJSourceImplementationMap {
    std::mutex mutex;
    std::condition_variable condition;
    std::unordered_map<std::string, VJModule*> modules;
    std::unordered_set<std::string> in_flight;
    // Worker loaders retain the arenas that own their source ASTs and symbol
    // tables. They are released with the owner loader after publication.
    struct HydrationOwner {
        VJModuleLoader* loader;
        Arena* arena;
    };
    std::vector<HydrationOwner> hydration_owners;
};

// Allocation ownership is independent of cache identity and semantic publication.
// The records live in the loader arena, which outlives both retirement passes.
struct VJOwnedSourceModule {
    VJModule* module;
    Arena* owned_arena; // Null for a CLI table whose source owner is borrowed.
    VJOwnedSourceModule* next;
};
struct VJOwnedSourceAnalyzer {
    SemanticAnalyzer* analyzer;
    VJOwnedSourceAnalyzer* next;
};

static bool module_loader_own_module(VJModuleLoader* loader, VJModule* module,
                                   Arena* owned_arena) {
    auto* record = static_cast<VJOwnedSourceModule*>(
        arena_alloc(loader->arena, sizeof(VJOwnedSourceModule)));
    if (!record) return false;
    *record = {module, owned_arena,
               static_cast<VJOwnedSourceModule*>(loader->owned_source_modules)};
    loader->owned_source_modules = record;
    return true;
}

static SemanticAnalyzer* module_loader_create_source_analyzer(
    VJModuleLoader* loader, TypeContext* types, Arena* arena) {
    auto* record = static_cast<VJOwnedSourceAnalyzer*>(
        arena_alloc(loader->arena, sizeof(VJOwnedSourceAnalyzer)));
    if (!record) return nullptr;
    auto* analyzer = semantic_analyzer_create(nullptr, types, arena, loader);
    if (!analyzer) return nullptr;
    // Keep dependency-owner pass profiling opt-in, matching the CLI entry
    // analyzer so a package admission profile attributes work to its owner.
    analyzer->config.enable_profiling = std::getenv("VJ_SEMANTIC_PROFILE") != nullptr;
    analyzer->package_session = loader->package_session;
    analyzer->defer_import_binding = loader->package_compilation_active;
    *record = {analyzer,
               static_cast<VJOwnedSourceAnalyzer*>(loader->owned_source_analyzers)};
    loader->owned_source_analyzers = record;
    return analyzer;
}

static bool module_loader_package_owns_source(const VJModuleLoader* loader,
                                              const char* resolved_path) {
    if (!loader || !loader->package_compilation_active || !loader->package_session ||
        !resolved_path || resolved_path[0] == '\0') {
        return false;
    }
    if (vj_intrinsic_module_by_virtual_path(resolved_path)) return false;
    const char* stdlib = loader->config.std_lib_path;
    if (stdlib && stdlib[0] != '\0') {
        const std::size_t length = std::strlen(stdlib);
        if (std::strncmp(resolved_path, stdlib, length) == 0 &&
            (resolved_path[length] == '/' || resolved_path[length] == '\0')) {
            return false;
        }
    }
    return true;
}

void module_loader_attach_package_session(
    VJModuleLoader* loader, vj::PackageCompilationSession* session) {
    if (!loader) return;
    loader->package_session = session;
    loader->package_compilation_active = session != nullptr;
}

void module_loader_detach_package_session(VJModuleLoader* loader) {
    if (!loader) return;
    loader->package_session = nullptr;
    loader->package_compilation_active = false;
}

VJModuleLoader* module_loader_create(Arena* arena, const VJModuleResolverConfig* config) {
    VJModuleLoader* loader = static_cast<VJModuleLoader*>(arena_alloc(arena, sizeof(VJModuleLoader)));
    if (!loader) return nullptr;

    memset(loader, 0, sizeof(VJModuleLoader));
    loader->arena = arena;

    if (config) {
        loader->config = *config;
    } else {
        // Default config
        loader->config.allow_relative = true;
        loader->config.allow_absolute = true;
    }
    // Resolver inputs belong to the compilation session, not the caller's stack.
    if (loader->config.project_root) {
        auto const* root = loader->config.project_root;
        char* owned_root = string_dup(arena, root, strlen(root));
        if (!owned_root) return nullptr;
        loader->config.project_root = owned_root;
    }
    if (loader->config.search_path_count > 0) {
        if (!loader->config.search_paths ||
            loader->config.search_path_count > std::numeric_limits<size_t>::max() / sizeof(char*)) {
            return nullptr;
        }
        auto** paths = static_cast<const char**>(arena_alloc(
            arena, loader->config.search_path_count * sizeof(char*)));
        if (!paths) return nullptr;
        for (size_t index = 0; index < loader->config.search_path_count; ++index) {
            const char* input = loader->config.search_paths[index];
            paths[index] = input ? string_dup(arena, input, strlen(input)) : nullptr;
            if (input && !paths[index]) return nullptr;
        }
        loader->config.search_paths = paths;
    } else {
        loader->config.search_paths = nullptr;
    }

    // The loader owns the standard-library identity for every module analyzer.
    // Resolve relative paths once before any borrowed analyzer observes them.
    if (loader->config.std_lib_path) {
        std::error_code error;
        auto const canonical = std::filesystem::weakly_canonical(
            loader->config.std_lib_path, error);
        std::string const path = !error && !canonical.empty()
                                     ? canonical.string()
                                     : loader->config.std_lib_path;
        char* owned_path = string_dup(arena, path.data(), path.size());
        if (!owned_path) return nullptr;
        loader->config.std_lib_path = owned_path;
    }
    loader->allow_filesystem_fallback = true;

    loader->cache = module_cache_create(arena);
    loader->source_implementation_map = new (std::nothrow) VJSourceImplementationMap();
    loader->resolution_cache = new (std::nothrow) VJModuleResolutionCache();

    // Initialize loading stack for cycle detection
    loader->loading_stack_capacity = 16;
    loader->loading_stack = static_cast<decltype(loader->loading_stack)>(arena_alloc(arena,
                                         loader->loading_stack_capacity * sizeof(char*)));
    loader->loading_stack_size = 0;
    if (!loader->cache || !loader->source_implementation_map ||
        !loader->resolution_cache || !loader->loading_stack) {
        module_loader_free(loader);
        return nullptr;
    }

    return loader;
}

VJModuleLoader* module_loader_create_read_only_view(const VJModuleLoader* source) {
    if (!source || !source->cache) {
        return nullptr;
    }

    auto* view = static_cast<VJModuleLoader*>(vj_heap_calloc(1, sizeof(VJModuleLoader)));
    if (!view) {
        return nullptr;
    }

    view->cache = source->cache;
    view->config = source->config;
    view->arena = source->arena;
    view->read_only_view = true;
    view->allow_filesystem_fallback = source->allow_filesystem_fallback;
    view->require_source_free_execution = source->require_source_free_execution;
    view->defer_function_bodies = source->defer_function_bodies;
    view->source_implementation_map = source->source_implementation_map;
    view->source_hydration_loader = source->source_hydration_loader;
    view->interface_loader = source->interface_loader;
    view->package_session = source->package_session;
    view->package_compilation_active = source->package_compilation_active;
    view->resolution_cache = new (std::nothrow) VJModuleResolutionCache();
    if (view->resolution_cache && source->resolution_cache) {
        static_cast<VJModuleResolutionCache*>(view->resolution_cache)->packages =
            static_cast<VJModuleResolutionCache*>(source->resolution_cache)->packages;
    }
    view->cli_entry_path = source->cli_entry_path;
    view->cli_entry_ast = source->cli_entry_ast;
    view->cli_entry_symbol_table = source->cli_entry_symbol_table;
    view->loading_stack_capacity = 16;
    view->loading_stack = static_cast<const char**>(
        vj_heap_calloc(view->loading_stack_capacity, sizeof(char*)));
    if (!view->loading_stack) {
        delete static_cast<VJModuleResolutionCache*>(view->resolution_cache);
        vj_heap_free(view);
        return nullptr;
    }
    return view;
}

void module_loader_destroy_read_only_view(VJModuleLoader* view) {
    if (!view) {
        return;
    }
    if (!view->read_only_view) {
        return;
    }
    delete static_cast<VJModuleResolutionCache*>(view->resolution_cache);
    view->resolution_cache = nullptr;
    vj_heap_free(view->loading_stack);
    vj_heap_free(view);
}

namespace {
using SemanticPackOwners = vj::semantic::SemanticPackOwners;
}
bool module_loader_publish_semantic_pack(VJModuleLoader* loader,
    std::unique_ptr<vj::semantic::SemanticPackOwner> pack) {
    if (!loader || loader->read_only_view || !loader->cache || !pack || !pack->arena) return false;
    auto* cache = loader->cache;
    std::vector<VJModule*> additions;
    additions.reserve(pack->modules.size());
    for (auto* module : pack->modules) {
        if (!module || !module->resolved_path || !module->semantic_interface_only ||
            module->status != MODULE_STATUS_LOADED ||
            module->compile_phase != MODULE_COMPILE_PHASE_FINALIZED) return false;
        if (!hashtable_get(cache->modules, module->resolved_path)) additions.push_back(module);
    }
    // Canonical bindings already point at their accepted owners. None of the
    // duplicate hydrated type/table graph escapes this unpublished generation.
    if (additions.empty()) return true;
    if (additions.size() > SIZE_MAX - cache->module_count ||
        additions.size() > SIZE_MAX - hashtable_size(cache->modules)) return false;
    const auto count = cache->module_count + additions.size();
    if (count > SIZE_MAX / sizeof(VJModule*)) return false;
    using TableOwner = std::unique_ptr<HashTable, decltype(&hashtable_destroy)>;
    TableOwner prepared(hashtable_create(hashtable_size(cache->modules) + additions.size()), hashtable_destroy);
    if (!prepared) return false;
    bool copied = true;
    vj::utils::hashtable_foreach_impl(cache->modules, [&](const char* key, void* value) {
        if (!hashtable_set(prepared.get(), key, value)) copied = false;
    });
    if (!copied) return false;
    auto** list = static_cast<VJModule**>(arena_alloc(pack->arena, count * sizeof(VJModule*)));
    if (!list) return false;
    std::copy_n(cache->module_list, cache->module_count, list);
    for (std::size_t i = 0; i < additions.size(); ++i) {
        auto* module = additions[i];
        if (hashtable_get(prepared.get(), module->resolved_path) ||
            !hashtable_set(prepared.get(), module->resolved_path, module)) return false;
        list[cache->module_count + i] = module;
    }
    auto* owners = static_cast<SemanticPackOwners*>(loader->semantic_pack_owners);
    auto created = owners ? std::unique_ptr<SemanticPackOwners>{}
                          : std::make_unique<SemanticPackOwners>();
    if (!owners) owners = created.get();
    if (owners->packs.size() == owners->packs.max_size()) return false;
    owners->packs.reserve(owners->packs.size() + 1);
    // Everything fallible is complete. Compiler admission is synchronous; no
    // worker can observe these pointer exchanges partway through the commit.
    owners->packs.push_back(std::move(pack));
    HashTable* previous = cache->modules;
    cache->modules = prepared.release();
    cache->module_list = list;
    cache->module_count = count;
    cache->module_capacity = count;
    if (created) loader->semantic_pack_owners = created.release();
    hashtable_destroy(previous);
    return true;
}

static void module_loader_destroy_source_objects(VJModuleLoader* loader) {
    if (loader->source_hydration_loader) {
        module_loader_destroy_source_objects(loader->source_hydration_loader);
    }
    auto* implementations = static_cast<VJSourceImplementationMap*>(
        loader->source_implementation_map);
    if (implementations) {
        for (const auto& owner : implementations->hydration_owners) {
            if (owner.loader && owner.loader != loader)
                module_loader_destroy_source_objects(owner.loader);
        }
    }
    for (auto* record = static_cast<VJOwnedSourceAnalyzer*>(loader->owned_source_analyzers);
         record; record = record->next) {
        semantic_analyzer_destroy(record->analyzer);
    }
    loader->owned_source_analyzers = nullptr;
    for (auto* record = static_cast<VJOwnedSourceModule*>(loader->owned_source_modules);
         record; record = record->next) {
        module_free(record->module);
    }
}

static void module_loader_release_source_storage(VJModuleLoader* loader) {
    delete static_cast<SemanticPackOwners*>(loader->semantic_pack_owners);
    loader->semantic_pack_owners = nullptr;
    if (loader->source_hydration_loader) {
        auto* hydration = loader->source_hydration_loader;
        loader->source_hydration_loader = nullptr;
        module_loader_release_source_storage(hydration);
    }
    if (loader->cache) {
        module_cache_free(loader->cache);
        loader->cache = nullptr;
    }
    auto* implementations = static_cast<VJSourceImplementationMap*>(
        loader->source_implementation_map);
    if (implementations) {
        for (const auto& owner : implementations->hydration_owners) {
            if (owner.loader && owner.loader != loader)
                module_loader_release_source_storage(owner.loader);
            if (owner.arena) arena_destroy(owner.arena);
        }
    }
    delete implementations;
    loader->source_implementation_map = nullptr;
    delete static_cast<VJModuleResolutionCache*>(loader->resolution_cache);
    loader->resolution_cache = nullptr;
    auto* records = static_cast<VJOwnedSourceModule*>(loader->owned_source_modules);
    loader->owned_source_modules = nullptr;
    for (auto* record = records; record; record = record->next) {
        if (record->owned_arena) arena_destroy(record->owned_arena);
    }
}

void module_loader_free(VJModuleLoader* loader) {
    if (!loader) return;
    if (loader->read_only_view) {
        module_loader_destroy_read_only_view(loader);
        return;
    }
    // All compiler workers and graph borrowers must retire before this call.
    // Run every destructor before freeing any source arena in the loader tree.
    module_loader_destroy_source_objects(loader);
    module_loader_release_source_storage(loader);
}

static bool loader_push_loading(VJModuleLoader* loader, const char* path) {
    // Check for circular dependency
    for (size_t i = 0; i < loader->loading_stack_size; i++) {
        if (strcmp(loader->loading_stack[i], path) == 0) {
            loader->last_error = "Circular dependency detected";
            return false;
        }
    }

    // Grow stack if needed
    if (loader->loading_stack_size >= loader->loading_stack_capacity) {
        size_t const new_cap = loader->loading_stack_capacity * 2;
        const char** new_stack = static_cast<const char**>(vj_heap_alloc(new_cap * sizeof(char*)));
        if (!new_stack) return false;

        memcpy(reinterpret_cast<void*>(new_stack), reinterpret_cast<const void*>(loader->loading_stack),
               loader->loading_stack_size * sizeof(char*));
        loader->loading_stack = new_stack;
        loader->loading_stack_capacity = new_cap;
    }

    loader->loading_stack[loader->loading_stack_size++] = path;
    return true;
}

static void loader_pop_loading(VJModuleLoader* loader) {
    if (loader->loading_stack_size > 0) {
        loader->loading_stack_size--;
    }
}

static char* read_file_contents(const char* path, size_t* out_length, std::string* error) {
    if (error) error->clear();
    if (out_length) *out_length = 0;
    auto fail = [&](const char* operation, int code) -> char* {
        if (error) {
            *error = std::string("Module source ") + operation + " failed: " +
                     (path ? path : "<null>");
            if (code) *error += std::string(": ") + std::strerror(code);
        }
        return nullptr;
    };
    if (!path || !out_length) return fail("arguments", 0);
    std::unique_ptr<FILE, decltype(&fclose)> file(fopen(path, "rb"), &fclose);
    if (!file) return fail("open", errno);
    if (fseek(file.get(), 0, SEEK_END) != 0) return fail("seek", errno);
    const long size = ftell(file.get());
    if (size < 0) return fail("size", errno);
    if (static_cast<unsigned long long>(size) >= std::numeric_limits<size_t>::max())
        return fail("size overflow", 0);
    if (fseek(file.get(), 0, SEEK_SET) != 0) return fail("rewind", errno);
    const size_t length = static_cast<size_t>(size);
    char* content = static_cast<char*>(vj_heap_alloc(length + 1));
    if (!content) return fail("allocation", 0);
    const size_t read = fread(content, 1, length, file.get());
    if (read != length || ferror(file.get())) {
        const int code = ferror(file.get()) ? errno : 0;
        vj_heap_free(content);
        return fail("read", code);
    }
    content[length] = '\0';
    *out_length = length;
    return content;
}

// Intrinsic wrappers are migration syntax, not executable language bodies.
// Publish their compiler host contracts directly as the module owner so an
// ordinary source load does not run the full semantic pipeline for code whose
// implementation already lives in the runtime.  The source remains parsed and
// its exported declarations remain visible for diagnostics and graph identity,
// but the checked graph sees host identities rather than wrapper bodies.
static bool module_loader_publish_intrinsic_owner(VJModuleLoader* loader,
                                                  VJModule* module,
                                                  SemanticAnalyzer* analyzer,
                                                  bool* out_mutated = nullptr) {
    if (out_mutated) *out_mutated = false;
    const bool debug = std::getenv("VJ_INTRINSIC_OWNER_DEBUG") != nullptr;
    const auto reject = [&](const char* reason) {
        if (debug) std::fprintf(stderr, "[VJ_INTRINSIC_OWNER_REJECT] path=%s reason=%s\n",
                                module && module->resolved_path ? module->resolved_path : "<null>",
                                reason ? reason : "unknown");
        return false;
    };
    if (!loader || !module || !module->ast || !analyzer || !module->resolved_path) {
        return reject("arguments");
    }
    const VJIntrinsicModuleSource* intrinsic =
        vj_intrinsic_module_by_virtual_path(module->resolved_path);
    if (!intrinsic || intrinsic->function_count == 0 || module->ast->import_count != 0) {
        return reject("descriptor-or-imports");
    }

    struct PreparedBinding { ASTDecl* declaration; Symbol* host; Symbol* symbol; };
    std::vector<PreparedBinding> bindings;
    std::unordered_set<std::string> names;
    Scope* global = symbol_table_global_scope(analyzer->symbol_table);
    if (!global) return reject("global-scope");
    // Validate the complete source contract before replacing any declaration.
    // A virtual path identifies the provider; it does not authenticate a caller's
    // replacement source or excuse signature and body checking.
    for (size_t index = 0; index < module->ast->decl_count; ++index) {
        ASTDecl* declaration = module_unwrap_export_decl(module->ast->declarations[index]);
        if (!declaration || declaration->type != DECL_FUNCTION)
            return reject("non-function-declaration");
        const auto& function = declaration->as.func;
        if (!function.name || !function.name_length || function.name_length >= 256 ||
            !names.emplace(function.name, function.name_length).second)
            return reject("invalid-or-duplicate-export-name");
        const auto* exported = vj_intrinsic_function_by_name(
            intrinsic, function.name, function.name_length);
        const auto* contract = exported ? vj_compiler_host_contract(exported->identity) : nullptr;
        if (!contract) return reject("unmapped-export");
        Symbol* host = symbol_table_lookup(analyzer->symbol_table, contract->name);
        if (!host || !host->type ||
            host->compiler_host_identity != static_cast<uint32_t>(exported->identity))
            return reject("host-symbol-unavailable");
        if (function.type_param_count || function.is_async || function.is_async_wrapper ||
            function.is_variadic || function.is_activity ||
            function.param_count != contract->arity || !function.body ||
            function.body->type != ASTStmtType::STMT_BLOCK || function.body->as.block.count != 1)
            return reject("unsupported-wrapper-shape");
        const auto* statement = function.body->as.block.statements[0];
        const auto* expression = statement && statement->type == ASTStmtType::STMT_RETURN
            ? statement->as.return_stmt.value
            : statement && statement->type == ASTStmtType::STMT_EXPRESSION
                ? statement->as.expression.expr : nullptr;
        if (!expression || expression->type != ASTExprType::EXPR_CALL ||
            !expression->as.call.callee ||
            expression->as.call.callee->type != ASTExprType::EXPR_IDENTIFIER ||
            expression->as.call.arg_count != function.param_count)
            return reject("non-direct-call");
        const auto& callee = expression->as.call.callee->as.identifier;
        if (!callee.name || std::strlen(contract->name) != callee.length ||
            std::memcmp(contract->name, callee.name, callee.length))
            return reject("callee-contract-mismatch");
        for (size_t argument = 0; argument < function.param_count; ++argument) {
            const auto& parameter = function.params[argument];
            const auto* value = expression->as.call.arguments[argument];
            if (parameter.is_variadic || parameter.default_expr || !parameter.name ||
                !value || value->type != ASTExprType::EXPR_IDENTIFIER ||
                !value->as.identifier.name || value->as.identifier.length != parameter.name_length ||
                std::memcmp(value->as.identifier.name, parameter.name, parameter.name_length))
                return reject("argument-contract-mismatch");
        }
        bindings.push_back({declaration, host, nullptr});
    }
    if (bindings.size() != intrinsic->function_count) return reject("export-count");
    if (!semantic_analyze(analyzer, module->ast) || analyzer->has_errors)
        return reject("semantic-contract-mismatch");
    for (auto& binding : bindings) {
        const std::string name(binding.declaration->as.func.name,
                               binding.declaration->as.func.name_length);
        binding.symbol = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
        // Semantic analysis may copy the imported host identity onto the
        // wrapper symbol while resolving its call.  Until this wrapper is
        // actually committed as a compiler-owned body, that identity is not
        // an execution owner.  Clear it only on the local declaration symbol;
        // the imported host symbol remains authenticated and unchanged.
        if (!binding.symbol || binding.symbol->declaration != binding.declaration ||
            !binding.symbol->type || !type_equal(binding.symbol->type, binding.host->type) ||
            !analyzer->declarations.function(&binding.declaration->as.func))
            return reject("signature-contract-mismatch");
    }
    // All fallible checks have passed. Clear only local retained wrappers
    // before publishing the compiler-owned host identity; failure above must
    // leave the source candidate transactionally unchanged.
    for (const auto& binding : bindings) {
        if (binding.symbol && binding.symbol->declaration == binding.declaration &&
            binding.declaration->as.func.body)
            binding.symbol->compiler_host_identity = static_cast<uint32_t>(VJCompilerHostIdentity::None);
    }
    // Everything after this boundary commits the compiler-owned representation.
    // Failure must terminate admission; the original source cannot be retried.
    if (out_mutated) *out_mutated = true;
    analyzer->checked_module_edges.clear();
    analyzer->checked_call_facts.clear();
    analyzer->checked_call_fact_keys.clear();
    analyzer->checked_body_summaries.clear();
    for (const auto& binding : bindings) {
        Symbol* symbol = binding.symbol;
        symbol_set_type(symbol, binding.host->type);
        symbol->compiler_host_identity = binding.host->compiler_host_identity;
        symbol->definition_owner = module;
        symbol->module_path = intrinsic->builtin_owner_module;
        symbol->function_effects = binding.host->function_effects;
        binding.declaration->as.func.body = nullptr;
        binding.declaration->as.func.semantic_body_checked = true;
        auto* entry = analyzer->declarations.function(&binding.declaration->as.func);
        if (!entry) return reject("catalogue-entry");
        entry->signature_resolved = true;
        entry->body_checked = true;
        entry->body_check_state =
            vj::semantic::SemanticDeclarationCatalogue::BodyCheckState::Complete;
    }

    analyzer->current_program = module->ast;
    analyzer->checked_module_program = module->ast;
    analyzer->analysis_complete = true;
    analyzer->has_errors = false;
    analyzer->error_count = 0;
    analyzer->warning_count = 0;
    analyzer->config.defer_function_bodies = false;
    module->function_bodies_deferred = false;
    module->semantic_interface_only = false;
    for (size_t pass = 0; pass < SEMANTIC_PASS_COUNT; ++pass) {
        analyzer->pass_results[pass].status = PASS_STATUS_COMPLETED;
        analyzer->pass_results[pass].error_count = 0;
        analyzer->pass_results[pass].warning_count = 0;
        analyzer->pass_results[pass].duration_ns = 0;
    }
    return true;
}

// A small part of the standard library is deliberately only a public naming
// layer over compiler-owned host contracts.  Treating those wrappers as
// ordinary VJ bodies recreates an analyzer and a checked call graph despite
// there being no language implementation to validate.  Publish such a module
// only when every function is a one-to-one argument-preserving call to an
// authenticated intrinsic export.  Modules with any real VJ logic remain on
// the normal source/package path.
static bool module_loader_publish_direct_stdlib_owner(VJModuleLoader* loader,
                                                       VJModule* module,
                                                       SemanticAnalyzer* analyzer,
                                                       bool* out_mutated = nullptr) {
    if (out_mutated) *out_mutated = false;
    const bool debug = std::getenv("VJ_STDLIB_OWNER_DEBUG") != nullptr;
    const auto reject = [&](const char* reason) {
        if (debug) std::fprintf(stderr, "[VJ_STDLIB_OWNER_REJECT] path=%s reason=%s\n",
                                module && module->resolved_path ? module->resolved_path : "<null>",
                                reason ? reason : "unknown");
        return false;
    };
    if (!loader || !module || !module->ast || !analyzer || !module->resolved_path ||
        !loader->config.std_lib_path || loader->config.std_lib_path[0] == '\0') {
        return reject("arguments");
    }
    const std::string stdlib_root(loader->config.std_lib_path);
    const std::string resolved(module->resolved_path);
    if (resolved.size() <= stdlib_root.size() ||
        resolved.compare(0, stdlib_root.size(), stdlib_root) != 0 ||
        resolved[stdlib_root.size()] != '/') {
        return reject("outside-stdlib-root");
    }

    struct DirectBinding { ASTDecl* declaration; VJCompilerHostIdentity identity; };
    std::vector<DirectBinding> bindings;
    Scope* global = symbol_table_global_scope(analyzer->symbol_table);
    if (!global) return reject("global-scope");

    auto direct_host_identity = [&](const char* name, size_t length,
                                    VJCompilerHostIdentity* identity) {
        if (!name || !length || !identity) return false;
        const std::string resolved_owner = [&] {
            constexpr std::string_view canonical_root = "/engine/vj/cpp/std/";
            constexpr std::string_view product_root = "/engine/vj/cpp/product/std/";
            constexpr std::string_view installed_root = "/stdlib/std/";
            auto owner_path = resolved.rfind(canonical_root);
            std::size_t root_length = canonical_root.size();
            if (owner_path == std::string::npos) {
                owner_path = resolved.rfind(product_root);
                root_length = product_root.size();
            }
            if (owner_path == std::string::npos) {
                owner_path = resolved.rfind(installed_root);
                root_length = installed_root.size();
            }
            if (owner_path == std::string::npos || resolved.size() <= owner_path + root_length + 3)
                return std::string{};
            std::string owner = resolved.substr(owner_path + root_length,
                resolved.size() - (owner_path + root_length) - 3);
            std::replace(owner.begin(), owner.end(), '/', '.');
            return std::string("std.") + owner;
        }();
        for (const auto& contract : vj_compiler_host_contracts()) {
            if (contract.publication != VJCompilerHostPublication::SourceIntrinsic || !contract.name ||
                std::strlen(contract.name) != length ||
                std::memcmp(contract.name, name, length) != 0) continue;
            const char* contract_owner = vj_compiler_host_source_owner(contract.module);
            if (!contract_owner || resolved_owner != contract_owner) continue;
            *identity = contract.identity;
            return true;
        }
        return false;
    };

    auto imported_host_identity = [&](const char* name, size_t length,
                                      VJCompilerHostIdentity* identity) {
        if (!name || !length || !identity) return false;
        for (size_t import_index = 0; import_index < module->ast->import_count; ++import_index) {
            const VJImportDecl* import = module->ast->imports[import_index];
            if (!import || import->kind != IMPORT_NAMED || !import->module_path) continue;
            const VJIntrinsicModuleSource* intrinsic = nullptr;
            size_t intrinsic_count = 0;
            const auto* intrinsic_modules = vj_intrinsic_module_sources(&intrinsic_count);
            for (size_t intrinsic_index = 0; intrinsic_index < intrinsic_count; ++intrinsic_index) {
                const auto& candidate = intrinsic_modules[intrinsic_index];
                if (candidate.import_path &&
                    std::strlen(candidate.import_path) == import->module_path_length &&
                    std::memcmp(candidate.import_path, import->module_path,
                                import->module_path_length) == 0) {
                    intrinsic = &candidate;
                    break;
                }
            }
            if (!intrinsic) continue;
            for (size_t specifier_index = 0; specifier_index < import->specifier_count;
                 ++specifier_index) {
                const auto& specifier = import->specifiers[specifier_index];
                const char* local = specifier.alias ? specifier.alias : specifier.name;
                const size_t local_length = specifier.alias ? specifier.alias_length : specifier.name_length;
                if (!local || local_length != length ||
                    std::memcmp(local, name, length) != 0) continue;
                const auto* exported = vj_intrinsic_function_by_name(
                    intrinsic, specifier.name, specifier.name_length);
                if (!exported) return false;
                *identity = exported->identity;
                return true;
            }
        }
        return direct_host_identity(name, length, identity);
    };

    for (size_t index = 0; index < module->ast->decl_count; ++index) {
        ASTDecl* raw_declaration = module->ast->declarations[index];
        if (raw_declaration && raw_declaration->type == ASTDeclType::DECL_IMPORT) continue;
        ASTDecl* declaration = module_unwrap_export_decl(raw_declaration);
        if (!declaration || declaration->type != DECL_FUNCTION) {
            return reject("non-function-declaration");
        }
        const auto& function = declaration->as.func;
        // Direct wrappers are a closed ABI shape. Reject modifiers that can
        // make semantic analysis rewrite the declaration before the owner
        // transaction commits (or change the host call contract).
        if (function.type_param_count != 0 || function.is_async ||
            function.is_async_wrapper || function.is_variadic || function.is_activity)
            return reject("unsupported-function-modifier");
        for (size_t parameter_index = 0; parameter_index < function.param_count;
             ++parameter_index) {
            if (function.params[parameter_index].is_variadic ||
                function.params[parameter_index].default_expr)
                return reject("unsupported-parameter-modifier");
        }
        if (!function.body || function.body->type != ASTStmtType::STMT_BLOCK ||
            function.body->as.block.count != 1) return reject("non-direct-body");
        ASTStmt* statement = function.body->as.block.statements[0];
        ASTExpr* expression = nullptr;
        if (statement->type == ASTStmtType::STMT_RETURN) expression = statement->as.return_stmt.value;
        else if (statement->type == ASTStmtType::STMT_EXPRESSION) expression = statement->as.expression.expr;
        else return reject("non-call-statement");
        if (!expression || expression->type != ASTExprType::EXPR_CALL ||
            !expression->as.call.callee ||
            expression->as.call.callee->type != ASTExprType::EXPR_IDENTIFIER) {
            return reject("non-direct-call");
        }
        const auto& callee = expression->as.call.callee->as.identifier;
        VJCompilerHostIdentity identity{};
        if (!imported_host_identity(callee.name, callee.length, &identity)) {
            return reject("callee-not-intrinsic");
        }
        const auto* contract = vj_compiler_host_contract(identity);
        if (!contract || contract->arity != function.param_count ||
            expression->as.call.arg_count != function.param_count) {
            return reject("signature-mismatch");
        }
        for (size_t argument_index = 0; argument_index < function.param_count; ++argument_index) {
            ASTExpr* argument = expression->as.call.arguments[argument_index];
            const ASTParam& parameter = function.params[argument_index];
            if (!argument || argument->type != ASTExprType::EXPR_IDENTIFIER ||
                !argument->as.identifier.name || !parameter.name ||
                argument->as.identifier.length != parameter.name_length ||
                std::memcmp(argument->as.identifier.name, parameter.name,
                            parameter.name_length) != 0) {
                return reject("argument-reordering-or-transformation");
            }
        }
        bindings.push_back({declaration, identity});
    }
    if (bindings.empty()) return reject("no-functions");

    // This path is an optimization of an already checked source module, not
    // a second type system. Validate the wrapper through the ordinary
    // semantic pipeline before mutating its AST or declaration catalogue.
    // That covers explicit parameter/return types, async and generic
    // modifiers, defaults, and the call/return shape against the canonical
    // host symbol type. A rejected candidate remains intact for the normal
    // source path.
    if (!semantic_analyze(analyzer, module->ast) || analyzer->has_errors)
        return reject("semantic-contract-mismatch");

    // Complete all fallible host lookups before changing the retained AST.
    // A failed lookup after import removal would leave a malformed module
    // that the caller could no longer safely send through normal analysis.
    for (const auto& binding : bindings) {
        const auto* contract = vj_compiler_host_contract(binding.identity);
        if (!contract) return reject("missing-contract");
        Symbol* host = symbol_table_lookup(analyzer->symbol_table, contract->name);
        if (!host || !host->type ||
            host->compiler_host_identity != static_cast<uint32_t>(binding.identity))
            return reject("host-symbol-unavailable");
        if (!binding.declaration->as.func.name ||
            binding.declaration->as.func.name_length == 0 ||
            binding.declaration->as.func.name_length >= 256)
            return reject("invalid-export-name");
        const std::string name(binding.declaration->as.func.name,
                               binding.declaration->as.func.name_length);
        Symbol* wrapper = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
        // A rejected ABI promotion must remain a normal source function. Do
        // not let semantic resolution's copied host identity hide its body
        // from source lowering; the imported host symbol is not modified.
        if (!wrapper || wrapper->declaration != binding.declaration || !wrapper->type ||
            !type_equal(wrapper->type, host->type) ||
            !analyzer->declarations.function(&binding.declaration->as.func))
            return reject("signature-contract-mismatch");
    }

    // Commit the local source-owner identity only after every lookup and
    // signature check succeeds. A rejected candidate remains retryable on the
    // ordinary source path with no half-applied capability mutation.
    for (const auto& binding : bindings) {
        const std::string name(binding.declaration->as.func.name,
                               binding.declaration->as.func.name_length);
        Symbol* wrapper = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
        if (wrapper && wrapper->declaration == binding.declaration &&
            binding.declaration->as.func.body)
            wrapper->compiler_host_identity = static_cast<uint32_t>(VJCompilerHostIdentity::None);
    }

    if (out_mutated) *out_mutated = true;
    // The direct owner publishes compiler capabilities, not the source
    // module's transient import/call graph.  Those facts point at the wrapper
    // declarations that are removed below; retaining them would make checked
    // graph admission observe edges outside the published program.
    analyzer->checked_module_edges.clear();
    analyzer->checked_call_facts.clear();
    analyzer->checked_call_fact_keys.clear();
    analyzer->checked_body_summaries.clear();

    // Imports are syntax for the wrapper's compiler-owned bindings. They are
    // not runtime edges of this package owner, so remove them from the
    // canonical declaration list before checked-graph admission as well.
    size_t retained_declarations = 0;
    for (size_t index = 0; index < module->ast->decl_count; ++index) {
        ASTDecl* declaration = module->ast->declarations[index];
        if (declaration && declaration->type == ASTDeclType::DECL_IMPORT) continue;
        module->ast->declarations[retained_declarations++] = declaration;
    }
    module->ast->decl_count = retained_declarations;

    for (const auto& binding : bindings) {
        ASTDecl* declaration = binding.declaration;
        const auto* contract = vj_compiler_host_contract(binding.identity);
        if (!contract) return reject("missing-contract");
        Symbol* host = symbol_table_lookup(analyzer->symbol_table, contract->name);
        if (!host || !host->type ||
            host->compiler_host_identity != static_cast<uint32_t>(binding.identity)) {
            return reject("host-symbol-unavailable");
        }
        if (!declaration->as.func.name || declaration->as.func.name_length == 0 ||
            declaration->as.func.name_length >= 256) return reject("invalid-export-name");
        char declaration_name[256];
        std::memcpy(declaration_name, declaration->as.func.name,
                    declaration->as.func.name_length);
        declaration_name[declaration->as.func.name_length] = '\0';
        Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, declaration_name);
        if (!symbol) {
            symbol = symbol_table_define(
                analyzer->symbol_table, declaration_name, SYMBOL_FUNCTION,
                SYMBOL_FLAG_EXPORTED | SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_PACKAGE_INDEXED,
                source_location_create(module->resolved_path, declaration->location.line,
                                       declaration->location.column, declaration->location.offset));
        }
        if (!symbol) return reject("wrapper-symbol-define");
        if (out_mutated) *out_mutated = true;
        symbol_set_type(symbol, host->type);
        symbol->compiler_host_identity = static_cast<uint32_t>(binding.identity);
        symbol->definition_owner = module;
        symbol->declaration = declaration;
        symbol->module_path = module->resolved_path;
        symbol->function_effects = host->function_effects;
        symbol_mark_initialized(symbol);
        declaration->as.func.body = nullptr;
        declaration->as.func.semantic_body_checked = true;
        if (!analyzer->declarations.collect_function(declaration, global, symbol)) {
            return reject("catalogue-collect");
        }
        auto* entry = analyzer->declarations.function(&declaration->as.func);
        if (!entry) return reject("catalogue-entry");
        entry->signature_resolved = true;
        entry->body_checked = true;
        entry->body_check_state =
            vj::semantic::SemanticDeclarationCatalogue::BodyCheckState::Complete;
    }

    analyzer->current_program = module->ast;
    analyzer->checked_module_program = module->ast;
    analyzer->analysis_complete = true;
    analyzer->has_errors = false;
    analyzer->error_count = 0;
    analyzer->warning_count = 0;
    analyzer->config.defer_function_bodies = false;
    module->function_bodies_deferred = false;
    module->semantic_interface_only = false;
    // The wrapper exports are replaced by authenticated compiler-owned host
    // identities. Retain no source import closure for checked-graph admission.
    module->ast->imports = nullptr;
    module->ast->import_count = 0;
    for (size_t pass = 0; pass < SEMANTIC_PASS_COUNT; ++pass) {
        analyzer->pass_results[pass].status = PASS_STATUS_COMPLETED;
        analyzer->pass_results[pass].error_count = 0;
        analyzer->pass_results[pass].warning_count = 0;
        analyzer->pass_results[pass].duration_ns = 0;
    }
    return true;
}

static bool module_loader_analyze_parsed_source(VJModuleLoader* loader, VJModule* module) {
    if (!loader || !module || !module->ast || !module->arena) {
        return false;
    }
    // Parse-only discovery temporarily marks retained modules as deferred.
    // Semantic admission must publish the current loader policy, otherwise a
    // fully checked owner remains permanently tagged as lazy and the checked
    // compilation graph rejects it.
    module->function_bodies_deferred = loader->defer_function_bodies;
    // A recursive import of this module while its body is being checked must
    // see LOADING even though the syntax has already been retained.
    module->status = MODULE_STATUS_LOADING;
    bool const profile = std::getenv("VJ_SOURCE_INTERFACE_PROFILE") != nullptr;
    using ProfileClock = std::chrono::steady_clock;
    struct PackagePhaseTimer final {
        vj::PackageCompilationSession* session;
        const char* phase;
        ProfileClock::time_point started;
        bool active = true;
        void stop() noexcept {
            if (!active) return;
            active = false;
            if (session && phase) {
                session->trace_phase(phase, std::chrono::duration<double, std::milli>(
                    ProfileClock::now() - started).count());
            }
        }
        ~PackagePhaseTimer() {
            stop();
        }
    } total_phase{
        loader->package_compilation_active ? loader->package_session : nullptr,
        "cpp.package-admission.semantic.total", ProfileClock::now()};
    auto const setup_started = profile ? ProfileClock::now() : ProfileClock::time_point{};
    Arena* module_arena = module->arena;
    PackagePhaseTimer setup_phase{
        loader->package_compilation_active ? loader->package_session : nullptr,
        "cpp.package-admission.semantic.setup", ProfileClock::now()};
    Preprocessor* pp = preprocessor_create(module_arena);
    if (pp) {
        preprocessor_add_predefined_macros(pp, module->resolved_path);
    }

    auto const preprocessor_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    TypeContext* type_ctx = loader->package_session &&
            loader->package_session->semantic_type_context()
        ? loader->package_session->semantic_type_context()
        : nullptr;
    if (!type_ctx) {
        type_ctx = static_cast<TypeContext*>(
            arena_alloc(module_arena, sizeof(TypeContext)));
        if (!type_ctx || !type_context_init(type_ctx, module_arena)) {
            loader->last_error = module_transition_to_error(
                module, "Could not initialize parsed module type context");
            return false;
        }
    }
    auto const types_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    SemanticAnalyzer* analyzer = module_loader_create_source_analyzer(loader, type_ctx, module_arena);
    if (!analyzer) {
        loader->last_error = module_transition_to_error(
            module, "Could not create parsed module semantic analyzer");
        return false;
    }
    if (!module_loader_package_owns_source(loader, module->resolved_path)) {
        analyzer->defer_import_binding = false;
    }
    analyzer->source_path = module->resolved_path;
    auto const analyzer_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    // The package root owns one immutable prelude. Dependency analyzers keep
    // private mutable scopes but resolve builtin names through that shared
    // view, matching the package-prelude model used by mature compilers.
    // Standalone and non-application modules still build their own catalogue.
    const bool shared_package_prelude =
        module_loader_package_owns_source(loader, module->resolved_path) &&
        loader->package_session && loader->package_session->prelude_view();
    if (shared_package_prelude) {
        analyzer->symbol_table->accepted_declarations =
            loader->package_session->prelude_view();
        if (!semantic_register_builtins(analyzer)) {
            loader->last_error = module_transition_to_error(
                module, "Could not register parsed module builtins");
            return false;
        }
    } else if (!semantic_register_builtins(analyzer)) {
        loader->last_error = module_transition_to_error(
            module, "Could not register parsed module builtins");
        return false;
    }
    auto const builtin_registration_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    const bool publish_package_host_contracts = !shared_package_prelude ||
        !loader->package_session->semantic_owner()->compiler_hosts_published();
    if (publish_package_host_contracts) {
        vj::semantic::semantic_publish_compiler_host_contracts(analyzer);
        if (shared_package_prelude)
            loader->package_session->semantic_owner()->mark_compiler_hosts_published();
    }
    if (shared_package_prelude)
        loader->package_session->register_prelude_owner(analyzer);
    auto const host_contracts_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    auto const builtins_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    if (pp) {
        Type* any_type = type_any(type_ctx);
        for (size_t index = 0; index < pp->macro_capacity; ++index) {
            if (!pp->macros[index] || !pp->macros[index]->name) {
                continue;
            }
            SourceLocation const macro_loc = source_location_create(
                module->resolved_path, pp->macros[index]->line, 1, 0);
            Symbol* macro_symbol = symbol_table_define(
                analyzer->symbol_table, pp->macros[index]->name,
                pp->macros[index]->is_function_like ? SYMBOL_FUNCTION : SYMBOL_VARIABLE,
                SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, macro_loc);
            if (macro_symbol) {
                symbol_mark_initialized(macro_symbol);
                macro_symbol->type = any_type;
            }
        }
    }
    analyzer->source_path = module->resolved_path;
    analyzer->config.defer_function_bodies = loader->defer_function_bodies;
    if (!module_loader_package_owns_source(loader, module->resolved_path)) {
        // The package two-phase body boundary applies only to application
        // modules. Authenticated stdlib and intrinsic providers retain their
        // complete-owner contract.
        analyzer->config.defer_function_bodies = false;
        module->function_bodies_deferred = false;
    }

    auto const setup_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    setup_phase.stop();
    PackagePhaseTimer analysis_phase{
        loader->package_compilation_active ? loader->package_session : nullptr,
        "cpp.package-admission.semantic.analyze", ProfileClock::now()};
    if (profile) {
        auto elapsed_ms = [](auto from, auto to) {
            return std::chrono::duration<double, std::milli>(to - from).count();
        };
        std::fprintf(stderr,
                     "[VJ_SOURCE_INTERFACE_SETUP_PROFILE] module=%s preprocessor_ms=%.3f types_ms=%.3f analyzer_ms=%.3f builtin_registration_ms=%.3f host_contract_ms=%.3f macros_ms=%.3f\n",
                     module->resolved_path ? module->resolved_path : "<unknown>",
                     elapsed_ms(setup_started, preprocessor_finished),
                     elapsed_ms(preprocessor_finished, types_finished),
                     elapsed_ms(types_finished, analyzer_finished),
                     elapsed_ms(analyzer_finished, builtin_registration_finished),
                     elapsed_ms(builtin_registration_finished, host_contracts_finished),
                     elapsed_ms(builtins_finished, setup_finished));
    }
    auto const analysis_started = profile ? ProfileClock::now() : ProfileClock::time_point{};
    bool owner_mutated = false;
    bool intrinsic_owner = module_loader_publish_intrinsic_owner(
        loader, module, analyzer, &owner_mutated);
    bool stdlib_owner = !intrinsic_owner && !owner_mutated &&
        !std::getenv("VJ_PACKAGE_ALL_FUNCTIONS") &&
        module_loader_publish_direct_stdlib_owner(loader, module, analyzer, &owner_mutated);
    if (owner_mutated && !intrinsic_owner && !stdlib_owner) {
        loader->last_error = module_transition_to_error(
            module, "Compiler-owned module publication failed after mutation");
        return false;
    }
    bool semantic_ok = intrinsic_owner || stdlib_owner ||
        (!analyzer->has_errors &&
         (analyzer->analysis_complete || semantic_analyze(analyzer, module->ast)));
    auto const analysis_finished = profile ? ProfileClock::now() : ProfileClock::time_point{};
    analysis_phase.stop();
    if (profile) {
        for (int pass_index = 0; pass_index < SEMANTIC_PASS_COUNT; ++pass_index) {
            const PassResult& pass = analyzer->pass_results[pass_index];
            std::fprintf(stderr,
                         "[VJ_SOURCE_INTERFACE_PASS_PROFILE] module=%s pass=%s ms=%.3f\n",
                         module->resolved_path ? module->resolved_path : "<unknown>",
                         semantic_pass_type_name(static_cast<SemanticPassType>(pass_index)),
                         static_cast<double>(pass.duration_ns) / 1000000.0);
        }
    }
    const SemanticError* first_error = semantic_first_error(analyzer);
    if (!semantic_ok || analyzer->has_errors) {
        module_capture_semantic_diagnostics(module, analyzer);
        const char* semantic_error =
            (first_error && first_error->message && first_error->message[0] != '\0')
                ? first_error->message
                : "Semantic error";
        char diagnostic[1024];
        const char* diagnostic_path = first_error && first_error->file_path
                                          ? first_error->file_path
                                          : module->resolved_path;
        if (first_error && diagnostic_path && first_error->line > 0) {
            snprintf(diagnostic, sizeof(diagnostic), "%s:%u:%u: %s",
                     diagnostic_path, first_error->line, first_error->column,
                     semantic_error);
            loader->last_error = module_transition_to_error(module, diagnostic);
        } else {
            loader->last_error = module_transition_to_error(module, semantic_error);
        }
        return false;
    }

    PackagePhaseTimer publication_phase{
        loader->package_compilation_active ? loader->package_session : nullptr,
        "cpp.package-admission.semantic.publish", ProfileClock::now()};
    auto const publication_started = profile ? ProfileClock::now() : ProfileClock::time_point{};
    module_mark_semantic_bound(module, analyzer->symbol_table);
    module->semantic_analyzer = analyzer;
    if (!module_finalize_loaded_state(module, module_arena) ||
        !module_is_ready_for_semantic_reuse(module)) {
        loader->last_error = module_transition_to_error(
            module, module->error_message ? module->error_message
                                          : "Parsed module finalization failed");
        return false;
    }
    module->semantic_signatures_validated = true;
    if (intrinsic_owner || stdlib_owner) analyzer->checked_export_program = module->ast;
    module_loader_invalidate_cli_entry_for_module(loader, module);
    module_loader_clear_error(loader);
    if (profile) {
        auto const publication_finished = ProfileClock::now();
        auto milliseconds = [](auto begin, auto end) {
            return std::chrono::duration<double, std::milli>(end - begin).count();
        };
        std::fprintf(stderr,
                     "[VJ_SOURCE_INTERFACE_ANALYZE_PROFILE] module=%s setup_ms=%.3f "
                     "semantic_ms=%.3f publication_ms=%.3f total_ms=%.3f\n",
                     module->resolved_path ? module->resolved_path : "<unknown>",
                     milliseconds(setup_started, setup_finished),
                     milliseconds(analysis_started, analysis_finished),
                     milliseconds(publication_started, publication_finished),
                     milliseconds(setup_started, publication_finished));
    }
    return true;
}

static VJModule* module_loader_load_impl(VJModuleLoader* loader, const char* module_path,
                                        const char* from_path,
                                        const char* resolved_path_override) {
    if (!loader || !module_path) return nullptr;
    module_loader_debug_log(loader, "load.begin", module_path, from_path, nullptr);
    const char* profile_module = std::getenv("VJ_MODULE_LOAD_PROFILE_MODULE");
    const bool profile_load = profile_module && from_path &&
                              std::strstr(from_path, profile_module) != nullptr;
    const auto profile_started = profile_load ? std::chrono::steady_clock::now()
                                              : std::chrono::steady_clock::time_point{};

    // Resolve the module path through the loader-lifetime cache.  The loader
    // configuration and import roots are immutable for a run, so repeating
    // package probing, filesystem existence checks, and realpath work for the
    // same import edge only adds cold-start cost without changing ownership.
    char resolved_path[1024];
    if (resolved_path_override) {
        const size_t resolved_length = strlen(resolved_path_override);
        if (resolved_length == 0 || resolved_length >= sizeof(resolved_path)) {
            loader->last_error = "Invalid canonical module path";
            return nullptr;
        }
        memcpy(resolved_path, resolved_path_override, resolved_length + 1);
    } else {
        if (!module_loader_resolve_cache_key(loader, module_path, from_path,
                                             resolved_path, sizeof(resolved_path))) {
            loader->last_error = "Could not resolve module path";
            return nullptr;
        }
    }
    const auto resolved_at = profile_load ? std::chrono::steady_clock::now()
                                          : std::chrono::steady_clock::time_point{};

    // Check for self-import edge case
    if (from_path && module_loader_paths_share_cache_key(loader, resolved_path, from_path)) {
        loader->last_error = "Module cannot import itself";
        return nullptr;
    }
    const auto self_check_at = profile_load ? std::chrono::steady_clock::now()
                                            : std::chrono::steady_clock::time_point{};

    // Check cache first
    VJModule* cached = module_cache_get(loader->cache, resolved_path);
    if (profile_load) {
        const auto cached_at = std::chrono::steady_clock::now();
        const auto to_ms = [](auto begin, auto end) {
            return std::chrono::duration<double, std::milli>(end - begin).count();
        };
        std::fprintf(stderr,
                     "[VJ_MODULE_LOAD_PROFILE] importer=%s import=%s resolved=%d "
                     "resolve_ms=%.3f self_check_ms=%.3f cache_lookup_ms=%.3f "
                     "hit=%d status=%d compile_phase=%d interface_only=%d\n",
                     from_path, module_path, resolved_path[0] != '\0',
                     to_ms(profile_started, resolved_at), to_ms(resolved_at, self_check_at),
                     to_ms(self_check_at, cached_at), cached != nullptr,
                     cached ? static_cast<int>(cached->status) : -1,
                     cached ? static_cast<int>(cached->compile_phase) : -1,
                     cached && cached->semantic_interface_only);
    }
    if (!cached) {
        // A worker-local cache may intentionally be empty while its loader
        // shares an authenticated source-owned implementation graph.  Reuse
        // that graph before considering filesystem fallback; this keeps
        // imported IR dependencies on the same hydrated ownership path as the
        // target module.
        VJModule* implementation = module_loader_get_source_implementation(
            loader, resolved_path);
        if (implementation) {
            module_loader_clear_error(loader);
            module_loader_debug_log(loader, "load.source-implementation-hit", resolved_path,
                                    from_path, implementation);
            return implementation;
        }
    }
    if (loader->read_only_view) {
        if (cached && module_is_ready_for_ir_reuse(cached)) {
            module_loader_clear_error(loader);
            return cached;
        }
        loader->last_error = "Read-only module view cannot load or mutate a module";
        return nullptr;
    }
    if (cached) {
        module_loader_debug_log(loader, "load.cache-hit", resolved_path, from_path, cached);
        if (cached->status == MODULE_STATUS_LOADING) {
            loader->last_error = "Circular dependency detected";
            return nullptr;
        }
        if (cached->status == MODULE_STATUS_ERROR) {
            if (from_path && from_path[0] != '\0') {
                loader->last_error = cached->error_message ? cached->error_message
                                                           : "Failed to load module";
                return nullptr;
            }
            if (!loader->allow_filesystem_fallback) {
                loader->last_error = "Filesystem module fallback is disabled";
                return nullptr;
            }
            // A cached error entry is loader-owned evidence for the last failed
            // attempt, but it is not the permanent owner if the canonical source
            // file now exists and can be rebuilt. Re-enter the source-load lane
            // so the same cache key can transition back to a ready module.
            size_t source_length = 0;
            std::string read_error;
            char* source = module_read_resolved_source(resolved_path, &source_length, &read_error);
            if (!source) {
                loader->last_error = string_dup(loader->arena, read_error.c_str(), read_error.size());
                if (!loader->last_error) loader->last_error = "Could not read module source";
                return nullptr;
            }

            if (!loader_push_loading(loader, resolved_path)) {
                vj_heap_free(source);
                return nullptr;
            }

            VJModule* reloaded =
                module_loader_load_source(loader, source, source_length, resolved_path);
            vj_heap_free(source);
            loader_pop_loading(loader);

            if (reloaded) {
                module_loader_clear_error(loader);
                return reloaded;
            }

            return nullptr;
        }
        if (cached->compile_phase == MODULE_COMPILE_PHASE_PARSED) {
            if (loader->parse_only) {
                module_loader_clear_error(loader);
                return cached;
            }
            if (module_loader_analyze_parsed_source(loader, cached)) {
                module_loader_debug_log(loader, "load.parsed-interface-ready", resolved_path,
                                        from_path, cached);
                return cached;
            }
            return nullptr;
        }
        if (!module_is_ready_for_semantic_reuse(cached)) {
            // A stale parse/semantic-bound cache entry is not a terminal owner.
            // Re-enter the canonical source-load lane instead of letting the
            // incomplete cached state permanently block later imports.
            cached = nullptr;
        }
        if (cached) {
            module_loader_clear_error(loader);
            module_loader_debug_log(loader, "load.return-cached", resolved_path, from_path,
                                    cached);
            return cached;
        }
    }

    // A source hydration loader owns the requested root's AST and symbols.
    // Reuse interface declarations only when they are present in an accepted
    // semantic loader; genuine misses compile from source in the hydration
    // loader so the type owner and body share one semantic identity.
    if (from_path && loader->interface_loader) {
        VJModule* interface_module = module_loader_get_semantic_ready_module(
            loader->interface_loader, resolved_path);
        if (interface_module && interface_module->semantic_interface_only) {
            module_loader_clear_error(loader);
            module_loader_debug_log(loader, "load.interface-hit", resolved_path,
                                    from_path, interface_module);
            return interface_module;
        }
    }

    // Check for circular dependency
    if (!loader->allow_filesystem_fallback) {
        loader->last_error = "Filesystem module fallback is disabled";
        return nullptr;
    }
    if (!loader_push_loading(loader, resolved_path)) {
        return nullptr;
    }

    // Read file
    size_t source_length = 0;
    std::string read_error;
    char* source = module_read_resolved_source(resolved_path, &source_length, &read_error);
    if (!source) {
        loader_pop_loading(loader);
        loader->last_error = string_dup(loader->arena, read_error.c_str(), read_error.size());
        if (!loader->last_error) loader->last_error = "Could not read module file";
        return nullptr;
    }

    // Create module
    VJModule* module = module_loader_load_source(loader, source, source_length,
                                                  resolved_path);

    vj_heap_free(source);
    loader_pop_loading(loader);

    if (module) {
        module_loader_clear_error(loader);
        module_loader_debug_log(loader, "load.success", resolved_path, from_path, module);
    }

    return module;
}

VJModule* module_loader_load(VJModuleLoader* loader, const char* module_path,
                             const char* from_path) {
    return module_loader_load_impl(loader, module_path, from_path, nullptr);
}

VJModule* module_loader_load_resolved(VJModuleLoader* loader,
                                      const char* canonical_module_path) {
    return module_loader_load_impl(loader, canonical_module_path, nullptr,
                                   canonical_module_path);
}

VJModule* module_loader_admit_parsed_module(VJModuleLoader* loader, VJModule* module) {
    if (!loader || !module || !module->ast || !module->arena) {
        if (loader) loader->last_error = "Invalid package module admission state";
        return nullptr;
    }
    // Package admission is the single owner publication boundary.  A loader
    // configured for deferred bodies would create an interface-only owner,
    // spend time on a partial semantic pass, and only then fail the
    // body-complete check below.  Reject that policy before touching the
    // retained AST so callers cannot accidentally reintroduce the old
    // declaration-first/materialize-later path.
    if (loader->defer_function_bodies) {
        loader->last_error = "Package module admission requires complete body analysis policy";
        return nullptr;
    }
    if (module->status == MODULE_STATUS_ERROR || module->status == MODULE_STATUS_LOADING) {
        loader->last_error = module->error_message
            ? module->error_message : "Package module is not admissible";
        return nullptr;
    }
    if (module_is_body_complete_owner(module)) {
        // A complete module is reusable only inside the package transaction
        // that authenticated its semantic owner. A standalone or foreign
        // package owner may have the same source path but carries a different
        // prelude, TypeContext, import identity and checked declaration set.
        // Treating it as this package's owner would silently cross the
        // semantic ownership boundary.
        if (!loader->package_compilation_active || !loader->package_session ||
            !module->semantic_analyzer ||
            module->semantic_analyzer->package_session != loader->package_session ||
            module->semantic_analyzer->type_ctx !=
                loader->package_session->semantic_type_context()) {
            loader->last_error = "Package module owner belongs to a different semantic package";
            return nullptr;
        }
        module_loader_clear_error(loader);
        return module;
    }
    // An authenticated semantic interface is a declaration owner, not an
    // executable package owner.  Package admission must perform the one
    // canonical ownership transition here instead of treating the finalized
    // interface as a parsed source module (or silently attaching a foreign
    // executable owner).  Hydration uses the same loader/cache identity, so
    // module_cache_add replaces the interface view with the source owner and
    // all later package indexes observe one canonical body-complete module.
    if (module->semantic_interface_only && module->resolved_path &&
        module->resolved_path[0] != '\0') {
        if (!loader->allow_filesystem_fallback) {
            loader->last_error = "Package interface owner requires source hydration";
            return nullptr;
        }
        size_t source_length = 0;
        std::string read_error;
        char* source = module_read_resolved_source(
            module->resolved_path, &source_length, &read_error);
        if (!source) {
            loader->last_error = string_dup(loader->arena, read_error.c_str(), read_error.size());
            if (!loader->last_error) loader->last_error = "Could not read package interface source";
            return nullptr;
        }
        if (!loader_push_loading(loader, module->resolved_path)) {
            vj_heap_free(source);
            return nullptr;
        }
        VJModule* hydrated = module_loader_load_source(
            loader, source, source_length, module->resolved_path);
        vj_heap_free(source);
        loader_pop_loading(loader);
        if (hydrated && module_is_body_complete_owner(hydrated)) {
            module_loader_clear_error(loader);
            return hydrated;
        }
        if (loader->last_error == nullptr || loader->last_error[0] == '\0') {
            loader->last_error = "Package interface hydration did not publish a body-complete owner";
        }
        return nullptr;
    }
    if (module->compile_phase != MODULE_COMPILE_PHASE_PARSED) {
        loader->last_error = "Package module is not retained in parsed state";
        return nullptr;
    }
    if (!module_loader_analyze_parsed_source(loader, module)) return nullptr;
    if (!module_is_body_complete_owner(module)) {
        loader->last_error = "Package module admission did not publish a complete body owner";
        return nullptr;
    }
    return module;
}

VJModule* module_loader_load_source(VJModuleLoader* loader, const char* source,
                                    size_t source_length, const char* virtual_path) {
    if (!loader || !source || loader->read_only_view) return nullptr;
    module_loader_debug_log(loader, "load_source.begin", virtual_path, nullptr, nullptr);
    const bool profile = module_load_profile_enabled();
    const auto load_started = std::chrono::steady_clock::now();

    // Create a new arena for this module
    Arena* module_arena = arena_create(static_cast<size_t>(16) * 1024);
    if (!module_arena) {
        loader->last_error = "Could not create module arena";
        return nullptr;
    }

    // Create module
    const char* name = nullptr;
    size_t name_len = 0;
    module_name_from_path(virtual_path, &name, &name_len);

    VJModule* module = module_create(module_arena, name, name_len,
                                     virtual_path, strlen(virtual_path));
    if (!module) {
        arena_destroy(module_arena);
        loader->last_error = "Could not create module";
        return nullptr;
    }

    if (!module_loader_own_module(loader, module, module_arena)) {
        module_free(module);
        arena_destroy(module_arena);
        loader->last_error = "Could not register module ownership";
        return nullptr;
    }

    module->resolved_path = string_dup(module_arena, virtual_path, strlen(virtual_path));
    module->resolved_path_length = strlen(virtual_path);
    module->source = string_dup(module_arena, source, source_length);
    module->source_length = source_length;
    module->function_bodies_deferred = loader->defer_function_bodies;
    module_mark_loading(module);

    // Add to cache early (for circular dependency detection)
    module_cache_add(loader->cache, module);
    module_loader_invalidate_cli_entry_for_module(loader, module);
    module_loader_debug_log(loader, "load_source.cached-loading", virtual_path, nullptr, module);

    Preprocessor* pp = preprocessor_create(module_arena);
    if (pp) {
        preprocessor_add_predefined_macros(pp, module->resolved_path);
    }
    const auto parse_started = std::chrono::steady_clock::now();
    auto parser_session =
        vj::parser::ParserSessionGuard::create(module->source, module_arena, pp);
    // Virtual/in-memory overlays (including editor buffers) must not spam
    // stderr during sibling loads; callers already observe parser errors.
    if (parser_session) {
        parser_session->set_suppress_diagnostics(true);
    }
    ASTProgram* ast = parser_session ? parser_session->parse_program() : nullptr;
    const double parse_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - parse_started).count();

    if (loader->parse_only && std::getenv("VJ_SOURCE_INTERFACE_PROFILE")) {
        std::fprintf(stderr, "[VJ_SOURCE_INTERFACE_PROFILE] parse path=%s bytes=%zu ms=%.3f\n",
                     virtual_path ? virtual_path : "<unknown>", source_length, parse_ms);
    }

    if (!parser_session || parser_session->has_errors() || !ast) {
        if (parser_session && module_loader_debug_enabled()) {
            const vj::parser::ParserDiagnosticView diagnostic =
                parser_session->diagnostic();
            FILE* log = fopen("/tmp/vj-module-load.log", "a");
            if (log) {
                fprintf(log,
                        "[module-parse-diagnostic] path=%s line=%zu column=%zu errors=%d message=%.*s\n",
                        virtual_path ? virtual_path : "<unknown>",
                        diagnostic.location.line, diagnostic.location.column,
                        parser_session->error_count(),
                        static_cast<int>(diagnostic.message.size()),
                        diagnostic.message.empty() ? "<no diagnostic>"
                                                   : diagnostic.message.data());
                fclose(log);
            }
        }
        loader->last_error = module_transition_to_error(module, "Parse error");
        module_loader_debug_log(loader, "load_source.parse-error", virtual_path, nullptr, module);
        return nullptr;
    }

    module_mark_parsed(module, ast);

    if (loader->parse_only) {
        // Graph discovery owns syntax only. Do not manufacture provisional
        // exported types or finalize re-exports before dependency checking.
        // UNLOADED distinguishes retained syntax from an active semantic load;
        // compile_phase remains PARSED and permits subsequent checked admission.
        module->status = MODULE_STATUS_UNLOADED;
        module_loader_clear_error(loader);
        return module;
    }

    TypeContext* type_ctx = loader->package_session &&
            loader->package_session->semantic_type_context()
        ? loader->package_session->semantic_type_context()
        : nullptr;
    if (!type_ctx) {
        type_ctx = static_cast<TypeContext*>(arena_alloc(module_arena, sizeof(TypeContext)));
        if (!type_ctx) {
            loader->last_error =
                module_transition_to_error(module, "Could not allocate module type context");
            return nullptr;
        }
        if (!type_context_init(type_ctx, module_arena)) {
            loader->last_error =
                module_transition_to_error(module, "Could not initialize module type context");
            return nullptr;
        }
    }

    SemanticAnalyzer* analyzer = module_loader_create_source_analyzer(loader, type_ctx, module_arena);
    if (!analyzer) {
        loader->last_error =
            module_transition_to_error(module, "Could not create module semantic analyzer");
        return nullptr;
    }
    if (!module_loader_package_owns_source(loader, module->resolved_path)) {
        analyzer->defer_import_binding = false;
    }
    analyzer->source_path = module->resolved_path;

    if (!semantic_register_builtins(analyzer)) {
        loader->last_error =
            module_transition_to_error(module, "Could not register module builtins");
        return nullptr;
    }
    vj::semantic::semantic_publish_compiler_host_contracts(analyzer);
    if (pp) {
        Type* any_type = type_any(type_ctx);
        for (size_t m = 0; m < pp->macro_capacity; m++) {
            if (pp->macros[m] && pp->macros[m]->name) {
                SourceLocation const macro_loc =
                    source_location_create(module->resolved_path, pp->macros[m]->line, 1, 0);
                Symbol* msym = symbol_table_define(
                    analyzer->symbol_table, pp->macros[m]->name,
                    pp->macros[m]->is_function_like ? SYMBOL_FUNCTION : SYMBOL_VARIABLE,
                    SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, macro_loc);
                if (msym) {
                    symbol_mark_initialized(msym);
                    msym->type = any_type;
                }
            }
        }
    }
    analyzer->source_path = module->resolved_path;
    analyzer->config.defer_function_bodies = loader->defer_function_bodies;
    if (!module_loader_package_owns_source(loader, module->resolved_path)) {
        analyzer->config.defer_function_bodies = false;
        module->function_bodies_deferred = false;
    }

    const auto semantic_started = std::chrono::steady_clock::now();
    bool semantic_ok = false;
    bool intrinsic_owner = false;
    bool stdlib_owner = false;
    bool interface_bound_without_reanalysis = false;
    // Package admission owns one body-complete semantic transaction.  An
    // interface loader may still serve the standalone hydration lane, but it
    // must never redirect a package owner into deferred body materialization.
    // That path re-traverses the program and creates a second semantic owner;
    // package imports therefore use the normal complete analysis below.
    if (loader->interface_loader && loader->interface_loader != loader &&
        loader->defer_function_bodies) {
        VJModule* interface_module = module_loader_get_semantic_ready_module(
            loader->interface_loader, virtual_path);
        // A shallow interface for the same path has only placeholder types,
        // so it cannot seed its own implementation symbols. A finalized
        // semantic owner has complete declaration types and can be cloned
        // while this hydration module retains its source AST for lazy bodies.
        const bool is_same_module_interface =
            interface_module && interface_module->resolved_path &&
            virtual_path &&
            module_paths_share_cache_key(interface_module->resolved_path, virtual_path);
        if (interface_module &&
            (!is_same_module_interface || !interface_module->semantic_interface_only)) {
            interface_bound_without_reanalysis =
                module_bind_source_declarations_to_interface(
                    loader, module, analyzer, interface_module);
            semantic_ok = interface_bound_without_reanalysis;
        }
    }
    if (!interface_bound_without_reanalysis) {
        bool owner_mutated = false;
        intrinsic_owner = module_loader_publish_intrinsic_owner(
            loader, module, analyzer, &owner_mutated);
        stdlib_owner = !intrinsic_owner && !owner_mutated &&
            !std::getenv("VJ_PACKAGE_ALL_FUNCTIONS") &&
            module_loader_publish_direct_stdlib_owner(
                loader, module, analyzer, &owner_mutated);
        if (owner_mutated && !intrinsic_owner && !stdlib_owner) {
            loader->last_error = module_transition_to_error(
                module, "Compiler-owned module publication failed after mutation");
            return nullptr;
        }
        if (intrinsic_owner || stdlib_owner) {
            semantic_ok = true;
        } else if (analyzer->has_errors) {
            semantic_ok = false;
        } else if (analyzer->analysis_complete) {
            semantic_ok = true;
        } else {
            semantic_ok = semantic_analyze(analyzer, ast);
            if (analyzer->config.enable_profiling) {
                for (int pass = 0; pass < SEMANTIC_PASS_COUNT; ++pass) {
                    const auto& stats = analyzer->stats.pass_stats[pass];
                    std::fprintf(stderr,
                                 "[semantic-pass] source=%s pass=%s ms=%.3f\n",
                                 module->resolved_path ? module->resolved_path : "<unknown>",
                                 semantic_pass_type_name(static_cast<SemanticPassType>(pass)),
                                 static_cast<double>(stats.duration_ns) / 1000000.0);
                }
            }
        }
    }
    const double semantic_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - semantic_started).count();

    const SemanticError* first_error = semantic_first_error(analyzer);
    if (!semantic_ok || analyzer->has_errors) {
        module_capture_semantic_diagnostics(module, analyzer);
        const char* semantic_error =
            (first_error && first_error->message && first_error->message[0] != '\0')
                ? first_error->message
                : "Semantic error";
        char diagnostic[1024];
        const char* diagnostic_path = first_error && first_error->file_path
                                          ? first_error->file_path
                                          : module->resolved_path;
        if (first_error && diagnostic_path && first_error->line > 0) {
            snprintf(diagnostic, sizeof(diagnostic), "%s:%u:%u: %s",
                     diagnostic_path, first_error->line, first_error->column,
                     semantic_error);
            loader->last_error = module_transition_to_error(module, diagnostic);
        } else {
            loader->last_error = module_transition_to_error(module, semantic_error);
        }
        module_loader_debug_log(loader, "load_source.semantic-error", virtual_path, nullptr,
                                module);
        return nullptr;
    }

    module_mark_semantic_bound(module, analyzer->symbol_table);
    module->semantic_analyzer = analyzer;

    if (!module_finalize_loaded_state(module, module_arena)) {
        loader->last_error = module_transition_to_error(
            module, module->error_message ? module->error_message
                                          : "Module export finalization failed");
        return nullptr;
    }
    if (!module_is_ready_for_ir_reuse(module)) {
        loader->last_error =
            module_transition_to_error(module, "Module did not reach finalized loader state");
        return nullptr;
    }
    if (intrinsic_owner || stdlib_owner) analyzer->checked_export_program = module->ast;

    module_loader_invalidate_cli_entry_for_module(loader, module);
    module_loader_clear_error(loader);
    module_loader_debug_log(loader, "load_source.ready", virtual_path, nullptr, module);
    if (profile) {
        const double total_ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - load_started).count();
        std::fprintf(stderr,
                     "[VJ_MODULE_LOAD_PROFILE] path=%s bytes=%zu parse_ms=%.3f "
                     "semantic_ms=%.3f total_ms=%.3f deferred=%d\n",
                     virtual_path ? virtual_path : "<unknown>", source_length, parse_ms,
                     semantic_ms, total_ms, loader->defer_function_bodies ? 1 : 0);
        for (size_t pass = 0; pass < SEMANTIC_PASS_COUNT; ++pass) {
            const double pass_ms = static_cast<double>(analyzer->stats.pass_stats[pass].duration_ns) /
                                   1000000.0;
            if (pass_ms > 0.001) {
                std::fprintf(stderr,
                             "[VJ_MODULE_LOAD_PROFILE] path=%s pass=%zu pass_ms=%.3f "
                             "decls=%zu stmts=%zu exprs=%zu\n",
                             virtual_path ? virtual_path : "<unknown>", pass, pass_ms,
                             analyzer->stats.pass_stats[pass].declarations_processed,
                             analyzer->stats.pass_stats[pass].statements_checked,
                             analyzer->stats.pass_stats[pass].expressions_checked);
            }
        }
    }
    return module;
}

VJModule* module_loader_register_cli_module(VJModuleLoader* loader, const char* module_path,
                                            ASTProgram* ast, void* semantic_symbol_table,
                                            SemanticAnalyzer* source_owner) {
    if (!loader || loader->read_only_view || !loader->cache || !module_path || !ast ||
        !semantic_symbol_table) {
        if (loader) {
            loader->last_error = "Invalid CLI module registration";
        }
        return nullptr;
    }

    if (source_owner && (source_owner->current_program != ast ||
        source_owner->symbol_table != semantic_symbol_table ||
        !source_owner->analysis_complete || source_owner->has_errors ||
        source_owner->checked_export_program != ast)) {
        loader->last_error = "CLI module registration requires its checked source owner";
        return nullptr;
    }

    char canonical_path[1024];
    if (!module_loader_resolve_cache_key(loader, module_path, nullptr, canonical_path,
                                         sizeof(canonical_path))) {
        loader->last_error = "Could not normalize module path";
        return nullptr;
    }

    VJModule* cached = module_cache_get(loader->cache, canonical_path);
    if (cached) {
        if (cached->status == MODULE_STATUS_LOADING) {
            loader->last_error = "Cannot register module while it is still loading";
            return nullptr;
        }

        const bool cached_matches_current_cli_owner =
            cached->ast == ast && cached->semantic_symbol_table == semantic_symbol_table &&
            cached->semantic_analyzer == source_owner;
        const bool cached_is_finalized_ready = module_is_ready_for_ir_reuse(cached);
        if (!cached_matches_current_cli_owner || !cached_is_finalized_ready) {
            module_reset_cached_build_state(cached);
            cached->ast = ast;
            cached->semantic_symbol_table = semantic_symbol_table;
        } else {
            if (!cached->ast) {
                cached->ast = ast;
            }
            if (!cached->semantic_symbol_table) {
                cached->semantic_symbol_table = semantic_symbol_table;
            }
        }
        // The cached module may have been populated by a different semantic
        // loader than the current CLI loader. Preserve the module-local
        // provenance so lazy bytecode compilation does not reload an already
        // hydrated implementation merely because the entry loader defers
        // unrelated bodies.
        cached->function_bodies_deferred = loader->defer_function_bodies;

        cached->semantic_analyzer = source_owner;
        const char* cli_error = nullptr;
        if (!(cached_matches_current_cli_owner && cached_is_finalized_ready) &&
            !module_prepare_cli_entry_for_ready_state(loader, cached,
                                                      cached->arena ? cached->arena : loader->arena,
                                                      cached->ast,
                                                      static_cast<SymbolTable*>(
                                                          cached->semantic_symbol_table),
                                                      &cli_error)) {
            loader->last_error = module_transition_to_error(
                cached,
                cli_error ? cli_error : "CLI module did not reach finalized loader state");
            return nullptr;
        }
        loader->cli_entry_path = string_dup(loader->arena, canonical_path, strlen(canonical_path));
        loader->cli_entry_ast = ast;
        loader->cli_entry_symbol_table = semantic_symbol_table;
        module_loader_clear_error(loader);
        return cached;
    }

    const char* name = nullptr;
    size_t name_len = 0;
    module_name_from_path(canonical_path, &name, &name_len);

    VJModule* module =
        module_create(loader->arena, name, name_len, canonical_path, strlen(canonical_path));
    if (!module) {
        loader->last_error = "Could not create CLI module cache entry";
        return nullptr;
    }

    if (!module_loader_own_module(loader, module, nullptr)) {
        module_free(module);
        loader->last_error = "Could not register CLI module table ownership";
        return nullptr;
    }

    module->resolved_path = string_dup(loader->arena, canonical_path, strlen(canonical_path));
    module->resolved_path_length = strlen(canonical_path);
    module->function_bodies_deferred = loader->defer_function_bodies;
    module->semantic_analyzer = source_owner;
    const char* cli_error = nullptr;
    if (!module_prepare_cli_entry_for_ready_state(
            loader, module, loader->arena, ast,
            static_cast<SymbolTable*>(semantic_symbol_table), &cli_error)) {
        loader->last_error = module_transition_to_error(
            module, cli_error ? cli_error : "CLI module did not reach finalized loader state");
        return nullptr;
    }
    loader->cli_entry_path = string_dup(loader->arena, canonical_path, strlen(canonical_path));
    loader->cli_entry_ast = ast;
    loader->cli_entry_symbol_table = semantic_symbol_table;
    module_loader_clear_error(loader);

    module_cache_add(loader->cache, module);
    return module;
}

bool module_loader_bind_cached_import(VJModuleLoader* loader, const char* spelling,
                                      const char* importer, const char* snapshot_path) {
    if (!loader || !spelling || !importer || !snapshot_path || loader->read_only_view ||
        !module_cache_get(loader->cache, snapshot_path)) return false;
    auto* resolution = static_cast<VJModuleResolutionCache*>(loader->resolution_cache);
    if (!resolution) return false;
    const std::lock_guard lock(resolution->mutex);
    resolution->paths.insert_or_assign(module_resolution_cache_key(spelling, importer), snapshot_path);
    return true;
}

VJModule* module_loader_get_cached(VJModuleLoader* loader, const char* resolved_path) {
    if (!loader || !resolved_path) return nullptr;

    char canonical_path[1024];
    if (module_loader_resolve_cache_key(loader, resolved_path, nullptr, canonical_path,
                                        sizeof(canonical_path))) {
        return module_cache_get(loader->cache, canonical_path);
    }

    return module_cache_get(loader->cache, resolved_path);
}

VJModule* module_loader_get_ready_module(VJModuleLoader* loader, const char* resolved_path) {
    if (!loader || !resolved_path) {
        return nullptr;
    }

    char canonical_path[1024];
    if (!module_loader_resolve_cache_key(loader, resolved_path, nullptr, canonical_path,
                                         sizeof(canonical_path))) {
        return nullptr;
    }

    VJModule* module = module_cache_get(loader->cache, canonical_path);
    if (!module_is_ready_for_ir_reuse(module)) {
        return nullptr;
    }
    module_loader_clear_error(loader);
    return module;
}

VJModule* module_loader_get_semantic_ready_module(VJModuleLoader* loader,
                                                  const char* resolved_path) {
    if (!loader || !resolved_path) return nullptr;
    char canonical_path[1024];
    if (!module_loader_resolve_cache_key(loader, resolved_path, nullptr, canonical_path,
                                         sizeof(canonical_path))) {
        return nullptr;
    }
    VJModule* module = module_cache_get(loader->cache, canonical_path);
    if (!module_is_ready_for_semantic_reuse(module)) return nullptr;
    module_loader_clear_error(loader);
    return module;
}

VJModule* module_loader_get_definition_owner(VJModuleLoader* loader,
                                             const char* canonical_path) {
    if (!loader || !canonical_path || !canonical_path[0]) return nullptr;
    auto* implementations = static_cast<VJSourceImplementationMap*>(
        loader->source_implementation_map);
    if (implementations) {
        std::lock_guard<std::mutex> lock(implementations->mutex);
        auto found = implementations->modules.find(canonical_path);
        if (found != implementations->modules.end() &&
            module_is_ready_for_semantic_reuse(found->second)) return found->second;
    }
    VJModule* owner = static_cast<VJModule*>(
        hashtable_get(loader->cache->modules, canonical_path));
    // Package discovery can retain the loader's canonical path spelling while
    // a semantic-pack or source admission path stores the equivalent cache key
    // through a different normalization route. Resolve the owner by the cache
    // list before declaring a checked edge missing; this preserves one owner
    // and does not create or load a second module.
    if (!owner && loader->cache->module_list) {
        for (size_t index = 0; index < loader->cache->module_count; ++index) {
            VJModule* candidate = loader->cache->module_list[index];
            if (candidate && candidate->resolved_path &&
                module_paths_share_cache_key(candidate->resolved_path, canonical_path)) {
                owner = candidate;
                break;
            }
        }
    }
    return module_is_ready_for_semantic_reuse(owner) ? owner : nullptr;
}

bool module_loader_register_source_implementation(VJModuleLoader* loader, VJModule* module) {
    if (!loader || loader->read_only_view || !module || !module->resolved_path ||
        module->resolved_path[0] == '\0' || !module_is_ready_for_semantic_reuse(module)) {
        return false;
    }
    auto* implementations = static_cast<VJSourceImplementationMap*>(
        loader->source_implementation_map);
    if (!implementations) {
        return false;
    }

    std::lock_guard<std::mutex> lock(implementations->mutex);
    char cache_key[1024];
    if (module_cache_key(module->resolved_path, cache_key, sizeof(cache_key))) {
        implementations->modules[cache_key] = module;
    } else {
        implementations->modules[module->resolved_path] = module;
    }
    return true;
}

VJModule* module_loader_get_source_implementation(VJModuleLoader* loader,
                                                   const char* resolved_path) {
    if (!loader || !resolved_path || resolved_path[0] == '\0') {
        return nullptr;
    }

    auto* implementations = static_cast<VJSourceImplementationMap*>(
        loader->source_implementation_map);
    if (!implementations) {
        return nullptr;
    }

    std::lock_guard<std::mutex> lock(implementations->mutex);
    char cache_key[1024];
    const char* lookup_key = resolved_path;
    if (module_cache_key(resolved_path, cache_key, sizeof(cache_key))) {
        lookup_key = cache_key;
    }
    auto found = implementations->modules.find(lookup_key);
    if (found == implementations->modules.end() ||
        !module_is_ready_for_semantic_reuse(found->second)) {
        return nullptr;
    }
    return found->second;
}

VJModule* module_loader_wait_for_source_implementation(VJModuleLoader* loader,
                                                        const char* resolved_path) {
    if (!loader || !resolved_path || resolved_path[0] == '\0') {
        return nullptr;
    }
    auto* implementations = static_cast<VJSourceImplementationMap*>(
        loader->source_implementation_map);
    if (!implementations) {
        return nullptr;
    }

    char cache_key[1024];
    const char* lookup_key = resolved_path;
    if (module_cache_key(resolved_path, cache_key, sizeof(cache_key))) {
        lookup_key = cache_key;
    }
    std::unique_lock<std::mutex> lock(implementations->mutex);
    implementations->condition.wait(lock, [&implementations, lookup_key]() {
        return implementations->in_flight.find(lookup_key) == implementations->in_flight.end();
    });
    auto found = implementations->modules.find(lookup_key);
    if (found == implementations->modules.end() ||
        !module_is_ready_for_semantic_reuse(found->second)) {
        return nullptr;
    }
    return found->second;
}

void module_loader_share_source_implementation_map(VJModuleLoader* target,
                                                    const VJModuleLoader* source) {
    if (!target || !source || target == source ||
        target->source_implementation_map == source->source_implementation_map) {
        return;
    }
    delete static_cast<VJSourceImplementationMap*>(target->source_implementation_map);
    target->source_implementation_map = source->source_implementation_map;
}

bool module_loader_hydrate_source_implementations(VJModuleLoader* loader,
                                                   const char* const* module_paths,
                                                   size_t module_count,
                                                   size_t* hydrated_count_out) {
    if (hydrated_count_out) {
        *hydrated_count_out = 0;
    }
    if (!loader || loader->read_only_view || !loader->cache || !module_paths) {
        return false;
    }

    auto* implementations = static_cast<VJSourceImplementationMap*>(
        loader->source_implementation_map);
    if (!implementations) {
        return false;
    }

    struct WorkerResult {
        VJModuleLoader* loader = nullptr;
        Arena* arena = nullptr;
        VJModule* module = nullptr;
        std::string error;
    };
    std::vector<WorkerResult> results(module_count);
    std::vector<std::thread> workers;
    workers.reserve(module_count);

    for (size_t i = 0; i < module_count; ++i) {
        const char* path = module_paths[i];
        if (!path || path[0] == '\0') {
            continue;
        }
        if (module_loader_get_source_implementation(loader, path)) {
            continue;
        }

        auto* implementations = static_cast<VJSourceImplementationMap*>(
            loader->source_implementation_map);
        if (!implementations) {
            return false;
        }
        char cache_key[1024];
        const char* key = module_cache_key(path, cache_key, sizeof(cache_key)) ? cache_key : path;
        {
            std::unique_lock<std::mutex> lock(implementations->mutex);
            if (implementations->modules.find(key) != implementations->modules.end()) {
                continue;
            }
            if (implementations->in_flight.find(key) != implementations->in_flight.end()) {
                // Another caller owns this module's hydration. Join that
                // publication boundary instead of returning success while a
                // requested source owner is still unavailable.
                implementations->condition.wait(lock, [&implementations, key]() {
                    return implementations->in_flight.find(key) ==
                           implementations->in_flight.end();
                });
                if (implementations->modules.find(key) == implementations->modules.end()) {
                    return false;
                }
                continue;
            }
            implementations->in_flight.emplace(key);
        }

        workers.emplace_back([loader, path, i, &results]() {
            // The owner arena is not thread-safe. Every semantic worker gets
            // an isolated loader arena; its module arenas remain attached to
            // the published source modules until the owning loader is freed.
            Arena* worker_arena = arena_create(static_cast<size_t>(16) * 1024);
            VJModuleLoader* worker =
                worker_arena ? module_loader_create(worker_arena, &loader->config) : nullptr;
            if (!worker) {
                results[i].error = "Could not create parallel source hydration loader";
                if (worker_arena) {
                    arena_destroy(worker_arena);
                }
                auto* implementations = static_cast<VJSourceImplementationMap*>(
                    loader->source_implementation_map);
                if (implementations) {
                    char cache_key[1024];
                    const char* key = module_cache_key(path, cache_key, sizeof(cache_key))
                                          ? cache_key
                                          : path;
                    {
                        std::lock_guard<std::mutex> lock(implementations->mutex);
                        implementations->in_flight.erase(key);
                    }
                    implementations->condition.notify_all();
                }
                return;
            }
            worker->allow_filesystem_fallback = true;
            worker->defer_function_bodies = true;
            worker->interface_loader = loader;
            VJModule* module = module_loader_load(worker, path, nullptr);
        if (!module || !module_is_ready_for_semantic_reuse(module)) {
                const char* loader_error = module_loader_get_error(worker);
                results[i].error = loader_error && loader_error[0] != '\0'
                                       ? loader_error
                                       : "Parallel source hydration failed";
            }
            results[i].loader = worker;
            results[i].arena = worker_arena;
            results[i].module = module;
            if (module && results[i].error.empty() &&
                module_is_ready_for_semantic_reuse(module)) {
                (void)module_loader_register_source_implementation(loader, module);
            }
            auto* implementations = static_cast<VJSourceImplementationMap*>(
                loader->source_implementation_map);
            if (implementations) {
                char cache_key[1024];
                const char* key = module_cache_key(path, cache_key, sizeof(cache_key))
                                      ? cache_key
                                      : path;
                {
                    std::lock_guard<std::mutex> lock(implementations->mutex);
                    implementations->in_flight.erase(key);
                }
                implementations->condition.notify_all();
            }
        });
    }

    for (std::thread& worker : workers) {
        worker.join();
    }

    size_t hydrated = 0;
    for (WorkerResult& result : results) {
        if (!result.loader) {
            if (!result.error.empty()) {
                return false;
            }
            continue;
        }
        {
            std::lock_guard<std::mutex> lock(implementations->mutex);
            implementations->hydration_owners.push_back(
                VJSourceImplementationMap::HydrationOwner{result.loader, result.arena});
        }
        if (!result.module || !result.error.empty() ||
            !module_loader_register_source_implementation(loader, result.module)) {
            return false;
        }
        ++hydrated;
    }
    if (hydrated_count_out) {
        *hydrated_count_out = hydrated;
    }
    return true;
}

bool module_loader_resolve_canonical_path(VJModuleLoader* loader, const char* module_path,
                                          const char* from_path, char* out_canonical_path,
                                          size_t out_canonical_path_size) {
    return module_loader_resolve_cache_key(loader, module_path, from_path, out_canonical_path,
                                           out_canonical_path_size);
}

static bool module_is_current_package_owner(const VJModuleLoader* loader,
                                            const VJModule* module) noexcept {
    if (!loader || !module || !loader->package_compilation_active ||
        !loader->package_session || !module->resolved_path ||
        loader->package_session->definition_owner(module->resolved_path)!=module) return false;
    if (module_is_authenticated_executable_owner(module))
        return module_is_ready_for_semantic_reuse(module);
    if (!module_is_body_complete_owner(module) || !module->semantic_analyzer) return false;
    return module->semantic_analyzer->package_session == loader->package_session &&
           module->semantic_analyzer->type_ctx == loader->package_session->semantic_type_context();
}

VJModule* module_loader_resolve_symbol_owner(VJModuleLoader* loader, const Symbol* module_sym,
                                             const char* from_path,
                                             const char** loader_error_out) {
    if (loader_error_out) {
        *loader_error_out = nullptr;
    }
    if (!module_sym || module_sym->kind != SYMBOL_MODULE) {
        return nullptr;
    }

    VJModule* raw_module = module_sym->module;
    const char* symbol_module_path =
        (module_sym->module_path && module_sym->module_path[0] != '\0') ? module_sym->module_path
                                                                         : nullptr;
    const char* preferred_path = module_symbol_preferred_path(module_sym);
    const char* raw_resolved_path =
        (raw_module && raw_module->resolved_path && raw_module->resolved_path[0] != '\0')
            ? raw_module->resolved_path
            : nullptr;

    // The first authenticated owner lookup establishes a stable declaration
    // identity for this namespace symbol. Reuse it on subsequent member
    // queries; package admission is the mutation boundary, so a later
    // promotion must rebind the symbol before it is consumed again.
    if (module_sym->definition_owner && raw_resolved_path &&
        module_sym->definition_owner->resolved_path &&
        strcmp(module_sym->definition_owner->resolved_path, raw_resolved_path) == 0 &&
        module_is_ready_for_semantic_reuse(module_sym->definition_owner)) {
        if (loader && loader->package_compilation_active &&
            module_loader_package_owns_source(loader, raw_resolved_path)) {
            VJModule* owner = loader->package_session
                ? loader->package_session->definition_owner(raw_resolved_path) : nullptr;
            if (!module_is_current_package_owner(loader, owner)) {
                if (loader_error_out)
                    *loader_error_out = "Package-owned namespace has a foreign definition owner";
                return nullptr;
            }
            const_cast<Symbol*>(module_sym)->definition_owner = owner;
            return owner;
        }
        return module_sym->definition_owner;
    }

    // Import binding publishes a canonical namespace identity. A finalized
    // source module is already the authenticated owner carried by the binding;
    // return it directly instead of taking the implementation-map lock and
    // repeating owner lookup for every qualified member expression. Interface
    // views still go through the owner map below so a promoted source owner can
    // replace them without weakening the package boundary.
    if (loader && raw_resolved_path && module_is_ready_for_semantic_reuse(raw_module) &&
        (!symbol_module_path || strcmp(symbol_module_path, raw_resolved_path) == 0)) {
        if (!raw_module->semantic_interface_only && !raw_module->function_bodies_deferred) {
            if (loader->package_compilation_active &&
                module_loader_package_owns_source(loader, raw_resolved_path)) {
                VJModule* owner = loader->package_session
                    ? loader->package_session->definition_owner(raw_resolved_path) : nullptr;
                if (!module_is_current_package_owner(loader, owner)) {
                    if (loader_error_out)
                        *loader_error_out = "Package-owned namespace has a foreign definition owner";
                    return nullptr;
                }
                const_cast<Symbol*>(module_sym)->definition_owner = owner;
                return owner;
            }
            return raw_module;
        }
        VJModule* owner = module_loader_get_definition_owner(loader, raw_resolved_path);
        if (loader->package_compilation_active &&
            module_loader_package_owns_source(loader, raw_resolved_path)) {
            owner = loader->package_session
                ? loader->package_session->definition_owner(raw_resolved_path) : nullptr;
            if (!module_is_current_package_owner(loader, owner)) {
                if (loader_error_out)
                    *loader_error_out = "Package-owned namespace has a foreign definition owner";
                return nullptr;
            }
        }
        if (!owner && loader_error_out)
            *loader_error_out = "Bound namespace owner is absent from the checked module graph";
        if (owner) {
            const_cast<Symbol*>(module_sym)->definition_owner = owner;
        }
        return owner;
    }

    if (loader && preferred_path && preferred_path[0] != '\0') {
        char canonical_path[1024];
        const char* source_path = symbol_module_path ? symbol_module_path : preferred_path;
        if (module_loader_resolve_canonical_path(loader, source_path, from_path,
                                                 canonical_path, sizeof(canonical_path))) {
            // A package-owned source module has one semantic owner: the
            // complete owner published by PackageCompilationSession.  Do not
            // fall back to the source-implementation map or module_loader_load
            // here. Those paths recreate a deferred/interface owner and make
            // executable lowering disagree with package admission.
            if (module_loader_package_owns_source(loader, canonical_path)) {
                VJModule* owner = loader->package_session
                    ? loader->package_session->definition_owner(canonical_path) : nullptr;
                if (!module_is_current_package_owner(loader, owner)) {
                    if (loader_error_out)
                        *loader_error_out = "Package-owned symbol has no body-complete definition owner";
                    return nullptr;
                }
                const_cast<Symbol*>(module_sym)->definition_owner = owner;
                return owner;
            }
            VJModule* implementation = module_loader_get_source_implementation(
                loader, canonical_path);
            if (implementation) {
                return implementation;
            }
        } else if (loader->package_compilation_active) {
            // During package admission/execution, an unresolved import cannot
            // be repaired by reopening the filesystem loader. The package
            // owner must have already authenticated its canonical path.
            if (loader_error_out)
                *loader_error_out = "Package-owned symbol has no canonical definition path";
            return nullptr;
        }
        if (symbol_module_path) {
            VJModule* module = module_loader_load(loader, symbol_module_path, from_path);
            if (module) {
                return module;
            }
        }

        if (!symbol_module_path || strcmp(preferred_path, symbol_module_path) != 0) {
            VJModule* module = module_loader_load(loader, preferred_path, from_path);
            if (module) {
                return module;
            }
        }

        if (loader_error_out) {
            *loader_error_out = module_loader_symbol_owner_error(loader, module_sym);
        }

        const bool raw_path_conflicts =
            (raw_resolved_path != nullptr) &&
            module_raw_module_path_conflicts_with_symbol_path(module_sym);
        if (!raw_path_conflicts && module_is_ready_for_semantic_reuse(raw_module)) {
            VJModule const* cached_raw_module = nullptr;
            if (raw_resolved_path && raw_resolved_path[0] != '\0') {
                cached_raw_module = module_loader_get_cached(loader, raw_resolved_path);
            }
            if (!cached_raw_module || cached_raw_module == raw_module) {
                return raw_module;
            }
        }
        return nullptr;
    }

    if (!module_raw_module_path_conflicts_with_symbol_path(module_sym) &&
        module_is_ready_for_semantic_reuse(raw_module)) {
        return raw_module;
    }
    return nullptr;
}

VJModule* module_loader_resolve_imported_symbol_owner(VJModuleLoader* loader,
                                                      const Symbol* imported_sym,
                                                      const char* from_path,
                                                      const char** loader_error_out) {
    if (loader_error_out) {
        *loader_error_out = nullptr;
    }
    if (!imported_sym || imported_sym->kind == SYMBOL_MODULE || !imported_sym->module_path ||
        imported_sym->module_path[0] == '\0') {
        return nullptr;
    }

    if (!loader) {
        return nullptr;
    }

    // Binding has already selected the defining module. Semantic consumers
    // must use that identity; filesystem resolution belongs to import binding.
    if (const VJModule* bound_owner = imported_sym->definition_owner) {
        if (!bound_owner->resolved_path ||
            strcmp(bound_owner->resolved_path, imported_sym->module_path) != 0) {
            if (loader_error_out)
                *loader_error_out = "Bound imported symbol has conflicting definition identity";
            return nullptr;
        }
        VJModule* owner = module_loader_get_definition_owner(loader, bound_owner->resolved_path);
        if (loader->package_compilation_active &&
            module_loader_package_owns_source(loader, bound_owner->resolved_path)) {
            owner = loader->package_session
                ? loader->package_session->definition_owner(bound_owner->resolved_path) : nullptr;
            if (!module_is_current_package_owner(loader, owner)) {
                if (loader_error_out)
                    *loader_error_out = "Package-owned import has a foreign definition owner";
                return nullptr;
            }
            const_cast<Symbol*>(imported_sym)->definition_owner = owner;
            return owner;
        }
        if (!owner && loader_error_out)
            *loader_error_out = "Bound imported definition is absent from the checked module graph";
        return owner;
    }

    // Once a source-owned implementation closure has been authenticated, IR
    // and lazy compilation must resolve imported symbols against that owner,
    // not the declaration-only semantic-pack entry left in the canonical
    // cache for scheduling. Semantic analysis runs before this closure is
    // published, so this preference does not bypass interface validation.
    char canonical_path[1024];
    if (module_loader_resolve_canonical_path(loader, imported_sym->module_path,
                                             from_path, canonical_path,
                                             sizeof(canonical_path))) {
        // Package-owned source imports must resolve through the sealed
        // package owner. Source hydration is an interface-worker mechanism;
        // allowing it here would reopen the retired declaration-first path.
        if (module_loader_package_owns_source(loader, canonical_path)) {
            VJModule* owner = loader->package_session
                ? loader->package_session->definition_owner(canonical_path) : nullptr;
            if (!module_is_current_package_owner(loader, owner)) {
                if (loader_error_out)
                    *loader_error_out = "Package-owned import has no body-complete definition owner";
                return nullptr;
            }
            const_cast<Symbol*>(imported_sym)->definition_owner = owner;
            return owner;
        }
        VJModule* implementation = module_loader_get_source_implementation(
            loader, canonical_path);
        if (implementation) {
            return implementation;
        }
    } else if (loader->package_compilation_active) {
        if (loader_error_out)
            *loader_error_out = "Package-owned import has no canonical definition path";
        return nullptr;
    }

    VJModule* module = module_loader_load(loader, imported_sym->module_path, from_path);
    if (module_is_ready_for_semantic_reuse(module)) {
        return module;
    }

    if (loader_error_out) {
        *loader_error_out = module_loader_get_error(loader);
    }
    return nullptr;
}

const char* module_loader_get_cli_entry_path(VJModuleLoader* loader, ASTProgram* ast,
                                             void* semantic_symbol_table) {
    if (!loader || !ast || !semantic_symbol_table || !loader->cli_entry_path) {
        return nullptr;
    }

    if (loader->cli_entry_ast != ast ||
        loader->cli_entry_symbol_table != semantic_symbol_table) {
        return nullptr;
    }

    return loader->cli_entry_path;
}

size_t module_loader_collect_ready_modules(VJModuleLoader* loader, VJModule** out_modules,
                                           size_t max_modules) {
    if (!loader || !loader->cache || !out_modules || max_modules == 0) {
        return 0;
    }

    size_t ready_count = 0;
    for (size_t i = 0; i < loader->cache->module_count && ready_count < max_modules; i++) {
        VJModule* module = loader->cache->module_list[i];
        if (!module_is_ready_for_ir_reuse(module)) {
            continue;
        }
        out_modules[ready_count++] = module;
    }

    for (size_t i = 1; i < ready_count; i++) {
        VJModule* current = out_modules[i];
        const char* current_path = module_canonical_sort_path(current);
        size_t j = i;
        while (j > 0) {
            const char* previous_path = module_canonical_sort_path(out_modules[j - 1]);
            if (strcmp(previous_path, current_path) <= 0) {
                break;
            }
            out_modules[j] = out_modules[j - 1];
            j--;
        }
        out_modules[j] = current;
    }

    return ready_count;
}

size_t module_loader_collect_semantic_ready_modules(VJModuleLoader* loader,
                                                    VJModule** out_modules,
                                                    size_t max_modules) {
    if (!loader || !loader->cache || !out_modules || max_modules == 0) return 0;
    size_t count = 0;
    for (size_t i = 0; i < loader->cache->module_count && count < max_modules; ++i) {
        VJModule* module = loader->cache->module_list[i];
        if (module_is_ready_for_semantic_reuse(module)) out_modules[count++] = module;
    }
    std::sort(out_modules, out_modules + count, [](const VJModule* lhs, const VJModule* rhs) {
        return strcmp(module_canonical_sort_path(lhs), module_canonical_sort_path(rhs)) < 0;
    });
    return count;
}

const char* module_loader_get_error(VJModuleLoader* loader) {
    return loader ? loader->last_error : "Invalid loader";
}

// ============================================================================
// Debug/Printing
// ============================================================================

void module_print_import(const VJImportDecl* import) {
    if (!import) return;

    printf("Import: ");

    switch (import->kind) {
        case IMPORT_MODULE_ALIAS:
            if (import->specifier_count > 0 && import->specifiers[0].alias) {
                printf("%.*s from \"%.*s\"",
                       (int)import->specifiers[0].alias_length, import->specifiers[0].alias,
                       (int)import->module_path_length, import->module_path);
            } else {
                printf("module alias from \"%.*s\"",
                       (int)import->module_path_length, import->module_path);
            }
            break;

        case IMPORT_NAMED:
            printf("{ ");
            for (size_t i = 0; i < import->specifier_count; i++) {
                if (i > 0) printf(", ");
                printf("%.*s", (int)import->specifiers[i].name_length,
                       import->specifiers[i].name);
                if (import->specifiers[i].alias) {
                    printf(" as %.*s", (int)import->specifiers[i].alias_length,
                           import->specifiers[i].alias);
                }
            }
            printf(" } from \"%.*s\"",
                   (int)import->module_path_length, import->module_path);
            break;

        case IMPORT_NAMESPACE:
            printf("* as %.*s from \"%.*s\"",
                   (int)import->namespace_alias_length, import->namespace_alias,
                   (int)import->module_path_length, import->module_path);
            break;

        case IMPORT_SIDE_EFFECT:
            printf("\"%.*s\" (side-effect)",
                   (int)import->module_path_length, import->module_path);
            break;
    }

    printf("\n");
}

void module_print_export(const VJExportDecl* export_decl) {
    if (!export_decl) return;

    printf("Export: ");

    switch (export_decl->kind) {
        case EXPORT_NAMED:
            printf("{ ");
            for (size_t i = 0; i < export_decl->as.named.specifier_count; i++) {
                if (i > 0) printf(", ");
                printf("%.*s", (int)export_decl->as.named.specifiers[i].name_length,
                       export_decl->as.named.specifiers[i].name);
                if (export_decl->as.named.specifiers[i].alias) {
                    printf(" as %.*s",
                           (int)export_decl->as.named.specifiers[i].alias_length,
                           export_decl->as.named.specifiers[i].alias);
                }
            }
            printf(" }");
            if (export_decl->as.named.from_module) {
                printf(" from \"%.*s\"",
                       (int)export_decl->as.named.from_module_length,
                       export_decl->as.named.from_module);
            }
            break;

        case EXPORT_DECLARATION:
            printf("declaration");
            break;

        case EXPORT_ALL:
            printf("* from \"%.*s\"",
                   (int)export_decl->as.reexport.from_module_length,
                   export_decl->as.reexport.from_module);
            break;

        case EXPORT_ALL_AS:
            printf("* as %.*s from \"%.*s\"",
                   (int)export_decl->as.reexport.alias_length,
                   export_decl->as.reexport.alias,
                   (int)export_decl->as.reexport.from_module_length,
                   export_decl->as.reexport.from_module);
            break;
    }

    printf("\n");
}

void module_print(const VJModule* module) {
    if (!module) {
        printf("(null module)\n");
        return;
    }

    printf("=== Module: %.*s ===\n", (int)module->name_length, module->name);
    printf("Path: %.*s\n", (int)module->path_length, module->path);
    printf("Status: ");

    switch (module->status) {
        case MODULE_STATUS_UNLOADED: printf("UNLOADED\n"); break;
        case MODULE_STATUS_LOADING:  printf("LOADING\n"); break;
        case MODULE_STATUS_LOADED:   printf("LOADED\n"); break;
        case MODULE_STATUS_ERROR:
            printf("ERROR: %s\n", module->error_message ? module->error_message : "unknown");
            break;
    }

    printf("\nImports (%zu):\n", module->import_count);
    for (size_t i = 0; i < module->import_count; i++) {
        printf("  ");
        module_print_import(&module->imports[i]);
    }

    printf("\nExports (%zu):\n", module->export_count);
    for (size_t i = 0; i < module->export_count; i++) {
        printf("  ");
        module_print_export(&module->exports[i]);
    }

    printf("\nExported Symbols (%zu):\n", module->symbol_count);
    // Note: Would need to iterate hashtable to print all symbols

    printf("===================\n");
}
