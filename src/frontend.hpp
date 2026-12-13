#pragma once

#include "module/binary_stdlib.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "vj/arena.hpp"
#include "vj/cpp_product_runner.h"
#include "vj/module.hpp"
#include "vj/package_compilation.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/preprocessor.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "utils/vj_alloc.hpp"

#ifndef VJ_SEMANTIC_INPUT_FINGERPRINT
#define VJ_SEMANTIC_INPUT_FINGERPRINT ""
#endif

namespace vj::compiler {
static std::string resolve_installed_semantic_pack(const char* explicit_path);
static std::string resolve_adjacent_application_semantic_pack(const char* source_path);

struct FrontendStorage final {
    Arena* arena = nullptr;
    char* source = nullptr;
    TypeContext* types = nullptr;
    SemanticAnalyzer* analyzer = nullptr;
    std::unique_ptr<vj::PackageCompilationSession> package_session;
    vj::parser::ParserSession* parser = nullptr;
    std::string path;
    std::string stdlib_path;
    bool types_initialized = false;
    ~FrontendStorage() {
        if (parser) vj::parser::ParserSession::destroy(parser);
        if (analyzer && analyzer->module_loader) {
            module_loader_detach_package_session(analyzer->module_loader);
        }
        if (analyzer) semantic_analyzer_destroy(analyzer);
        package_session.reset();
        if (arena && types_initialized) type_context_destroy(types);
        if (arena) arena_destroy(arena);
        if (source) vj_heap_free(source);
    }
};

struct Frontend final {
    std::shared_ptr<FrontendStorage> storage = std::make_shared<FrontendStorage>();
    Arena*& arena = storage->arena;
    char*& source = storage->source;
    TypeContext*& types = storage->types;
    SemanticAnalyzer*& analyzer = storage->analyzer;
    std::unique_ptr<vj::PackageCompilationSession>& package_session = storage->package_session;
    vj::parser::ParserSession*& parser = storage->parser;
    std::string& path = storage->path;
    std::string& stdlib_path = storage->stdlib_path;
    bool& types_initialized = storage->types_initialized;

    [[nodiscard]] std::shared_ptr<const void> generation_token() const noexcept {
        return std::static_pointer_cast<const void>(storage);
    }

    bool read(const char* input) {
        std::error_code error;
        path = std::filesystem::canonical(input, error).string();
        if (error) { std::fprintf(stderr, "Error: %s: %s\n", input, error.message().c_str()); return false; }
        std::unique_ptr<std::FILE, decltype(&std::fclose)> owned_file(
            std::fopen(path.c_str(), "rb"), &std::fclose);
        std::FILE* file = owned_file.get();
        if (!file) { std::perror(path.c_str()); return false; }
        std::vector<char> bytes;
        std::array<char, 8192> chunk{};
        for (;;) {
            const auto count = std::fread(chunk.data(), 1, chunk.size(), file);
            bytes.insert(bytes.end(), chunk.data(), chunk.data() + count);
            if (count != chunk.size()) break;
        }
        const bool failed = std::ferror(file) != 0;
        owned_file.reset();
        if (failed) { std::fprintf(stderr, "Error: source read failed: %s\n", path.c_str()); return false; }
        source = static_cast<char*>(vj_heap_alloc(bytes.size() + 1));
        if (!source) { std::fprintf(stderr, "Error: source allocation failed\n"); return false; }
        if (std::find(bytes.begin(), bytes.end(), '\0') != bytes.end()) {
            std::fprintf(stderr, "Error: source contains an embedded NUL: %s\n", path.c_str()); return false;
        }
        if (!bytes.empty()) std::memcpy(source, bytes.data(), bytes.size());
        source[bytes.size()] = '\0';
        return true;
    }
    bool check(VjCppStartupTraceEventFn trace_event, void* trace_context,
               const char* compiler_executable_path = nullptr) {
        arena = arena_create(16U * 1024U * 1024U);
        if (!arena) return false;
        auto* preprocessor = preprocessor_create(arena);
        if (!preprocessor) { std::fprintf(stderr, "Error: preprocessor allocation failed\n"); return false; }
        preprocessor_add_predefined_macros(preprocessor, path.c_str());
        const auto parse_started = std::chrono::steady_clock::now();
        parser = vj::parser::ParserSession::create(source, arena, preprocessor);
        if (!parser) { std::fprintf(stderr, "Error: parser allocation failed\n"); return false; }
        parser->set_suppress_diagnostics(true);
        ASTProgram* program = parser->parse_program();
        if (parser->has_errors() || !program) {
            const auto diagnostic = parser->diagnostic();
            const auto message = diagnostic.message.empty() ? std::string_view("source parsing failed") : diagnostic.message;
            std::fprintf(stderr, "%s:%zu:%zu: %.*s\n", path.c_str(),
                diagnostic.location.line, diagnostic.location.column,
                static_cast<int>(message.size()), message.data());
            return false;
        }
        if (trace_event) trace_event(trace_context, "source.parse", std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - parse_started).count());
        types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
        if (!types || !type_context_init(types, arena)) return false;
        types_initialized = true;
        SemanticConfig semantic_config = semantic_config_default();
        if (compiler_executable_path && *compiler_executable_path) {
            const auto executable = std::filesystem::path(compiler_executable_path);
            const auto executable_dir = executable.parent_path();
            const std::array<std::filesystem::path, 2> candidates = {
                executable_dir / "../cpp-runtime/stdlib/std",
                executable_dir / "../stdlib/std",
            };
            std::error_code path_error;
            for (const auto& candidate : candidates) {
                const auto normalized = std::filesystem::weakly_canonical(candidate, path_error);
                path_error.clear();
                if (vj_binary_stdlib(normalized)) {
                    stdlib_path = normalized.string();
                    break;
                }
                if (!std::filesystem::is_regular_file(normalized / "io.vj", path_error) || path_error) {
                    path_error.clear();
                    continue;
                }
                if (!std::filesystem::is_regular_file(normalized / "string.vj", path_error) || path_error) {
                    path_error.clear();
                    continue;
                }
                stdlib_path = normalized.string();
                break;
            }
            if (stdlib_path.empty()) {
                std::fprintf(stderr, "Error: VJ compiler executable has no adjacent standard library: %s\n",
                    compiler_executable_path);
                return false;
            }
            semantic_config.std_lib_path = stdlib_path.c_str();
        }
        analyzer = semantic_analyzer_create(&semantic_config, types, arena);
        if (!analyzer) return false;
        analyzer->source_path = path.c_str();
        // Keep pass counters off the ordinary product path. They are enabled
        // only for a root-cause run so the source-cold benchmark can attribute
        // semantic cost without permanently adding profiling work to startup.
        analyzer->config.enable_profiling = std::getenv("VJ_SEMANTIC_PROFILE") != nullptr;
        analyzer->config.defer_function_bodies = false;
        auto* loader = static_cast<VJModuleLoader*>(analyzer->module_loader);
        if (loader) loader->defer_function_bodies = false;
        if (!semantic_register_builtins(analyzer)) {
            std::fprintf(stderr, "Error: builtin semantic publication failed\n"); return false;
        }
        if (!semantic_prepare_source_context(analyzer)) return false;
        // Installed semantic interfaces are an authenticated acceleration
        // boundary, never an unverified source replacement. Require both the
        // pack path and the producer-selected input fingerprint before
        // hydrating anything. The formal module loader remains the sole source
        // graph owner; package-index discovery is not a second product path.
        const auto load_configured_pack = [&](const char* configured_path,
                                               const char* configured_fingerprint,
                                               const char* label,
                                               bool allow_discovery,
                                               const std::vector<std::string>* additional_imports = nullptr) -> bool {
            const bool explicit_pack = configured_path && configured_path[0] != '\0';
            const bool application_pack = std::strcmp(label, "application") == 0;
            const bool source_cold = std::getenv("VJ_RUN_USE_ADJACENT_ARTIFACT") &&
                std::strcmp(std::getenv("VJ_RUN_USE_ADJACENT_ARTIFACT"), "0") == 0;
            const std::string discovered_pack_path = allow_discovery &&
                    !(application_pack && source_cold)
                ? (application_pack
                    ? resolve_adjacent_application_semantic_pack(path.c_str())
                    : resolve_installed_semantic_pack(configured_path))
                : std::string{};
            const char* pack_path = explicit_pack
                ? configured_path
                : (discovered_pack_path.empty() ? nullptr : discovered_pack_path.c_str());
            const bool has_explicit_fingerprint = configured_fingerprint && configured_fingerprint[0] != '\0';
            const char* fingerprint = has_explicit_fingerprint
                ? configured_fingerprint : VJ_SEMANTIC_INPUT_FINGERPRINT;
            if (pack_path && pack_path[0] != '\0' &&
                (has_explicit_fingerprint || std::filesystem::exists(pack_path))) {
                if (!explicit_pack && application_pack &&
                    module_semantic_pack_validate_aggregate(pack_path) !=
                        VJSemanticPackAggregateValidation::MATCH) {
                    // Automatic discovery is reserved for authenticated
                    // installed-dependency packs. Application interface
                    // packs are always an explicit producer/consumer contract.
                    pack_path = nullptr;
                }
            }
            if (!pack_path || pack_path[0] == '\0' ||
                (!has_explicit_fingerprint && !std::filesystem::exists(pack_path))) return true;
            if (!std::filesystem::exists(pack_path) || !fingerprint || fingerprint[0] == '\0') {
                std::fprintf(stderr,
                    "Error: %s semantic-pack configuration is missing a readable pack or build fingerprint\n",
                    label);
                return false;
            }
            const auto pack_started = std::chrono::steady_clock::now();
            VJSemanticPackLoadOutcome load_outcome = VJSemanticPackLoadOutcome::REJECTED;
            const auto expected_kind = VJSemanticPackKind::INSTALLED_DEPENDENCIES;
            if (!module_semantic_pack_load_for_entry(
                    loader, types, pack_path, fingerprint, path.c_str(), program,
                    nullptr, nullptr, &load_outcome,
                    !explicit_pack && !application_pack ? &expected_kind : nullptr,
                    additional_imports, additional_imports ? package_session.get() : nullptr)) {
                if (application_pack && !explicit_pack) {
                    // An adjacent application pack is a rebuildable
                    // product cache. Source, dependency, or compiler
                    // identity changes invalidate it and return the
                    // ordinary source lane; an explicitly requested pack
                    // remains a hard authenticated input.
                    return true;
                }
                if (!explicit_pack && !application_pack) {
                    // Automatically discovered dependency packs are optional
                    // caches. Any rejected candidate falls back to the source
                    // package graph, which owns user-facing diagnostics.
                    return true;
                }
                std::fprintf(stderr,
                    "Error: authenticated %s semantic pack rejected: %s\n", label, pack_path);
                return false;
            }
            if (trace_event) trace_event(trace_context, "semantic.interface-pack", std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - pack_started).count());
            return true;
        };
        const char* stdlib_pack = std::getenv("VJ_STDLIB_SEMANTIC_PACK");
        const char* stdlib_fingerprint = std::getenv("VJ_STDLIB_SEMANTIC_PACK_FINGERPRINT");
        const char* application_pack = std::getenv("VJ_APPLICATION_SEMANTIC_PACK");
        const bool defer_installed_pack = (!stdlib_pack || !*stdlib_pack) &&
            (!application_pack || !*application_pack);
        if (loader) {
            if ((!defer_installed_pack && !load_configured_pack(
                    stdlib_pack, stdlib_fingerprint, "standard-library", true)) ||
                !load_configured_pack(application_pack,
                    std::getenv("VJ_APPLICATION_SEMANTIC_PACK_FINGERPRINT"),
                    "application", false)) return false;

            package_session = std::make_unique<vj::PackageCompilationSession>(loader, types);
            package_session->set_checked_provider_fingerprint(VJ_SEMANTIC_INPUT_FINGERPRINT);
            package_session->set_startup_trace(trace_event, trace_context);
            package_session->attach_prelude(analyzer);
            const auto package_discovery_started = std::chrono::steady_clock::now();
            if (!package_session->discover(path.c_str(), program)) {
                std::fprintf(stderr, "Error: package discovery failed: %s\n",
                    package_session->error() ? package_session->error() : "unknown package error");
                return false;
            }
            if (trace_event) trace_event(trace_context, "cpp.package-discovery", std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - package_discovery_started).count());
            if (defer_installed_pack) {
                std::vector<std::string> dependency_imports;
                for (const auto& module : package_session->modules()) {
                    const auto* dependency = module.program;
                    if (!dependency || dependency == program) continue;
                    for (size_t index = 0; index < dependency->import_count; ++index) {
                        const auto* import = dependency->imports[index];
                        if (!import || !import->module_path) continue;
                        const std::string_view name(import->module_path, import->module_path_length);
                        if (name.starts_with("std.")) dependency_imports.emplace_back(name);
                    }
                }
                if (!load_configured_pack(stdlib_pack, stdlib_fingerprint, "standard-library",
                                          true, &dependency_imports)) return false;
            }
            module_loader_attach_package_session(
                loader, package_session.get());
            analyzer->package_session = package_session.get();
            analyzer->defer_import_binding = true;
            // Dependencies are admitted as body-complete owners in one package
            // session. The old declaration-only-then-materialize loop rebuilt
            // the same dependency bodies after entry analysis and is retired.
            loader->defer_function_bodies = false;
            const auto package_admission_started = std::chrono::steady_clock::now();
            if (!package_session->admit_dependencies()) {
                std::fprintf(stderr, "Error: package dependency admission failed: %s\n",
                    package_session->error() ? package_session->error() : "unknown package error");
                return false;
            }
            // Interface packs may have supplied declaration owners during
            // discovery. Admission can replace those views with canonical
            // source owners; repair the root and dependency edge tables before
            // checked-graph construction observes the old interface pointers.
            package_session->rebind_definition_owners(analyzer);
            // Dependencies are admitted body-complete in dependency order.
            // The entry analyzer is the final package phase and also executes
            // with complete-body semantics.
            analyzer->config.defer_function_bodies = false;
            if (trace_event) trace_event(trace_context, "cpp.package-dependency-admission", std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - package_admission_started).count());
        }
        const auto semantic_started = std::chrono::steady_clock::now();
        const bool accepted = semantic_analyze(analyzer, program);
        if (trace_event) trace_event(trace_context, "semantic.analysis", std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - semantic_started).count());
        if (analyzer->config.enable_profiling) {
            for (int pass = 0; pass < SEMANTIC_PASS_COUNT; ++pass) {
                const auto& stats = analyzer->stats.pass_stats[pass];
                if (trace_event) trace_event(trace_context, semantic_pass_type_name(static_cast<SemanticPassType>(pass)),
                    static_cast<double>(stats.duration_ns) / 1'000'000.0);
            }
        }
        if (loader) loader->defer_function_bodies = false;
        if (!accepted || analyzer->has_errors) {
            for (const SemanticError* error = analyzer->errors; error; error = error->next)
                std::fprintf(stderr, "%s:%u:%u: %s\n", error->file_path ? error->file_path : path.c_str(),
                    error->line, error->column, error->message ? error->message : "semantic error");
            return false;
        }
        // Semantic analysis records canonical import edges after dependency
        // admission. Rebind those freshly published edges once more so graph
        // construction cannot retain the interface-only discovery pointers.
        if (package_session) package_session->rebind_definition_owners(analyzer);
        VJModule* entry_owner = nullptr;
        if (loader && !(entry_owner = module_loader_register_cli_module(loader, path.c_str(), program,
                analyzer->symbol_table, analyzer))) {
            std::fprintf(stderr, "Error: entry module registration failed: %s\n",
                loader->last_error ? loader->last_error : "unknown loader error"); return false;
        }
        if (entry_owner) {
            // Borrow the exact parsed bytes from the retained source generation.
            // Reopening the path here could assign new bytes to checked declarations.
            entry_owner->source = source;
            entry_owner->source_length = std::strlen(source);
            entry_owner->checked_context_identity = nullptr;
            entry_owner->checked_source_digest = nullptr;
        }
        if (package_session) {
            if (!entry_owner || !package_session->publish_typed_entry(path, entry_owner) ||
                !package_session->seal_typed_product()) {
                std::fprintf(stderr, "Error: package typed product publication failed: %s\n",
                    package_session->error() ? package_session->error()
                                             : "typed product owner is incomplete");
                return false;
            }
        }
        // Parsing storage belongs to the checked source graph, not its parser.
        vj::parser::ParserSession::destroy(parser);
        parser = nullptr;
        return true;
    }
};

static std::string resolve_installed_semantic_pack(const char* explicit_path) {
    if (explicit_path && explicit_path[0] != '\0') return explicit_path;
    // The standard-library aggregate must be built from its source graph,
    // not an installed semantic pack from an earlier producer or location.
    if (const char* packaging = std::getenv("VJ_PACKAGE_ALL_FUNCTIONS");
        packaging && std::string_view(packaging) == "1") return {};
    if (const char* disabled = std::getenv("VJ_DISABLE_INSTALLED_PACKAGES");
        disabled && std::string_view(disabled) == "1") return {};

    std::vector<std::filesystem::path> candidates;
    const char* stdlib_path = std::getenv("VJ_STDLIB_PATH");
    if (stdlib_path && stdlib_path[0] != '\0') {
        const auto stdlib_root = std::filesystem::path(stdlib_path);
        const auto package_root = stdlib_root.parent_path();
        candidates.emplace_back(package_root / "stdlib.vjsi");
        candidates.emplace_back(package_root / "std.vjsi");
    }

    const char* artifact_root = std::getenv("VJ_ARTIFACT_ROOT");
    if (artifact_root && artifact_root[0] != '\0') {
        const auto root = std::filesystem::path(artifact_root);
        candidates.emplace_back(root / "stdlib.vjsi");
        candidates.emplace_back(root / "stdlib" / "stdlib.vjsi");
    }

    const char* executable = vj_platform_get_exe_path();
    if (executable && executable[0] != '\0') {
        std::error_code error;
        const auto executable_dir = std::filesystem::path(executable).parent_path();
        const auto install_root = executable_dir.parent_path();
        candidates.emplace_back(install_root / "stdlib" / "stdlib.vjsi");
        candidates.emplace_back(install_root / "stdlib" / "std.vjsi");
        candidates.emplace_back(install_root / "stdlib.vjsi");
        for (const auto& candidate : candidates) {
            if (std::filesystem::is_regular_file(candidate, error) && !error) {
                return candidate.lexically_normal().string();
            }
            error.clear();
        }
    }

    std::error_code error;
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_regular_file(candidate, error) && !error) {
            return candidate.lexically_normal().string();
        }
        error.clear();
    }
    return {};
}

static std::string resolve_adjacent_application_semantic_pack(const char* source_path) {
    if (!source_path || source_path[0] == '\0') return {};
    std::error_code error;
    auto candidate = std::filesystem::path(source_path);
    candidate.replace_extension(".vjsi");
    if (std::filesystem::is_regular_file(candidate, error) && !error)
        return candidate.lexically_normal().string();
    return {};
}


} // namespace vj::compiler
