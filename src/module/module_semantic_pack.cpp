#include "vj/module.hpp"

#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/runtime/startup_trace_impl.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr unsigned char kMagic[] = {'V', 'J', 'S', 'E', 'M', 'P', 'K', '1'};
// Every path persisted in this artifact must be relocatable.  Version 6 stores
// exported-symbol origins as semantic-pack identities rather than build-host
// absolute paths, and preserves enum variant declarations for imported closed
// state types, so an installed pack cannot silently erase their match surface.
// It also persists function-effect masks so tier admission sees the same
// suspendability contract after module-pack hydration. Version 7 adds source
// metadata (size and write time) so startup admission does not reread every
// source file merely to revalidate an already authenticated pack. The pack
// scope and per-module executable ownership are explicit so application packs
// cannot be mistaken for installed aggregate-owned dependency packs. Version
// 8 preserves the source-level result type of async exports so deferred
// compilation can type-check `await` without reopening the full source graph.
// Version 9 preserves exported type-alias declarations. Version 10 preserves
// import bindings (specifier names, local aliases, and namespace aliases), so
// restored aliases can resolve their defining module without source fallback.
// Version 11 preserves canonical variable anchors by type-table reference.
// Version 12 preserves nominal struct owners across restoration. Version 13
// persists checked enum constructor signatures so imported closed types remain
// executable type metadata without reopening their source owners.
constexpr uint32_t kVersion = 13;
constexpr uint32_t kMaxItems = 1u << 20;
constexpr uint64_t kFnvOffset = 1469598103934665603ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

bool debug_enabled() {
    const char* value = getenv("VJ_SEMANTIC_PACK_DEBUG");
    return value && strcmp(value, "1") == 0;
}

void trace_pack_phase(const char* phase,
                      const std::chrono::steady_clock::time_point& started) {
    if (!std::getenv("VJ_STARTUP_TRACE_FILE")) return;
    vj::runtime::startup_trace_runtime_event(
        phase, std::chrono::duration<double, std::milli>(
                   std::chrono::steady_clock::now() - started)
                   .count());
}

uint64_t fingerprint(const unsigned char* data, size_t size) {
    uint64_t value = kFnvOffset;
    for (size_t i = 0; i < size; ++i) {
        value ^= data[i];
        value *= kFnvPrime;
    }
    return value;
}

struct Writer {
    std::vector<unsigned char> bytes;

    void u8(uint8_t value) { bytes.push_back(value); }
    void u32(uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8) u8(static_cast<uint8_t>(value >> shift));
    }
    void u64(uint64_t value) {
        for (unsigned shift = 0; shift < 64; shift += 8) u8(static_cast<uint8_t>(value >> shift));
    }
    void i64(int64_t value) { u64(static_cast<uint64_t>(value)); }
    void string(const char* value, size_t length) {
        u32(static_cast<uint32_t>(length));
        bytes.insert(bytes.end(), value, value + length);
    }
    void string(const char* value) { string(value ? value : "", value ? strlen(value) : 0); }
};

struct Reader {
    const unsigned char* data = nullptr;
    size_t size = 0;
    size_t at = 0;
    bool ok = true;

    uint8_t u8() {
        if (at >= size) { ok = false; return 0; }
        return data[at++];
    }
    uint32_t u32() {
        uint32_t value = 0;
        for (unsigned shift = 0; shift < 32; shift += 8) value |= uint32_t(u8()) << shift;
        return value;
    }
    uint64_t u64() {
        uint64_t value = 0;
        for (unsigned shift = 0; shift < 64; shift += 8) value |= uint64_t(u8()) << shift;
        return value;
    }
    int64_t i64() { return static_cast<int64_t>(u64()); }
    std::string string() {
        const uint32_t length = u32();
        if (!ok || length > kMaxItems || length > size - at) { ok = false; return {}; }
        std::string value(reinterpret_cast<const char*>(data + at), length);
        at += length;
        return value;
    }
    bool count(uint32_t value) {
        if (value > kMaxItems) ok = false;
        return ok;
    }
};

char* arena_string(Arena* arena, const std::string& value) {
    auto* result = static_cast<char*>(arena_alloc(arena, value.size() + 1));
    if (!result) return nullptr;
    memcpy(result, value.data(), value.size());
    result[value.size()] = '\0';
    return result;
}

ASTDecl* pack_unwrap_export_decl(ASTDecl* declaration) {
    if (!declaration || declaration->type != ASTDeclType::DECL_EXPORT ||
        !declaration->as.export_decl ||
        declaration->as.export_decl->kind != EXPORT_DECLARATION) {
        return declaration;
    }
    VJExportDecl* export_decl = declaration->as.export_decl;
    return export_decl->as.decl.declaration ? export_decl->as.decl.declaration : declaration;
}

constexpr uint8_t kNullASTTypeExpr = 0xff;

void write_ast_type_expr(Writer& out, const ASTTypeExpr* type) {
    if (!type) {
        out.u8(kNullASTTypeExpr);
        return;
    }
    out.u8(static_cast<uint8_t>(type->kind));
    switch (type->kind) {
        case ASTTypeExprKind::AST_TYPE_PRIMITIVE:
        case ASTTypeExprKind::AST_TYPE_NAMED:
        case ASTTypeExprKind::AST_TYPE_GENERIC_PARAM:
            out.string(type->as.named.name, type->as.named.length);
            break;
        case ASTTypeExprKind::AST_TYPE_APPLIED:
            write_ast_type_expr(out, type->as.applied.base);
            out.u32(static_cast<uint32_t>(type->as.applied.arg_count));
            for (size_t i = 0; i < type->as.applied.arg_count; ++i) {
                write_ast_type_expr(out, type->as.applied.type_args[i]);
            }
            break;
        case ASTTypeExprKind::AST_TYPE_ARRAY:
            write_ast_type_expr(out, type->as.array.element_type);
            out.i64(type->as.array.size);
            break;
        case ASTTypeExprKind::AST_TYPE_FUNCTION:
            out.u32(static_cast<uint32_t>(type->as.function.param_count));
            for (size_t i = 0; i < type->as.function.param_count; ++i) {
                out.string(type->as.function.param_names
                               ? type->as.function.param_names[i]
                               : "",
                           type->as.function.param_name_lengths
                               ? type->as.function.param_name_lengths[i]
                               : 0);
                write_ast_type_expr(out, type->as.function.param_types[i]);
            }
            out.u8(type->as.function.is_variadic);
            write_ast_type_expr(out, type->as.function.return_type);
            break;
        case ASTTypeExprKind::AST_TYPE_NULLABLE:
            write_ast_type_expr(out, type->as.nullable.inner);
            break;
        case ASTTypeExprKind::AST_TYPE_UNION:
            out.u32(static_cast<uint32_t>(type->as.union_type.member_count));
            for (size_t i = 0; i < type->as.union_type.member_count; ++i) {
                write_ast_type_expr(out, type->as.union_type.members[i]);
            }
            break;
        case ASTTypeExprKind::AST_TYPE_POINTER:
        case ASTTypeExprKind::AST_TYPE_REFERENCE:
            write_ast_type_expr(out, type->as.pointer.pointee);
            break;
    }
}

ASTTypeExpr* read_ast_type_expr(Reader& in, Arena* arena) {
    const uint8_t kind_value = in.u8();
    if (!in.ok || kind_value == kNullASTTypeExpr) return nullptr;
    if (kind_value > static_cast<uint8_t>(ASTTypeExprKind::AST_TYPE_REFERENCE)) {
        in.ok = false;
        return nullptr;
    }
    auto* type = static_cast<ASTTypeExpr*>(arena_alloc(arena, sizeof(ASTTypeExpr)));
    if (!type) {
        in.ok = false;
        return nullptr;
    }
    memset(type, 0, sizeof(*type));
    type->kind = static_cast<ASTTypeExprKind>(kind_value);
    switch (type->kind) {
        case ASTTypeExprKind::AST_TYPE_PRIMITIVE:
        case ASTTypeExprKind::AST_TYPE_NAMED:
        case ASTTypeExprKind::AST_TYPE_GENERIC_PARAM: {
            const std::string name = in.string();
            type->as.named.name = arena_string(arena, name);
            if (!name.empty() && !type->as.named.name) {
                in.ok = false;
                return nullptr;
            }
            type->as.named.length = name.size();
            break;
        }
        case ASTTypeExprKind::AST_TYPE_APPLIED: {
            type->as.applied.base = read_ast_type_expr(in, arena);
            const uint32_t count = in.u32();
            if (!in.count(count)) return nullptr;
            type->as.applied.arg_count = count;
            type->as.applied.type_args = count
                                              ? static_cast<ASTTypeExpr**>(
                                                    arena_alloc(arena, sizeof(ASTTypeExpr*) * count))
                                              : nullptr;
            if (count && !type->as.applied.type_args) {
                in.ok = false;
                return nullptr;
            }
            for (uint32_t i = 0; i < count; ++i) {
                type->as.applied.type_args[i] = read_ast_type_expr(in, arena);
            }
            break;
        }
        case ASTTypeExprKind::AST_TYPE_ARRAY:
            type->as.array.element_type = read_ast_type_expr(in, arena);
            type->as.array.size = in.i64();
            break;
        case ASTTypeExprKind::AST_TYPE_FUNCTION: {
            const uint32_t count = in.u32();
            if (!in.count(count)) return nullptr;
            type->as.function.param_count = count;
            type->as.function.param_types = count
                                                ? static_cast<ASTTypeExpr**>(
                                                      arena_alloc(arena, sizeof(ASTTypeExpr*) * count))
                                                : nullptr;
            type->as.function.param_names = count
                                                ? static_cast<const char**>(
                                                      arena_alloc(arena, sizeof(const char*) * count))
                                                : nullptr;
            type->as.function.param_name_lengths = count
                                                       ? static_cast<size_t*>(
                                                             arena_alloc(arena, sizeof(size_t) * count))
                                                       : nullptr;
            if (count && (!type->as.function.param_types ||
                          !type->as.function.param_names ||
                          !type->as.function.param_name_lengths)) {
                in.ok = false;
                return nullptr;
            }
            for (uint32_t i = 0; i < count; ++i) {
                const std::string name = in.string();
                type->as.function.param_names[i] = arena_string(arena, name);
                if (!name.empty() && !type->as.function.param_names[i]) {
                    in.ok = false;
                    return nullptr;
                }
                type->as.function.param_name_lengths[i] = name.size();
                type->as.function.param_types[i] = read_ast_type_expr(in, arena);
            }
            type->as.function.is_variadic = in.u8();
            type->as.function.return_type = read_ast_type_expr(in, arena);
            break;
        }
        case ASTTypeExprKind::AST_TYPE_NULLABLE:
            type->as.nullable.inner = read_ast_type_expr(in, arena);
            break;
        case ASTTypeExprKind::AST_TYPE_UNION: {
            const uint32_t count = in.u32();
            if (!in.count(count)) return nullptr;
            type->as.union_type.member_count = count;
            type->as.union_type.members = count
                                               ? static_cast<ASTTypeExpr**>(
                                                     arena_alloc(arena, sizeof(ASTTypeExpr*) * count))
                                               : nullptr;
            if (count && !type->as.union_type.members) {
                in.ok = false;
                return nullptr;
            }
            for (uint32_t i = 0; i < count; ++i) {
                type->as.union_type.members[i] = read_ast_type_expr(in, arena);
            }
            break;
        }
        case ASTTypeExprKind::AST_TYPE_POINTER:
        case ASTTypeExprKind::AST_TYPE_REFERENCE:
            type->as.pointer.pointee = read_ast_type_expr(in, arena);
            break;
    }
    return in.ok ? type : nullptr;
}

void write_enum_decl(Writer& out, const Symbol* symbol) {
    const ASTEnumDecl* declaration = symbol ? symbol->enum_decl : nullptr;
    if (!declaration && symbol && symbol->declaration &&
        symbol->declaration->type == ASTDeclType::DECL_ENUM) {
        declaration = &symbol->declaration->as.enum_decl;
    }
    const uint32_t count = declaration ? static_cast<uint32_t>(declaration->variant_count) : 0;
    out.u32(count);
    for (uint32_t i = 0; i < count; ++i) {
        const ASTEnumVariant& variant = declaration->variants[i];
        out.string(variant.name, variant.name_length);
        out.u8(variant.has_data);
        out.u8(variant.is_struct_variant);
        out.u32(static_cast<uint32_t>(variant.tuple_type_count));
        for (size_t j = 0; j < variant.tuple_type_count; ++j) {
            write_ast_type_expr(out, variant.tuple_types[j]);
        }
        out.u32(static_cast<uint32_t>(variant.field_count));
        for (size_t j = 0; j < variant.field_count; ++j) {
            const ASTStructFieldDecl& field = variant.fields[j];
            out.string(field.name, field.name_length);
            out.string(field.type_name, field.type_name_length);
            write_ast_type_expr(out, field.type_expr);
            out.u8(field.is_public);
            out.u8(field.is_readonly);
        }
    }
}

bool read_enum_decl(Reader& in, Arena* arena, ASTDecl* declaration) {
    if (!declaration || declaration->type != ASTDeclType::DECL_ENUM) {
        in.ok = false;
        return false;
    }
    ASTEnumDecl& result = declaration->as.enum_decl;
    const uint32_t count = in.u32();
    if (!in.count(count)) return false;
    result.variant_count = count;
    result.variants = count ? static_cast<ASTEnumVariant*>(
                                  arena_alloc(arena, sizeof(ASTEnumVariant) * count))
                            : nullptr;
    if (count && !result.variants) {
        in.ok = false;
        return false;
    }
    for (uint32_t i = 0; i < count; ++i) {
        ASTEnumVariant& variant = result.variants[i];
        memset(&variant, 0, sizeof(variant));
        const std::string name = in.string();
        variant.name = arena_string(arena, name);
        if (!name.empty() && !variant.name) {
            in.ok = false;
            return false;
        }
        variant.name_length = name.size();
        variant.has_data = in.u8();
        variant.is_struct_variant = in.u8();
        const uint32_t tuple_count = in.u32();
        if (!in.count(tuple_count)) return false;
        variant.tuple_type_count = tuple_count;
        variant.tuple_types = tuple_count
                                  ? static_cast<ASTTypeExpr**>(
                                        arena_alloc(arena, sizeof(ASTTypeExpr*) * tuple_count))
                                  : nullptr;
        if (tuple_count && !variant.tuple_types) {
            in.ok = false;
            return false;
        }
        for (uint32_t j = 0; j < tuple_count; ++j) {
            variant.tuple_types[j] = read_ast_type_expr(in, arena);
        }
        const uint32_t field_count = in.u32();
        if (!in.count(field_count)) return false;
        variant.field_count = field_count;
        variant.fields = field_count
                             ? static_cast<ASTStructFieldDecl*>(
                                   arena_alloc(arena, sizeof(ASTStructFieldDecl) * field_count))
                             : nullptr;
        if (field_count && !variant.fields) {
            in.ok = false;
            return false;
        }
        for (uint32_t j = 0; j < field_count; ++j) {
            ASTStructFieldDecl& field = variant.fields[j];
            memset(&field, 0, sizeof(field));
            const std::string field_name = in.string();
            field.name = arena_string(arena, field_name);
            if (!field_name.empty() && !field.name) {
                in.ok = false;
                return false;
            }
            field.name_length = field_name.size();
            const std::string type_name = in.string();
            field.type_name = arena_string(arena, type_name);
            if (!type_name.empty() && !field.type_name) {
                in.ok = false;
                return false;
            }
            field.type_name_length = type_name.size();
            field.type_expr = read_ast_type_expr(in, arena);
            field.is_public = in.u8();
            field.is_readonly = in.u8();
        }
    }
    return in.ok;
}

std::filesystem::path weak_canonical(const char* value) {
    std::error_code error;
    auto result = std::filesystem::weakly_canonical(value, error);
    return error ? std::filesystem::path(value).lexically_normal() : result;
}

bool relative_identity(const VJModuleLoader* loader, const char* path, std::string* identity) {
    if (!loader || !path || !identity) return false;
    const auto candidate = weak_canonical(path);
    const auto try_root = [&](const char* root, const char* prefix) {
        if (!root || !*root) return false;
        std::error_code error;
        const auto relative = std::filesystem::relative(candidate, weak_canonical(root), error);
        if (error || relative.empty() || *relative.begin() == "..") return false;
        *identity = std::string(prefix) + relative.generic_string();
        return true;
    };
    if (try_root(loader->config.std_lib_path, "std/")) return true;
    // The installed Express/std package is a sibling of std_lib_path rather
    // than a child of std_lib_path itself. During a build, that sibling may
    // still be the repository's `stdlib/` directory. Classify it through the
    // loader's package search roots before falling back to project/; otherwise
    // a relocatable module pack records `project/stdlib/...` and cannot be
    // resolved by an application whose project root is elsewhere.
    const auto project_root = loader->config.project_root
        ? weak_canonical(loader->config.project_root)
        : std::filesystem::path();
    for (size_t i = 0; i < loader->config.search_path_count; ++i) {
        const char* configured_root = loader->config.search_paths[i];
        if (!configured_root || configured_root[0] == '\0') continue;
        std::filesystem::path search_root(configured_root);
        if (search_root.is_relative() && loader->config.project_root) {
            search_root = std::filesystem::path(loader->config.project_root) / search_root;
        }
        // The conventional `.` search path is the project root itself. It is
        // not a package boundary and must not shadow project/ identities.
        if (!project_root.empty() && weak_canonical(search_root.string().c_str()) == project_root) {
            continue;
        }
        const std::string search_root_string = search_root.string();
        if (try_root(search_root_string.c_str(), "package/")) return true;
    }
    if (try_root(loader->config.project_root, "project/")) return true;
    return false;
}

bool resolve_identity(const VJModuleLoader* loader, const std::string& identity,
                      std::string* resolved) {
    if (!loader || !resolved) return false;
    std::vector<std::filesystem::path> candidates;
    if (identity.rfind("std/", 0) == 0 && loader->config.std_lib_path) {
        candidates.emplace_back(std::filesystem::path(loader->config.std_lib_path) /
                                identity.substr(4));
    } else if (identity.rfind("project/", 0) == 0 && loader->config.project_root) {
        candidates.emplace_back(std::filesystem::path(loader->config.project_root) /
                                identity.substr(8));
    } else if (identity.rfind("package/", 0) == 0) {
        for (size_t i = 0; i < loader->config.search_path_count; ++i) {
            std::filesystem::path root(loader->config.search_paths[i]);
            if (root.is_relative() && loader->config.project_root &&
                loader->config.project_root[0] != '\0') {
                root = std::filesystem::path(loader->config.project_root) / root;
            }
            candidates.emplace_back(root / identity.substr(8));
        }
    } else {
        return false;
    }
    std::error_code error;
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_regular_file(candidate, error) && !error) {
            *resolved = weak_canonical(candidate.string().c_str()).string();
            return true;
        }
        error.clear();
    }
    return false;
}

bool skip_ast_type_expr(Reader& in) {
    const uint8_t kind_value = in.u8();
    if (!in.ok || kind_value == kNullASTTypeExpr) return in.ok;
    if (kind_value > static_cast<uint8_t>(ASTTypeExprKind::AST_TYPE_REFERENCE)) {
        in.ok = false;
        return false;
    }
    const auto kind = static_cast<ASTTypeExprKind>(kind_value);
    switch (kind) {
        case ASTTypeExprKind::AST_TYPE_PRIMITIVE:
        case ASTTypeExprKind::AST_TYPE_NAMED:
        case ASTTypeExprKind::AST_TYPE_GENERIC_PARAM:
            (void)in.string();
            break;
        case ASTTypeExprKind::AST_TYPE_APPLIED: {
            if (!skip_ast_type_expr(in)) return false;
            const uint32_t count = in.u32();
            if (!in.count(count)) return false;
            for (uint32_t i = 0; i < count; ++i) {
                if (!skip_ast_type_expr(in)) return false;
            }
            break;
        }
        case ASTTypeExprKind::AST_TYPE_ARRAY:
            if (!skip_ast_type_expr(in)) return false;
            (void)in.i64();
            break;
        case ASTTypeExprKind::AST_TYPE_FUNCTION: {
            const uint32_t count = in.u32();
            if (!in.count(count)) return false;
            for (uint32_t i = 0; i < count; ++i) {
                (void)in.string();
                if (!skip_ast_type_expr(in)) return false;
            }
            (void)in.u8();
            if (!skip_ast_type_expr(in)) return false;
            break;
        }
        case ASTTypeExprKind::AST_TYPE_NULLABLE:
            return skip_ast_type_expr(in);
        case ASTTypeExprKind::AST_TYPE_UNION: {
            const uint32_t count = in.u32();
            if (!in.count(count)) return false;
            for (uint32_t i = 0; i < count; ++i) {
                if (!skip_ast_type_expr(in)) return false;
            }
            break;
        }
        case ASTTypeExprKind::AST_TYPE_POINTER:
        case ASTTypeExprKind::AST_TYPE_REFERENCE:
            return skip_ast_type_expr(in);
    }
    return in.ok;
}

bool skip_enum_decl(Reader& in) {
    const uint32_t count = in.u32();
    if (!in.count(count)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        (void)in.string();
        (void)in.u8();
        (void)in.u8();
        const uint32_t tuple_count = in.u32();
        if (!in.count(tuple_count)) return false;
        for (uint32_t j = 0; j < tuple_count; ++j) {
            if (!skip_ast_type_expr(in)) return false;
        }
        const uint32_t field_count = in.u32();
        if (!in.count(field_count)) return false;
        for (uint32_t j = 0; j < field_count; ++j) {
            (void)in.string();
            (void)in.string();
            if (!skip_ast_type_expr(in)) return false;
            (void)in.u8();
            (void)in.u8();
        }
    }
    return in.ok;
}

struct SemanticPackModuleIndex {
    size_t record_at = 0;
    std::string identity;
    std::string resolved_path;
    std::vector<std::string> imports;
    std::vector<uint32_t> type_roots;
};

bool scan_semantic_pack_module_record(
    Reader& in, const VJModuleLoader* loader, uint32_t type_count,
    SemanticPackModuleIndex* index) {
    if (!index) return false;
    index->record_at = in.at;
    index->identity = in.string();
    (void)in.string();
    (void)in.u64();
    (void)in.u64();
    (void)in.u64();
    (void)in.string();
    (void)in.string();
    if (!in.ok || !resolve_identity(loader, index->identity, &index->resolved_path)) {
        if (debug_enabled()) {
            fprintf(stderr, "[semantic-pack] index identity unresolved: %s\n",
                    index->identity.c_str());
        }
        return false;
    }
    const uint32_t import_count = in.u32();
    if (!in.count(import_count)) return false;
    index->imports.reserve(import_count);
    for (uint32_t j = 0; j < import_count; ++j) {
        const uint8_t import_kind = in.u8();
        if (import_kind > static_cast<uint8_t>(IMPORT_SIDE_EFFECT)) return false;
        index->imports.push_back(in.string());
        (void)in.string();
        const uint32_t specifier_count = in.u32();
        if (!in.count(specifier_count)) return false;
        for (uint32_t k = 0; k < specifier_count; ++k) {
            (void)in.string();
            (void)in.string();
        }
    }
    const uint32_t symbol_count = in.u32();
    if (!in.count(symbol_count)) return false;
    for (uint32_t j = 0; j < symbol_count; ++j) {
        (void)in.string();
        const uint32_t kind = in.u32();
        (void)in.u32();
        (void)in.u32();
        (void)in.u32();
        const uint32_t type_id = in.u32();
        if (type_id > type_count) in.ok = false;
        if (type_id != 0) index->type_roots.push_back(type_id);
        (void)in.string();
        (void)in.u32();
        (void)in.u32();
        const uint8_t has_async_result_type = in.u8();
        if (has_async_result_type && !skip_ast_type_expr(in)) return false;
        if (kind == static_cast<uint32_t>(SYMBOL_ENUM) && !skip_enum_decl(in)) {
            return false;
        }
    }
    const uint32_t export_count = in.u32();
    if (!in.count(export_count)) return false;
    for (uint32_t j = 0; j < export_count; ++j) {
        (void)in.string();
        (void)in.string();
        (void)in.string();
        (void)in.string();
        (void)in.u8();
        (void)in.u8();
        (void)in.u8();
        (void)in.u8();
        const uint8_t has_alias_declaration = in.u8();
        if (has_alias_declaration > 1) return false;
        if (has_alias_declaration) {
            (void)in.string();
            const uint32_t type_param_count = in.u32();
            if (!in.count(type_param_count)) return false;
            for (uint32_t k = 0; k < type_param_count; ++k) {
                (void)in.string();
                if (!skip_ast_type_expr(in) || !skip_ast_type_expr(in)) return false;
            }
            if (!skip_ast_type_expr(in)) return false;
        }
    }
    return in.ok;
}

bool file_fingerprint(const std::string& path, uint64_t* hash_out, uint64_t* size_out) {
    FILE* stream = fopen(path.c_str(), "rb");
    if (!stream) return false;
    uint64_t hash = kFnvOffset;
    uint64_t size = 0;
    unsigned char buffer[16384];
    while (true) {
        const size_t count = fread(buffer, 1, sizeof(buffer), stream);
        for (size_t i = 0; i < count; ++i) { hash ^= buffer[i]; hash *= kFnvPrime; }
        size += count;
        if (count != sizeof(buffer)) break;
    }
    const bool ok = !ferror(stream) && fclose(stream) == 0;
    if (ok) { *hash_out = hash; *size_out = size; }
    return ok;
}

bool file_metadata(const std::string& path, uint64_t* size_out, uint64_t* write_time_out) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error) return false;
    const auto write_time = std::filesystem::last_write_time(path, error);
    if (error) return false;
    if (size_out) *size_out = static_cast<uint64_t>(size);
    if (write_time_out) {
        *write_time_out = static_cast<uint64_t>(write_time.time_since_epoch().count());
    }
    return true;
}

// A dependency aggregate is an executable package owner, not an arbitrary
// file whose bytes happen to have been fingerprinted. Require the checked
// package envelope before accepting the aggregate claim.
bool checked_package_image_header(const std::string& path) {
    FILE* stream = fopen(path.c_str(), "rb");
    if (!stream) return false;
    unsigned char header[24] = {};
    const bool read = fread(header, 1, sizeof(header), stream) == sizeof(header);
    const bool closed = fclose(stream) == 0;
    if (!read || !closed) return false;
    const uint32_t magic = uint32_t(header[0]) |
        (uint32_t(header[1]) << 8) | (uint32_t(header[2]) << 16) |
        (uint32_t(header[3]) << 24);
    const uint32_t version = uint32_t(header[4]) |
        (uint32_t(header[5]) << 8) | (uint32_t(header[6]) << 16) |
        (uint32_t(header[7]) << 24);
    if (magic != 0x50434a56U || version < 5U || version > 13U) return false;
    uint64_t payload_size = 0;
    for (unsigned index = 0; index < 8; ++index)
        payload_size |= uint64_t(header[16 + index]) << (index * 8);
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    return !error && size >= 88U && payload_size > 0 &&
           payload_size <= static_cast<uint64_t>(size - 88U);
}

struct SymbolRecord {
    const Symbol* symbol = nullptr;
};

void collect_symbol(Symbol* symbol, void* userdata) {
    auto* records = static_cast<std::vector<SymbolRecord>*>(userdata);
    // Package-indexed exports are source-owned declarations that may carry
    // the builtin bit because the package binder seeded their namespace.
    // They are part of the published semantic interface and must not be
    // filtered like intrinsic-only or imported symbols.
    if (!symbol || (symbol->flags & SYMBOL_FLAG_IMPORTED) ||
        ((symbol->flags & SYMBOL_FLAG_BUILTIN) &&
         !(symbol->flags & SYMBOL_FLAG_PACKAGE_INDEXED))) return;
    for (const Symbol* current = symbol; current; current = current->overload_next) {
        records->push_back({current});
    }
}

struct TypeGraph {
    std::vector<const Type*> types;
    std::unordered_map<const Type*, uint32_t> ids;

    uint32_t add(const Type* type) {
        if (!type) return 0;
        const auto found = ids.find(type);
        if (found != ids.end()) return found->second;
        const uint32_t id = static_cast<uint32_t>(types.size() + 1);
        ids.emplace(type, id);
        types.push_back(type);
        const auto params = [&](const TypeParam* values, size_t count) {
            for (size_t i = 0; i < count; ++i) { add(values[i].constraint); add(values[i].default_type); }
        };
        switch (type->kind) {
            case TypeKind::TYPE_ARRAY: add(type->as.array.element_type); break;
            case TypeKind::TYPE_TASK: add(type->as.task.result_type); break;
            case TypeKind::TYPE_FUNCTION:
                for (size_t i = 0; i < type->as.function.param_count; ++i) add(type->as.function.param_types[i]);
                add(type->as.function.return_type);
                params(type->as.function.type_params, type->as.function.type_param_count);
                break;
            case TypeKind::TYPE_STRUCT:
                for (size_t i = 0; i < type->as.structure.field_count; ++i) add(type->as.structure.fields[i].type);
                for (size_t i = 0; i < type->as.structure.checked_enum_constructor_count; ++i)
                    add(type->as.structure.checked_enum_constructors[i]);
                params(type->as.structure.type_params, type->as.structure.type_param_count);
                for (size_t i = 0; i < type->as.structure.applied_arg_count; ++i) add(type->as.structure.applied_args[i]);
                for (size_t i = 0; i < type->as.structure.implemented_interface_count; ++i) add(type->as.structure.implemented_interfaces[i]);
                break;
            case TypeKind::TYPE_INTERFACE:
                for (size_t i = 0; i < type->as.interface_type.method_count; ++i) {
                    const auto& method = type->as.interface_type.methods[i];
                    for (size_t j = 0; j < method.param_count; ++j) add(method.param_types[j]);
                    add(method.return_type);
                }
                for (size_t i = 0; i < type->as.interface_type.field_count; ++i) add(type->as.interface_type.fields[i].type);
                for (size_t i = 0; i < type->as.interface_type.base_count; ++i) add(type->as.interface_type.base_interfaces[i]);
                params(type->as.interface_type.type_params, type->as.interface_type.type_param_count);
                for (size_t i = 0; i < type->as.interface_type.applied_arg_count; ++i) add(type->as.interface_type.applied_args[i]);
                break;
            case TypeKind::TYPE_UNION:
                for (size_t i = 0; i < type->as.union_type.variant_count; ++i) add(type->as.union_type.variants[i]);
                break;
            case TypeKind::TYPE_POINTER: add(type->as.pointer.pointee_type); break;
            case TypeKind::TYPE_REFERENCE: add(type->as.reference.referenced_type); break;
            case TypeKind::TYPE_VAR:
                add(type->as.var.resolved);
                add(type->as.var.origin);
                break;
            case TypeKind::TYPE_ALIAS:
                add(type->as.alias.aliased_type);
                params(type->as.alias.type_params, type->as.alias.type_param_count);
                break;
            default: break;
        }
        return id;
    }

    uint32_t get(const Type* type) const {
        if (!type) return 0;
        const auto found = ids.find(type);
        return found == ids.end() ? 0 : found->second;
    }
};

void write_type_params(Writer& out, const TypeGraph& graph, const TypeParam* params, size_t count) {
    out.u32(static_cast<uint32_t>(count));
    for (size_t i = 0; i < count; ++i) {
        out.string(params[i].name, params[i].name_length);
        out.u32(graph.get(params[i].constraint));
        out.u32(graph.get(params[i].default_type));
    }
}

bool write_type(Writer& out, const TypeGraph& graph, const Type* type, const VJModuleLoader* loader) {
    out.u8(static_cast<uint8_t>(type->kind));
    out.u32(type->flags);
    out.u32(type->id);
    switch (type->kind) {
        case TypeKind::TYPE_ARRAY:
            out.u32(graph.get(type->as.array.element_type)); out.i64(type->as.array.size); break;
        case TypeKind::TYPE_TASK:
            out.u32(graph.get(type->as.task.result_type)); break;
        case TypeKind::TYPE_FUNCTION:
            out.u32(static_cast<uint32_t>(type->as.function.param_count));
            for (size_t i = 0; i < type->as.function.param_count; ++i) out.u32(graph.get(type->as.function.param_types[i]));
            out.u32(static_cast<uint32_t>(type->as.function.min_arity));
            out.u32(graph.get(type->as.function.return_type)); out.u8(type->as.function.is_variadic);
            write_type_params(out, graph, type->as.function.type_params, type->as.function.type_param_count);
            break;
        case TypeKind::TYPE_STRUCT:
            out.string(type->as.structure.name, type->as.structure.name_length);
            out.u32(static_cast<uint32_t>(type->as.structure.field_count));
            for (size_t i = 0; i < type->as.structure.field_count; ++i) {
                const auto& field = type->as.structure.fields[i];
                out.string(field.name, field.name_length); out.u32(graph.get(field.type));
                out.u8(field.is_optional); out.u8(field.is_readonly);
            }
            write_type_params(out, graph, type->as.structure.type_params, type->as.structure.type_param_count);
            out.u32(static_cast<uint32_t>(type->as.structure.applied_arg_count));
            for (size_t i = 0; i < type->as.structure.applied_arg_count; ++i) out.u32(graph.get(type->as.structure.applied_args[i]));
            out.u32(static_cast<uint32_t>(type->as.structure.implemented_interface_count));
            for (size_t i = 0; i < type->as.structure.implemented_interface_count; ++i) out.u32(graph.get(type->as.structure.implemented_interfaces[i]));
            {
                std::string owner_identity;
                if (type->as.structure.defining_module_path &&
                    !relative_identity(loader, type->as.structure.defining_module_path, &owner_identity)) return false;
                const bool owned = type->as.structure.definition_declaration ||
                    type->as.structure.defining_module_path || type->as.structure.has_declaration_offset;
                if (owned && (!type->as.structure.has_declaration_offset || owner_identity.empty())) return false;
                out.string(owner_identity.data(), owner_identity.size());
            }
            out.u8(type->as.structure.has_declaration_offset);
            out.u64(type->as.structure.declaration_offset);
            out.u32(static_cast<uint32_t>(type->as.structure.checked_enum_constructor_count));
            for (size_t i = 0; i < type->as.structure.checked_enum_constructor_count; ++i)
                out.u32(graph.get(type->as.structure.checked_enum_constructors[i]));
            break;
        case TypeKind::TYPE_INTERFACE:
            out.string(type->as.interface_type.name, type->as.interface_type.name_length);
            out.u32(static_cast<uint32_t>(type->as.interface_type.method_count));
            for (size_t i = 0; i < type->as.interface_type.method_count; ++i) {
                const auto& method = type->as.interface_type.methods[i];
                out.string(method.name, method.name_length); out.u32(static_cast<uint32_t>(method.param_count));
                for (size_t j = 0; j < method.param_count; ++j) out.u32(graph.get(method.param_types[j]));
                out.u32(graph.get(method.return_type)); out.u8(method.is_static);
            }
            out.u32(static_cast<uint32_t>(type->as.interface_type.field_count));
            for (size_t i = 0; i < type->as.interface_type.field_count; ++i) {
                const auto& field = type->as.interface_type.fields[i];
                out.string(field.name, field.name_length); out.u32(graph.get(field.type)); out.u8(field.is_readonly);
            }
            out.u32(static_cast<uint32_t>(type->as.interface_type.base_count));
            for (size_t i = 0; i < type->as.interface_type.base_count; ++i) out.u32(graph.get(type->as.interface_type.base_interfaces[i]));
            write_type_params(out, graph, type->as.interface_type.type_params, type->as.interface_type.type_param_count);
            out.u32(static_cast<uint32_t>(type->as.interface_type.applied_arg_count));
            for (size_t i = 0; i < type->as.interface_type.applied_arg_count; ++i) out.u32(graph.get(type->as.interface_type.applied_args[i]));
            out.u8(type->as.interface_type.generic_abi);
            break;
        case TypeKind::TYPE_UNION:
            out.string(type->as.union_type.name, type->as.union_type.name_length);
            out.u32(static_cast<uint32_t>(type->as.union_type.variant_count));
            for (size_t i = 0; i < type->as.union_type.variant_count; ++i) out.u32(graph.get(type->as.union_type.variants[i]));
            break;
        case TypeKind::TYPE_POINTER: out.u32(graph.get(type->as.pointer.pointee_type)); out.u8(type->as.pointer.is_mutable); break;
        case TypeKind::TYPE_REFERENCE: out.u32(graph.get(type->as.reference.referenced_type)); out.u8(type->as.reference.is_mutable); break;
        case TypeKind::TYPE_VAR:
            out.u32(type->as.var.id);
            out.u32(graph.get(type->as.var.resolved));
            out.string(type->as.var.name);
            out.u32(graph.get(type->as.var.origin));
            break;
        case TypeKind::TYPE_ALIAS:
            out.string(type->as.alias.name, type->as.alias.name_length); out.u32(graph.get(type->as.alias.aliased_type));
            write_type_params(out, graph, type->as.alias.type_params, type->as.alias.type_param_count); out.u8(type->as.alias.is_resolved); break;
        default: break;
    }
    return true;
}

Type* primitive_type(TypeContext* context, TypeKind kind) {
    switch (kind) {
        case TypeKind::TYPE_VOID: return type_void(context);
        case TypeKind::TYPE_NULL: return type_null(context);
        case TypeKind::TYPE_BOOL: return type_bool(context);
        case TypeKind::TYPE_INT: return type_int(context);
        case TypeKind::TYPE_FLOAT: return type_float(context);
        case TypeKind::TYPE_STRING: return type_string(context);
        case TypeKind::TYPE_BYTES: return context ? context->type_bytes : nullptr;
        case TypeKind::TYPE_ANY: return type_any(context);
        case TypeKind::TYPE_OBJECT: return type_object(context);
        case TypeKind::TYPE_NEVER: return type_never(context);
        case TypeKind::TYPE_UNKNOWN: return type_unknown(context);
        case TypeKind::TYPE_ERROR: return type_error(context);
        default: return nullptr;
    }
}

Type* type_ref(const std::vector<Type*>& types, uint32_t id, Reader& in) {
    if (id == 0) return nullptr;
    if (id > types.size() || !types[id - 1]) { in.ok = false; return nullptr; }
    return types[id - 1];
}

TypeParam* read_type_params(Reader& in, Arena* arena, const std::vector<Type*>& types, size_t* count_out) {
    const uint32_t count = in.u32();
    if (!in.count(count)) return nullptr;
    auto* params = count ? static_cast<TypeParam*>(arena_alloc(arena, sizeof(TypeParam) * count)) : nullptr;
    if (count && !params) { in.ok = false; return nullptr; }
    for (uint32_t i = 0; i < count; ++i) {
        memset(&params[i], 0, sizeof(TypeParam));
        const auto name = in.string(); params[i].name = arena_string(arena, name); params[i].name_length = name.size();
        if (!name.empty() && !params[i].name) { in.ok = false; return nullptr; }
        params[i].constraint = type_ref(types, in.u32(), in); params[i].default_type = type_ref(types, in.u32(), in);
    }
    *count_out = count;
    return params;
}

ASTTypeExpr* ast_type_from_type(Arena* arena, const Type* type) {
    if (!type) return nullptr;
    auto* expr = static_cast<ASTTypeExpr*>(arena_alloc(arena, sizeof(ASTTypeExpr)));
    if (!expr) return nullptr;
    memset(expr, 0, sizeof(*expr));
    const auto named = [&](const char* name, size_t length, ASTTypeExprKind kind) {
        expr->kind = kind; expr->as.named.name = name; expr->as.named.length = length;
    };
    const auto applied = [&](const char* name, size_t name_length,
                             Type* const* arguments, size_t argument_count) {
        if (argument_count == 0) {
            named(name, name_length, ASTTypeExprKind::AST_TYPE_NAMED);
            return true;
        }
        auto* base = static_cast<ASTTypeExpr*>(arena_alloc(arena, sizeof(ASTTypeExpr)));
        auto** args = static_cast<ASTTypeExpr**>(
            arena_alloc(arena, sizeof(ASTTypeExpr*) * argument_count));
        if (!base || !args) return false;
        memset(base, 0, sizeof(*base));
        base->kind = ASTTypeExprKind::AST_TYPE_NAMED;
        base->as.named.name = name;
        base->as.named.length = name_length;
        for (size_t index = 0; index < argument_count; ++index) {
            args[index] = ast_type_from_type(arena, arguments[index]);
            if (!args[index]) return false;
        }
        expr->kind = ASTTypeExprKind::AST_TYPE_APPLIED;
        expr->as.applied.base = base;
        expr->as.applied.type_args = args;
        expr->as.applied.arg_count = argument_count;
        return true;
    };
    switch (type->kind) {
        case TypeKind::TYPE_VOID: named("void", 4, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_NULL: named("null", 4, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_BOOL: named("bool", 4, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_INT: named("int", 3, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_FLOAT: named("float", 5, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_STRING: named("string", 6, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_BYTES: named("bytes", 5, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_ANY: named("any", 3, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_OBJECT: named("object", 6, ASTTypeExprKind::AST_TYPE_PRIMITIVE); break;
        case TypeKind::TYPE_TASK: {
            auto* base = static_cast<ASTTypeExpr*>(arena_alloc(arena, sizeof(ASTTypeExpr)));
            auto* args = static_cast<ASTTypeExpr**>(arena_alloc(arena, sizeof(ASTTypeExpr*)));
            if (!base || !args) return nullptr;
            memset(base, 0, sizeof(*base));
            base->kind = ASTTypeExprKind::AST_TYPE_NAMED;
            base->as.named.name = "Task";
            base->as.named.length = 4;
            args[0] = ast_type_from_type(arena, type->as.task.result_type);
            if (!args[0]) return nullptr;
            expr->kind = ASTTypeExprKind::AST_TYPE_APPLIED;
            expr->as.applied.base = base;
            expr->as.applied.type_args = args;
            expr->as.applied.arg_count = 1;
            break;
        }
        case TypeKind::TYPE_ARRAY:
            expr->kind = ASTTypeExprKind::AST_TYPE_ARRAY; expr->as.array.element_type = ast_type_from_type(arena, type->as.array.element_type); expr->as.array.size = type->as.array.size; break;
        case TypeKind::TYPE_POINTER:
            expr->kind = ASTTypeExprKind::AST_TYPE_POINTER; expr->as.pointer.pointee = ast_type_from_type(arena, type->as.pointer.pointee_type); break;
        case TypeKind::TYPE_REFERENCE:
            expr->kind = ASTTypeExprKind::AST_TYPE_REFERENCE; expr->as.pointer.pointee = ast_type_from_type(arena, type->as.reference.referenced_type); break;
        case TypeKind::TYPE_UNION:
            expr->kind = ASTTypeExprKind::AST_TYPE_UNION; expr->as.union_type.member_count = type->as.union_type.variant_count;
            expr->as.union_type.members = static_cast<ASTTypeExpr**>(arena_alloc(arena, sizeof(ASTTypeExpr*) * type->as.union_type.variant_count));
            for (size_t i = 0; i < type->as.union_type.variant_count; ++i) expr->as.union_type.members[i] = ast_type_from_type(arena, type->as.union_type.variants[i]);
            break;
        case TypeKind::TYPE_STRUCT:
            if (!applied(type->as.structure.name, type->as.structure.name_length,
                         type->as.structure.applied_args,
                         type->as.structure.applied_arg_count)) return nullptr;
            break;
        case TypeKind::TYPE_INTERFACE:
            if (!applied(type->as.interface_type.name,
                         type->as.interface_type.name_length,
                         type->as.interface_type.applied_args,
                         type->as.interface_type.applied_arg_count)) return nullptr;
            break;
        case TypeKind::TYPE_VAR: named(type->as.var.name ? type->as.var.name : "T", type->as.var.name ? strlen(type->as.var.name) : 1, ASTTypeExprKind::AST_TYPE_GENERIC_PARAM); break;
        case TypeKind::TYPE_ALIAS: named(type->as.alias.name, type->as.alias.name_length, ASTTypeExprKind::AST_TYPE_NAMED); break;
        default: named("unknown", 7, ASTTypeExprKind::AST_TYPE_NAMED); break;
    }
    if (expr && (type->flags & type_flag_bits(TypeFlags::TYPE_FLAG_NULLABLE))) {
        auto* nullable = static_cast<ASTTypeExpr*>(arena_alloc(arena, sizeof(ASTTypeExpr)));
        if (!nullable) return nullptr;
        memset(nullable, 0, sizeof(*nullable));
        nullable->kind = ASTTypeExprKind::AST_TYPE_NULLABLE;
        nullable->as.nullable.inner = expr;
        return nullable;
    }
    return expr;
}

ASTTypeParam* ast_type_params_from_type_params(Arena* arena, const TypeParam* params,
                                               size_t count) {
    if (!params || count == 0) return nullptr;
    auto* result = static_cast<ASTTypeParam*>(arena_alloc(arena, sizeof(ASTTypeParam) * count));
    if (!result) return nullptr;
    for (size_t i = 0; i < count; ++i) {
        memset(&result[i], 0, sizeof(result[i]));
        result[i].name = params[i].name;
        result[i].name_length = params[i].name_length;
        result[i].constraint = ast_type_from_type(arena, params[i].constraint);
        result[i].default_type = ast_type_from_type(arena, params[i].default_type);
    }
    ast_bind_generic_type_param_metadata(result, count);
    return result;
}

ASTDecl* synthesize_decl(Arena* arena, Symbol* symbol) {
    if (!symbol || !symbol->name) return nullptr;
    auto* decl = static_cast<ASTDecl*>(arena_alloc(arena, sizeof(ASTDecl)));
    if (!decl) return nullptr;
    memset(decl, 0, sizeof(*decl));
    decl->visibility.level = symbol->visibility;
    if (symbol->kind == SYMBOL_FUNCTION && symbol->type && symbol->type->kind == TypeKind::TYPE_FUNCTION) {
        decl->type = ASTDeclType::DECL_FUNCTION;
        auto& func = decl->as.func; func.name = symbol->name; func.name_length = strlen(symbol->name);
        const auto& type = symbol->type->as.function; func.param_count = type.param_count;
        func.type_param_count = type.type_param_count;
        func.type_params = ast_type_params_from_type_params(arena, type.type_params,
                                                            type.type_param_count);
        if (type.type_param_count > 0 && !func.type_params) return nullptr;
        func.params = type.param_count ? static_cast<ASTParam*>(arena_alloc(arena, sizeof(ASTParam) * type.param_count)) : nullptr;
        for (size_t i = 0; i < type.param_count; ++i) {
            memset(&func.params[i], 0, sizeof(ASTParam));
            const auto name = std::string("arg") + std::to_string(i); func.params[i].name = arena_string(arena, name); func.params[i].name_length = name.size();
            func.params[i].type_expr = ast_type_from_type(arena, type.param_types[i]);
            if (i >= type.min_arity) func.params[i].default_expr = ast_null_lit(arena, {});
        }
        func.return_type_expr = ast_type_from_type(arena, type.return_type); func.is_variadic = type.is_variadic;
        func.is_exported = (symbol->flags & SYMBOL_FLAG_EXPORTED) != 0;
        func.is_async = (symbol->flags & SYMBOL_FLAG_ASYNC) != 0 ||
                        vj_function_effect_has(symbol->function_effects,
                                               VJ_FUNCTION_EFFECT_ASYNC);
        func.was_async = func.is_async;
        ast_bind_generic_type_params_to_decl(decl, func.type_params, func.type_param_count);
        return decl;
    }
    if ((symbol->kind == SYMBOL_VARIABLE || symbol->kind == SYMBOL_CONSTANT) && symbol->type) {
        decl->type = ASTDeclType::DECL_VARIABLE; auto& var = decl->as.var;
        var.name = symbol->name; var.name_length = strlen(symbol->name); var.type_expr = ast_type_from_type(arena, symbol->type);
        var.is_mutable = (symbol->flags & SYMBOL_FLAG_MUTABLE) != 0; var.binding_kind = symbol->kind == SYMBOL_CONSTANT ? ASTBindingKind::AST_BINDING_CONST : (var.is_mutable ? ASTBindingKind::AST_BINDING_MUT : ASTBindingKind::AST_BINDING_LET);
        return decl;
    }
    if ((symbol->kind == SYMBOL_STRUCT || symbol->kind == SYMBOL_TYPE) &&
        symbol->type && symbol->type->kind == TypeKind::TYPE_STRUCT) {
        decl->type = ASTDeclType::DECL_STRUCT; auto& value = decl->as.struct_decl; const auto& type = symbol->type->as.structure;
        // The semantic-pack reader reconstructs declarations from the
        // serialized type graph.  Preserve the source identity carried by
        // the nominal type; host-contract publication authenticates a packed
        // declaration against this exact byte offset.
        if (type.has_declaration_offset) decl->location.offset = type.declaration_offset;
        value.type_param_count = type.type_param_count;
        value.type_params = ast_type_params_from_type_params(arena, type.type_params,
                                                              type.type_param_count);
        if (type.type_param_count > 0 && !value.type_params) return nullptr;
        value.name = symbol->name; value.name_length = strlen(symbol->name); value.field_count = type.field_count;
        value.fields = type.field_count ? static_cast<ASTStructFieldDecl*>(arena_alloc(arena, sizeof(ASTStructFieldDecl) * type.field_count)) : nullptr;
        for (size_t i = 0; i < type.field_count; ++i) { memset(&value.fields[i], 0, sizeof(ASTStructFieldDecl)); value.fields[i].name = type.fields[i].name; value.fields[i].name_length = type.fields[i].name_length; value.fields[i].type_expr = ast_type_from_type(arena, type.fields[i].type); value.fields[i].is_readonly = type.fields[i].is_readonly; value.fields[i].is_public = true; }
        return decl;
    }
    if ((symbol->kind == SYMBOL_INTERFACE || symbol->kind == SYMBOL_TYPE) &&
        symbol->type && symbol->type->kind == TypeKind::TYPE_INTERFACE) {
        decl->type = ASTDeclType::DECL_INTERFACE; auto& value = decl->as.interface_decl;
        const auto& type = symbol->type->as.interface_type;
        value.name = symbol->name; value.name_length = strlen(symbol->name);
        value.type_param_count = type.type_param_count;
        value.type_params = ast_type_params_from_type_params(arena, type.type_params,
                                                              type.type_param_count);
        if (type.type_param_count > 0 && !value.type_params) return nullptr;
        return decl;
    }
    if ((symbol->kind == SYMBOL_TYPE_ALIAS || symbol->kind == SYMBOL_TYPE) &&
        symbol->type && symbol->type->kind == TypeKind::TYPE_ALIAS) {
        decl->type = ASTDeclType::DECL_TYPE_ALIAS; auto& value = decl->as.type_alias;
        const auto& type = symbol->type->as.alias;
        value.name = symbol->name; value.name_length = strlen(symbol->name);
        value.type_param_count = type.type_param_count;
        value.type_params = ast_type_params_from_type_params(arena, type.type_params,
                                                              type.type_param_count);
        if (type.type_param_count > 0 && !value.type_params) return nullptr;
        value.aliased_type = ast_type_from_type(arena, type.aliased_type); return decl;
    }
    if (symbol->kind == SYMBOL_ENUM) {
        decl->type = ASTDeclType::DECL_ENUM;
        auto& value = decl->as.enum_decl;
        value.name = symbol->name;
        value.name_length = strlen(symbol->name);
        if (symbol->type && symbol->type->kind == TypeKind::TYPE_STRUCT) {
            const auto& type = symbol->type->as.structure;
            if (type.has_declaration_offset) decl->location.offset = type.declaration_offset;
            value.type_param_count = type.type_param_count;
            value.type_params = ast_type_params_from_type_params(
                arena, type.type_params, type.type_param_count);
            if (type.type_param_count > 0 && !value.type_params) return nullptr;
        }
        return decl;
    }
    return nullptr;
}

} // namespace

bool module_semantic_pack_write(VJModuleLoader* loader, const char* output_path,
                                const char* producer_identity,
                                const char* compile_input_fingerprint,
                                VJSemanticPackKind kind) {
    if (!loader || !loader->cache || !output_path || !producer_identity ||
        producer_identity[0] == '\0' || !compile_input_fingerprint ||
        compile_input_fingerprint[0] == '\0') return false;
    struct ModuleRecord { VJModule* module; std::string identity; std::vector<SymbolRecord> symbols; };
    std::vector<ModuleRecord> modules;
    TypeGraph graph;
    for (size_t i = 0; i < loader->cache->module_count; ++i) {
        VJModule* module = loader->cache->module_list[i]; std::string identity;
        if (loader->cli_entry_path && module->resolved_path &&
            strcmp(loader->cli_entry_path, module->resolved_path) == 0) {
            continue;
        }
        if (!module_is_ready_for_semantic_reuse(module) || !relative_identity(loader, module->resolved_path, &identity)) continue;
        // Standard-library modules are a separate installed package boundary.
        // An application interface pack must not shadow them with declaration
        // owners that have no executable body owner.  The consumer resolves
        // these modules through its authenticated stdlib pack or the normal
        // canonical source lane, while this pack owns only application and
        // declared dependency modules.
        if (kind == VJSemanticPackKind::APPLICATION && identity.rfind("std/", 0) == 0) continue;
        ModuleRecord record{module, std::move(identity), {}};
        auto* table = static_cast<SymbolTable*>(module->semantic_symbol_table);
        scope_foreach(table->global_scope, collect_symbol, &record.symbols);
        // The dependency signature pass may publish a primitive return type
        // before the source declaration's nullable wrapper is applied. Repair
        // that lost modifier at the pack boundary so the persisted interface
        // cannot disagree with the source owner during later promotion.
        if (module->semantic_analyzer) {
            for (auto& item : record.symbols) {
                Symbol* symbol = const_cast<Symbol*>(item.symbol);
                if (!symbol || symbol->kind != SYMBOL_FUNCTION || !symbol->type ||
                    symbol->type->kind != TypeKind::TYPE_FUNCTION) continue;
                ASTDecl* declaration = symbol->declaration
                    ? pack_unwrap_export_decl(symbol->declaration) : nullptr;
                if (!declaration || declaration->type != ASTDeclType::DECL_FUNCTION ||
                    !declaration->as.func.return_type_expr) {
                    const ASTProgram* source_ast = module->ast;
                    for (size_t index = 0; source_ast && index < source_ast->decl_count; ++index) {
                        ASTDecl* candidate = pack_unwrap_export_decl(source_ast->declarations[index]);
                        if (candidate && candidate->type == ASTDeclType::DECL_FUNCTION &&
                            candidate->as.func.name && symbol->name &&
                            candidate->as.func.name_length == std::strlen(symbol->name) &&
                            std::strncmp(candidate->as.func.name, symbol->name,
                                         candidate->as.func.name_length) == 0) {
                            declaration = candidate;
                            break;
                        }
                    }
                }
                if (!declaration || declaration->type != ASTDeclType::DECL_FUNCTION ||
                    !declaration->as.func.return_type_expr ||
                    declaration->as.func.return_type_expr->kind != ASTTypeExprKind::AST_TYPE_NULLABLE) continue;
                const auto* inner = declaration->as.func.return_type_expr->as.nullable.inner;
                if (!inner || inner->kind != ASTTypeExprKind::AST_TYPE_PRIMITIVE ||
                    inner->as.named.length != 6 ||
                    std::strncmp(inner->as.named.name, "string", 6) != 0 ||
                    (symbol->type->as.function.return_type->flags &
                     type_flag_bits(TypeFlags::TYPE_FLAG_NULLABLE))) continue;
                Type* nullable_return = type_nullable(module->semantic_analyzer->type_ctx,
                                                       type_string(module->semantic_analyzer->type_ctx));
                if (!nullable_return) continue;
                Type* corrected = type_function(module->semantic_analyzer->type_ctx,
                    symbol->type->as.function.param_types,
                    symbol->type->as.function.param_count, nullable_return,
                    symbol->type->as.function.is_variadic);
                if (corrected) {
                    corrected->as.function.min_arity = symbol->type->as.function.min_arity;
                    corrected->flags = symbol->type->flags;
                    symbol->type = corrected;
                }
            }
        }
        std::sort(record.symbols.begin(), record.symbols.end(), [](const auto& a, const auto& b) { return strcmp(a.symbol->name, b.symbol->name) < 0 || (strcmp(a.symbol->name, b.symbol->name) == 0 && a.symbol->overload_index < b.symbol->overload_index); });
        for (const auto& symbol : record.symbols) graph.add(symbol.symbol->type);
        modules.push_back(std::move(record));
    }
    std::sort(modules.begin(), modules.end(), [](const auto& a, const auto& b) { return a.identity < b.identity; });
    if (modules.empty()) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] no reusable modules\n");
        return false;
    }

    Writer payload;
    const char* aggregate_path = getenv("VJ_BYTECODE_AGGREGATE_OUTPUT");
    uint64_t aggregate_hash = 0;
    uint64_t aggregate_size = 0;
    if (aggregate_path && aggregate_path[0] != '\0' &&
        !file_fingerprint(aggregate_path, &aggregate_hash, &aggregate_size)) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] aggregate fingerprint failed: %s\n", aggregate_path);
        return false;
    }
    if (kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES &&
        (!aggregate_path || aggregate_path[0] == '\0' ||
         !checked_package_image_header(aggregate_path))) {
        // An installed dependency pack without a checked executable owner is
        // only an interface cache. The ordinary product path has no source
        // promotion fallback, so do not publish an unusable package.
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] aggregate owner rejected: %s\n", aggregate_path ? aggregate_path : "(null)");
        return false;
    }
    const std::string aggregate_name = aggregate_path
        ? std::filesystem::path(aggregate_path).filename().string() : std::string();
    payload.string(aggregate_name.data(), aggregate_name.size());
    payload.u64(aggregate_hash);
    payload.u64(aggregate_size);
    payload.u8(static_cast<uint8_t>(kind));
    payload.string(producer_identity);
    payload.string(compile_input_fingerprint);
    payload.u32(static_cast<uint32_t>(graph.types.size()));
    for (const Type* type : graph.types) {
        if (!write_type(payload, graph, type, loader)) return false;
    }
    payload.u32(static_cast<uint32_t>(modules.size()));
    for (const auto& record : modules) {
        payload.string(record.identity.data(), record.identity.size());
        payload.string(record.module->name, record.module->name_length);
        // A module can be hydrated from another semantic pack while this
        // pack is being produced. In that state `module->source` is not a
        // trustworthy copy of the file (and may be absent entirely). The
        // persisted source fingerprint must authenticate the resolved source
        // path that the consumer will reopen, regardless of how the module
        // entered the loader.
        uint64_t source_hash = 0;
        uint64_t source_size = 0;
        uint64_t source_write_time = 0;
        if (!record.module->resolved_path ||
            !file_fingerprint(record.module->resolved_path, &source_hash, &source_size) ||
            !file_metadata(record.module->resolved_path, nullptr, &source_write_time)) {
            if (debug_enabled()) {
                fprintf(stderr, "[semantic-pack] source fingerprint failed: %s\n",
                        record.module->resolved_path ? record.module->resolved_path : "(null)");
            }
            return false;
        }
        payload.u64(source_hash);
        payload.u64(source_size);
        payload.u64(source_write_time);
        payload.string(record.module->interface_fingerprint);
        payload.string(record.module->dependency_interface_fingerprint);
        // Semantic packs are published from the semantic-ready graph, before
        // IR exists. module_get_ast_for_reuse() intentionally exposes ASTs
        // only for IR-ready execution reuse, so using it here erased every
        // transitive import edge and forced pack consumers back to source.
        const ASTProgram* ast = record.module->ast;
        payload.u32(static_cast<uint32_t>(ast ? ast->import_count : 0));
        for (size_t i = 0; ast && i < ast->import_count; ++i) {
            const auto* import = ast->imports[i];
            if (!import || import->kind < IMPORT_MODULE_ALIAS ||
                import->kind > IMPORT_SIDE_EFFECT ||
                (import->specifier_count > 0 && !import->specifiers)) {
                return false;
            }
            payload.u8(static_cast<uint8_t>(import->kind));
            payload.string(import->module_path, import->module_path_length);
            payload.string(import->namespace_alias, import->namespace_alias_length);
            payload.u32(static_cast<uint32_t>(import->specifier_count));
            for (size_t specifier_index = 0;
                 specifier_index < import->specifier_count; ++specifier_index) {
                const VJImportSpecifier& specifier = import->specifiers[specifier_index];
                if ((specifier.name_length > 0 && !specifier.name) ||
                    (specifier.alias_length > 0 && !specifier.alias)) {
                    return false;
                }
                payload.string(specifier.name, specifier.name_length);
                payload.string(specifier.alias, specifier.alias_length);
            }
        }
        payload.u32(static_cast<uint32_t>(record.symbols.size()));
        for (const auto& item : record.symbols) {
            const Symbol* symbol = item.symbol;
            payload.string(symbol->name);
            payload.u32(static_cast<uint32_t>(symbol->kind));
            payload.u32(symbol->flags);
            payload.u32(symbol->function_effects);
            payload.u32(static_cast<uint32_t>(symbol->visibility)); payload.u32(graph.get(symbol->type)); payload.string(symbol->link_name); payload.u32(symbol->overload_index);
            payload.u32(static_cast<uint32_t>(symbol->enum_discriminant));
            const ASTTypeExpr* async_result_type = nullptr;
            if (symbol->kind == SYMBOL_FUNCTION) {
                ASTDecl* declaration = symbol->declaration
                                           ? pack_unwrap_export_decl(symbol->declaration)
                                           : nullptr;
                ASTFuncDecl* function = declaration &&
                                                 declaration->type == ASTDeclType::DECL_FUNCTION
                                             ? &declaration->as.func
                                             : nullptr;
                if (function && function->async_result_type_expr) {
                    async_result_type = function->async_result_type_expr;
                } else {
                    const ASTProgram* module_ast = module_get_ast_for_reuse(record.module);
                    for (size_t declaration_index = 0;
                         module_ast && declaration_index < module_ast->decl_count;
                         ++declaration_index) {
                        ASTDecl* candidate = pack_unwrap_export_decl(
                            module_ast->declarations[declaration_index]);
                        if (!candidate || candidate->type != ASTDeclType::DECL_FUNCTION ||
                            !candidate->as.func.name || !symbol->name ||
                            candidate->as.func.name_length != strlen(symbol->name) ||
                            strncmp(candidate->as.func.name, symbol->name,
                                    candidate->as.func.name_length) != 0) {
                            continue;
                        }
                        async_result_type = candidate->as.func.async_result_type_expr;
                        break;
                    }
                }
            }
            payload.u8(async_result_type ? 1 : 0);
            if (async_result_type) write_ast_type_expr(payload, async_result_type);
            if (symbol->kind == SYMBOL_ENUM) write_enum_decl(payload, symbol);
        }
        payload.u32(static_cast<uint32_t>(record.module->symbol_count));
        for (size_t i = 0; i < record.module->symbol_count; ++i) {
            const auto& symbol = record.module->symbols[i];
            std::string origin_identity;
            if (symbol.origin_module_path && symbol.origin_module_path[0] != '\0' &&
                !relative_identity(loader, symbol.origin_module_path, &origin_identity)) {
                if (debug_enabled()) {
                    fprintf(stderr, "[semantic-pack] non-relocatable export origin: %s\n",
                            symbol.origin_module_path);
                }
                return false;
            }
            payload.string(symbol.name, symbol.name_length); payload.string(symbol.alias, symbol.alias_length);
            payload.string(symbol.link_name, symbol.link_name_length);
            payload.string(origin_identity.data(), origin_identity.size());
            payload.u8(symbol.is_function); payload.u8(symbol.is_type); payload.u8(symbol.is_variable); payload.u8(symbol.is_module);
            ASTDecl* declaration = pack_unwrap_export_decl(symbol.declaration);
            const ASTTypeAliasDecl* type_alias =
                symbol.is_type && declaration &&
                        declaration->type == ASTDeclType::DECL_TYPE_ALIAS
                    ? &declaration->as.type_alias : nullptr;
            payload.u8(type_alias && type_alias->aliased_type ? 1 : 0);
            if (type_alias && type_alias->aliased_type) {
                payload.string(type_alias->name, type_alias->name_length);
                payload.u32(static_cast<uint32_t>(type_alias->type_param_count));
                if (type_alias->type_param_count > 0 && !type_alias->type_params) {
                    return false;
                }
                for (size_t parameter_index = 0;
                     parameter_index < type_alias->type_param_count; ++parameter_index) {
                    const ASTTypeParam& parameter = type_alias->type_params[parameter_index];
                    if (parameter.name_length > 0 && !parameter.name) return false;
                    payload.string(parameter.name, parameter.name_length);
                    write_ast_type_expr(payload, parameter.constraint);
                    write_ast_type_expr(payload, parameter.default_type);
                }
                write_ast_type_expr(payload, type_alias->aliased_type);
            }
        }
    }

    Writer file;
    file.bytes.insert(file.bytes.end(), std::begin(kMagic), std::end(kMagic)); file.u32(kVersion); file.u64(fingerprint(payload.bytes.data(), payload.bytes.size())); file.u64(payload.bytes.size());
    file.bytes.insert(file.bytes.end(), payload.bytes.begin(), payload.bytes.end());
    const auto temporary = std::string(output_path) + ".tmp";
    FILE* stream = fopen(temporary.c_str(), "wb");
    if (!stream) return false;
    const bool wrote = fwrite(file.bytes.data(), 1, file.bytes.size(), stream) == file.bytes.size() && fclose(stream) == 0;
    if (!wrote) { remove(temporary.c_str()); return false; }
    if (rename(temporary.c_str(), output_path) != 0) { remove(temporary.c_str()); return false; }
    return true;
}

bool module_semantic_pack_read_producer(const char* pack_path,
                                        char producer_identity_out[65],
                                        char compile_input_fingerprint_out[65]) {
    if (producer_identity_out) producer_identity_out[0] = '\0';
    if (compile_input_fingerprint_out) compile_input_fingerprint_out[0] = '\0';
    if (!pack_path || !producer_identity_out || !compile_input_fingerprint_out) return false;
    FILE* stream = fopen(pack_path, "rb"); if (!stream) return false;
    auto read_u32 = [stream](uint32_t* value) {
        unsigned char bytes[sizeof(uint32_t)] = {};
        if (!value || fread(bytes, 1, sizeof(bytes), stream) != sizeof(bytes)) return false;
        *value = uint32_t(bytes[0]) | (uint32_t(bytes[1]) << 8) |
                 (uint32_t(bytes[2]) << 16) | (uint32_t(bytes[3]) << 24);
        return true;
    };
    auto read_u64 = [stream](uint64_t* value) {
        unsigned char bytes[sizeof(uint64_t)] = {};
        if (!value || fread(bytes, 1, sizeof(bytes), stream) != sizeof(bytes)) return false;
        *value = 0;
        for (unsigned shift = 0; shift < 64; shift += 8) {
            *value |= uint64_t(bytes[shift / 8]) << shift;
        }
        return true;
    };
    auto read_string = [stream, &read_u32](std::string* value) {
        uint32_t length = 0;
        if (!value || !read_u32(&length) || length > 4096) return false;
        std::string result(length, '\0');
        if (length > 0 && fread(result.data(), 1, length, stream) != length) return false;
        *value = std::move(result);
        return true;
    };

    unsigned char magic[sizeof(kMagic)] = {};
    if (fread(magic, 1, sizeof(magic), stream) != sizeof(magic) ||
        memcmp(magic, kMagic, sizeof(kMagic)) != 0) {
        fclose(stream);
        return false;
    }
    uint32_t version = 0;
    uint64_t ignored_hash = 0;
    uint64_t payload_size = 0;
    if (!read_u32(&version) || !read_u64(&ignored_hash) || !read_u64(&payload_size) ||
        version != kVersion || payload_size == 0) {
        fclose(stream);
        return false;
    }
    if (fseek(stream, 0, SEEK_END) != 0) { fclose(stream); return false; }
    const long file_length = ftell(stream);
    if (file_length < 28 || payload_size != static_cast<uint64_t>(file_length - 28) ||
        fseek(stream, 28, SEEK_SET) != 0) {
        fclose(stream);
        return false;
    }
    std::string aggregate_name;
    uint64_t ignored_aggregate_hash = 0;
    uint64_t ignored_aggregate_size = 0;
    uint8_t ignored_kind = 0;
    std::string producer_identity;
    std::string compile_input_fingerprint;
    const bool metadata_ok = read_string(&aggregate_name) &&
        read_u64(&ignored_aggregate_hash) && read_u64(&ignored_aggregate_size) &&
        fread(&ignored_kind, 1, 1, stream) == 1 &&
        read_string(&producer_identity) && read_string(&compile_input_fingerprint);
    fclose(stream);
    if (!metadata_ok || producer_identity.empty() || producer_identity.size() >= 65 ||
        compile_input_fingerprint.empty() || compile_input_fingerprint.size() >= 65) return false;
    memcpy(producer_identity_out, producer_identity.data(), producer_identity.size());
    producer_identity_out[producer_identity.size()] = '\0';
    memcpy(compile_input_fingerprint_out, compile_input_fingerprint.data(),
           compile_input_fingerprint.size());
    compile_input_fingerprint_out[compile_input_fingerprint.size()] = '\0';
    return true;
}

VJSemanticPackAggregateValidation module_semantic_pack_validate_aggregate(
    const char* pack_path) {
    if (!pack_path || pack_path[0] == '\0') {
        return VJSemanticPackAggregateValidation::INVALID_PACK;
    }
    FILE* stream = fopen(pack_path, "rb");
    if (!stream) return VJSemanticPackAggregateValidation::INVALID_PACK;
    if (fseek(stream, 0, SEEK_END) != 0) {
        fclose(stream);
        return VJSemanticPackAggregateValidation::INVALID_PACK;
    }
    const long length = ftell(stream);
    if (length < 28 || fseek(stream, 0, SEEK_SET) != 0) {
        fclose(stream);
        return VJSemanticPackAggregateValidation::INVALID_PACK;
    }
    std::vector<unsigned char> bytes(static_cast<size_t>(length));
    if (fread(bytes.data(), 1, bytes.size(), stream) != bytes.size()) {
        fclose(stream);
        return VJSemanticPackAggregateValidation::INVALID_PACK;
    }
    fclose(stream);

    Reader header{bytes.data(), bytes.size()};
    for (unsigned char expected : kMagic) {
        if (header.u8() != expected) header.ok = false;
    }
    const uint32_t version = header.u32();
    const uint64_t expected_hash = header.u64();
    const uint64_t payload_size = header.u64();
    if (!header.ok || version != kVersion || payload_size != bytes.size() - header.at ||
        fingerprint(bytes.data() + header.at, payload_size) != expected_hash) {
        return VJSemanticPackAggregateValidation::INVALID_PACK;
    }

    Reader in{bytes.data() + header.at, static_cast<size_t>(payload_size)};
    const std::string aggregate_name = in.string();
    const uint64_t expected_aggregate_hash = in.u64();
    const uint64_t expected_aggregate_size = in.u64();
    const auto kind = static_cast<VJSemanticPackKind>(in.u8());
    if (!in.ok || kind > VJSemanticPackKind::APPLICATION) {
        return VJSemanticPackAggregateValidation::INVALID_PACK;
    }
    if (kind == VJSemanticPackKind::APPLICATION) {
        return VJSemanticPackAggregateValidation::NOT_REQUIRED;
    }

    const char* configured_aggregate = getenv("VJ_STDLIB_BYTECODE_AGGREGATE");
    const std::filesystem::path aggregate_path =
        configured_aggregate && configured_aggregate[0] != '\0'
            ? std::filesystem::path(configured_aggregate)
            : std::filesystem::path(pack_path).parent_path() / aggregate_name;
    uint64_t actual_hash = 0;
    uint64_t actual_size = 0;
    const bool matches = !aggregate_name.empty() &&
        checked_package_image_header(aggregate_path.string()) &&
        (file_fingerprint(aggregate_path.string(), &actual_hash, &actual_size) &&
         actual_hash == expected_aggregate_hash &&
         actual_size == expected_aggregate_size);
    return matches ? VJSemanticPackAggregateValidation::MATCH
                   : VJSemanticPackAggregateValidation::MISMATCH;
}

bool module_semantic_pack_validate_artifacts(const char* pack_path,
                                             const char* expected_compile_input_fingerprint) {
    if (!pack_path || !expected_compile_input_fingerprint ||
        expected_compile_input_fingerprint[0] == '\0') {
        return false;
    }
    FILE* stream = fopen(pack_path, "rb");
    if (!stream) return false;
    if (fseek(stream, 0, SEEK_END) != 0) { fclose(stream); return false; }
    const long length = ftell(stream);
    if (length < 28 || fseek(stream, 0, SEEK_SET) != 0) { fclose(stream); return false; }
    std::vector<unsigned char> bytes(static_cast<size_t>(length));
    if (fread(bytes.data(), 1, bytes.size(), stream) != bytes.size()) {
        fclose(stream);
        return false;
    }
    fclose(stream);

    Reader header{bytes.data(), bytes.size()};
    for (unsigned char expected : kMagic) {
        if (header.u8() != expected) header.ok = false;
    }
    const uint32_t version = header.u32();
    const uint64_t expected_hash = header.u64();
    const uint64_t payload_size = header.u64();
    if (!header.ok || version != kVersion || payload_size != bytes.size() - header.at ||
        fingerprint(bytes.data() + header.at, payload_size) != expected_hash) {
        return false;
    }

    Reader in{bytes.data() + header.at, static_cast<size_t>(payload_size)};
    const std::string aggregate_name = in.string();
    const uint64_t expected_aggregate_hash = in.u64();
    const uint64_t expected_aggregate_size = in.u64();
    const auto kind = static_cast<VJSemanticPackKind>(in.u8());
    const char* configured_aggregate = getenv("VJ_STDLIB_BYTECODE_AGGREGATE");
    const std::filesystem::path aggregate_path =
        configured_aggregate && configured_aggregate[0] != '\0'
            ? std::filesystem::path(configured_aggregate)
            : std::filesystem::path(pack_path).parent_path() / aggregate_name;
    uint64_t aggregate_hash = 0;
    uint64_t aggregate_size = 0;
    // An application interface may be produced without its executable owner
    // for tooling (`vj check` and editor indexing).  If it claims an owner,
    // however, authenticate that owner exactly like an installed package;
    // otherwise the loader must not label declaration-only metadata as an
    // executable body owner.
    const bool aggregate_required = kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES ||
        (kind == VJSemanticPackKind::APPLICATION && !aggregate_name.empty());
    const bool aggregate_valid = !aggregate_required ||
        (!aggregate_name.empty() &&
         checked_package_image_header(aggregate_path.string()) &&
         file_fingerprint(aggregate_path.string(), &aggregate_hash, &aggregate_size) &&
         aggregate_hash == expected_aggregate_hash &&
         aggregate_size == expected_aggregate_size);
    if (!in.ok || kind > VJSemanticPackKind::APPLICATION || !aggregate_valid) {
        return false;
    }
    (void)in.string();
    const std::string packed_compile_input_fingerprint = in.string();
    return in.ok && packed_compile_input_fingerprint == expected_compile_input_fingerprint;
}

bool module_semantic_pack_load_for_entry(
    VJModuleLoader* loader, TypeContext* type_ctx, const char* pack_path,
    const char* expected_compile_input_fingerprint, const char* entry_path,
    const ASTProgram* entry_ast) {
    if (!loader || !loader->cache || !loader->arena || !type_ctx || !pack_path ||
        !expected_compile_input_fingerprint ||
        expected_compile_input_fingerprint[0] == '\0') return false;
    const auto pack_start = std::chrono::steady_clock::now();
    FILE* stream = fopen(pack_path, "rb"); if (!stream) return false;
    if (fseek(stream, 0, SEEK_END) != 0) { fclose(stream); return false; }
    const long length = ftell(stream); if (length < 28 || fseek(stream, 0, SEEK_SET) != 0) { fclose(stream); return false; }
    std::vector<unsigned char> bytes(static_cast<size_t>(length));
    if (fread(bytes.data(), 1, bytes.size(), stream) != bytes.size()) { fclose(stream); return false; }
    fclose(stream);
    trace_pack_phase("module.semantic-pack.read", pack_start);
    Reader header{bytes.data(), bytes.size()};
    for (unsigned char expected : kMagic) if (header.u8() != expected) header.ok = false;
    const uint32_t version = header.u32(); const uint64_t expected_hash = header.u64(); const uint64_t payload_size = header.u64();
    if (!header.ok || version != kVersion || payload_size != bytes.size() - header.at || fingerprint(bytes.data() + header.at, payload_size) != expected_hash) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] invalid header or payload fingerprint\n");
        return false;
    }
    trace_pack_phase("module.semantic-pack.authenticate", pack_start);
    Reader in{bytes.data() + header.at, static_cast<size_t>(payload_size)};
    const std::string aggregate_name = in.string();
    const uint64_t expected_aggregate_hash = in.u64();
    const uint64_t expected_aggregate_size = in.u64();
    const auto kind = static_cast<VJSemanticPackKind>(in.u8());
    const char* configured_aggregate = getenv("VJ_STDLIB_BYTECODE_AGGREGATE");
    std::filesystem::path aggregate_path =
        configured_aggregate && configured_aggregate[0] != '\0'
            ? std::filesystem::path(configured_aggregate)
            : std::filesystem::path(pack_path).parent_path() / aggregate_name;
    uint64_t aggregate_hash = 0;
    uint64_t aggregate_size = 0;
    // An application semantic interface is useful to tooling, but it is not
    // an executable owner.  The product run lane supplies entry_path; in that
    // lane accepting a declaration-only application pack would defer the
    // failure until package admission and then reopen the source graph.  Make
    // the executable package contract explicit at authentication time.
    const bool executable_application = kind == VJSemanticPackKind::APPLICATION &&
        entry_path != nullptr;
    const bool aggregate_valid =
        (!executable_application && kind == VJSemanticPackKind::APPLICATION) ||
        (!aggregate_name.empty() &&
         checked_package_image_header(aggregate_path.string()) &&
         file_fingerprint(aggregate_path.string(), &aggregate_hash, &aggregate_size) &&
         aggregate_hash == expected_aggregate_hash &&
         aggregate_size == expected_aggregate_size);
    if (!in.ok || kind > VJSemanticPackKind::APPLICATION || !aggregate_valid) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] aggregate bytecode mismatch kind=%u aggregate=%s\n",
                                      static_cast<unsigned>(kind), aggregate_valid ? "valid" : "invalid");
        return false;
    }
    const std::string packed_producer_identity = in.string();
    const std::string packed_compile_input_fingerprint = in.string();
    if (!in.ok || packed_producer_identity.empty() ||
        packed_compile_input_fingerprint != expected_compile_input_fingerprint) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] compiler producer mismatch\n");
        return false;
    }
    const uint32_t type_count = in.u32(); if (!in.count(type_count)) return false;
    std::vector<Type*> types(type_count, nullptr);
    struct TypeHeader {
        TypeKind kind;
        uint32_t flags;
        uint32_t original_id;
        size_t body_at;
        size_t body_end;
        size_t references_at;
        size_t reference_count;
    };
    std::vector<TypeHeader> type_headers(type_count);
    std::vector<uint32_t> type_references;
    std::vector<uint32_t> body_references;
    const auto scan_type_body = [&](Reader& body, TypeKind kind,
                                    std::vector<uint32_t>* references) {
        if (static_cast<unsigned>(kind) >
            static_cast<unsigned>(TypeKind::TYPE_BYTES)) {
            return false;
        }
        const auto read_type_id = [&](Reader& source) {
            const uint32_t id = source.u32();
            if (id > type_count) source.ok = false;
            if (id != 0 && references) references->push_back(id);
        };
        const auto skip_type_params = [&](Reader& source) {
            const uint32_t count = source.u32();
            if (!source.count(count)) return;
            for (uint32_t i = 0; i < count; ++i) {
                (void)source.string();
                read_type_id(source);
                read_type_id(source);
            }
        };
        switch (kind) {
            case TypeKind::TYPE_ARRAY:
                read_type_id(body);
                (void)body.i64();
                break;
            case TypeKind::TYPE_TASK:
                read_type_id(body);
                break;
            case TypeKind::TYPE_FUNCTION: {
                const uint32_t count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) read_type_id(body);
                (void)body.u32();
                read_type_id(body);
                (void)body.u8();
                skip_type_params(body);
                break;
            }
            case TypeKind::TYPE_STRUCT: {
                (void)body.string();
                uint32_t count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) {
                    (void)body.string();
                    read_type_id(body);
                    (void)body.u8();
                    (void)body.u8();
                }
                skip_type_params(body);
                count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) read_type_id(body);
                count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) read_type_id(body);
                (void)body.string();
                const uint8_t has_offset = body.u8();
                (void)body.u64();
                if (has_offset > 1) body.ok = false;
                const uint32_t constructor_count = body.u32();
                if (!body.count(constructor_count)) break;
                for (uint32_t i = 0; i < constructor_count; ++i) read_type_id(body);
                break;
            }
            case TypeKind::TYPE_INTERFACE: {
                (void)body.string();
                uint32_t count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) {
                    (void)body.string();
                    const uint32_t param_count = body.u32();
                    if (!body.count(param_count)) break;
                    for (uint32_t j = 0; j < param_count; ++j) read_type_id(body);
                    read_type_id(body);
                    (void)body.u8();
                }
                count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) {
                    (void)body.string();
                    read_type_id(body);
                    (void)body.u8();
                }
                count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) read_type_id(body);
                skip_type_params(body);
                count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) read_type_id(body);
                (void)body.u8();
                break;
            }
            case TypeKind::TYPE_UNION: {
                (void)body.string();
                const uint32_t count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) read_type_id(body);
                break;
            }
            case TypeKind::TYPE_POINTER:
            case TypeKind::TYPE_REFERENCE:
                read_type_id(body);
                (void)body.u8();
                break;
            case TypeKind::TYPE_VAR:
                (void)body.u32();
                read_type_id(body);
                (void)body.string();
                read_type_id(body);
                break;
            case TypeKind::TYPE_ALIAS:
                (void)body.string();
                read_type_id(body);
                skip_type_params(body);
                (void)body.u8();
                break;
            default:
                break;
        }
        return body.ok;
    };
    for (uint32_t i = 0; i < type_count; ++i) {
        const auto kind = static_cast<TypeKind>(in.u8());
        const uint32_t flags = in.u32();
        const uint32_t original_id = in.u32();
        if (!in.ok) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] malformed type header at %u\n", i);
            return false;
        }
        Reader body{in.data, in.size, in.at};
        body_references.clear();
        if (!scan_type_body(body, kind, &body_references)) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] malformed type body at %u kind=%u\n",
                                          i, static_cast<unsigned>(kind));
            return false;
        }
        const size_t references_at = type_references.size();
        type_references.insert(type_references.end(), body_references.begin(),
                               body_references.end());
        type_headers[i] = {kind, flags, original_id, in.at, body.at,
                           references_at, body_references.size()};
        in.at = body.at;
    }
    const size_t modules_at = in.at;

    in.at = modules_at;
    const uint32_t module_count = in.u32();
    if (!in.count(module_count)) return false;
    std::vector<SemanticPackModuleIndex> module_index;
    module_index.reserve(module_count);
    const bool profile_detail = getenv("VJ_SEMANTIC_PACK_PROFILE_DETAIL") != nullptr;
    for (uint32_t i = 0; i < module_count; ++i) {
        SemanticPackModuleIndex index;
        if (!scan_semantic_pack_module_record(in, loader, type_count, &index)) {
            if (debug_enabled()) {
                fprintf(stderr, "[semantic-pack] malformed module index at %u\n", i);
            }
            return false;
        }
        module_index.push_back(std::move(index));
    }
    trace_pack_phase("module.semantic-pack.index", pack_start);
    if (!in.ok || in.at != in.size) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] module index trailing data or malformed input at=%zu size=%zu\n",
                                      in.at, in.size);
        return false;
    }

    std::unordered_map<std::string, std::string> identity_paths;
    identity_paths.reserve(module_index.size());
    for (const SemanticPackModuleIndex& index : module_index) {
        identity_paths.emplace(index.identity, index.resolved_path);
    }

    std::vector<bool> selected(module_index.size(), true);
    double selection_resolution_ms = 0.0;
    size_t selection_resolution_count = 0;
    size_t selection_direct_hits = 0;
    // Installed dependency packs are complete package interfaces.  They must
    // publish every authenticated module because an application pack may
    // refer to a nominal type owned by a dependency module that is not on the
    // application's direct import path.  Only application packs use entry
    // closure selection.
    if (kind == VJSemanticPackKind::APPLICATION &&
        entry_path && entry_path[0] != '\0' && entry_ast) {
        selected.assign(module_index.size(), false);
        std::unordered_map<std::string, size_t> by_path;
        for (size_t i = 0; i < module_index.size(); ++i) {
            by_path.emplace(module_index[i].resolved_path, i);
        }
        std::unordered_map<std::string, std::string> direct_selection_paths;
        auto add_direct_selection_path = [&](const std::string& key,
                                              const std::string& path) {
            if (key.empty() || path.empty()) return;
            const auto found = direct_selection_paths.find(key);
            if (found == direct_selection_paths.end()) {
                direct_selection_paths.emplace(key, path);
            } else if (found->second != path) {
                // An ambiguous alias must go through the authoritative
                // resolver rather than silently selecting the wrong module.
                found->second.clear();
            }
        };
        for (const SemanticPackModuleIndex& index : module_index) {
            std::string identity = index.identity;
            if (identity.size() >= 3 &&
                identity.compare(identity.size() - 3, 3, ".vj") == 0) {
                identity.resize(identity.size() - 3);
            }
            if (identity.rfind("std/", 0) == 0) {
                const std::string suffix = identity.substr(4);
                add_direct_selection_path("std/" + suffix, index.resolved_path);
                std::string dotted = "std." + suffix;
                std::replace(dotted.begin(), dotted.end(), '/', '.');
                add_direct_selection_path(dotted, index.resolved_path);
            } else if (identity.rfind("package/express/", 0) == 0) {
                const std::string suffix = identity.substr(strlen("package/express/"));
                add_direct_selection_path("vj-express/" + suffix, index.resolved_path);
                add_direct_selection_path("express/" + suffix, index.resolved_path);
            } else if (identity.rfind("project/", 0) == 0) {
                const std::string suffix = identity.substr(strlen("project/"));
                add_direct_selection_path(suffix, index.resolved_path);
                if (entry_path && entry_path[0] != '\0') {
                    const std::string project_namespace =
                        std::filesystem::path(entry_path).parent_path().filename().string();
                    if (!project_namespace.empty()) {
                        add_direct_selection_path(
                            project_namespace + "/" + suffix, index.resolved_path);
                    }
                }
            }
        }
        // The pack already contains the canonical path of every module. Build
        // direct sibling edges for the common relative-import form without
        // invoking filesystem/package resolution during closure selection.
        for (const SemanticPackModuleIndex& from : module_index) {
            const std::filesystem::path from_path(from.resolved_path);
            const std::filesystem::path from_parent = from_path.parent_path();
            const std::string from_key = "rel:" + from.resolved_path + "|./";
            for (const SemanticPackModuleIndex& target : module_index) {
                const std::filesystem::path target_path(target.resolved_path);
                if (target_path.parent_path() != from_parent) continue;
                std::string target_name = target_path.filename().string();
                if (target_name.size() >= 3 &&
                    target_name.compare(target_name.size() - 3, 3, ".vj") == 0) {
                    target_name.resize(target_name.size() - 3);
                }
                add_direct_selection_path(from_key + target_name, target.resolved_path);
            }
        }
        std::unordered_map<std::string, std::string> resolved_selection_paths;
        resolved_selection_paths.reserve(module_index.size());
        auto resolve_selection_path = [&](const std::string& import_path,
                                           const char* from_path,
                                           char* resolved_path,
                                           size_t resolved_path_size) {
            // Package and stdlib imports are independent of the importing
            // file. Cache those by import spelling; only relative/filesystem
            // imports retain the importer in the key.
            const bool relative_or_filesystem =
                !import_path.empty() &&
                (import_path[0] == '.' || import_path[0] == '/' ||
                 import_path[0] == '\\');
            std::string cache_key = relative_or_filesystem ? "rel:" : "pkg:";
            if (relative_or_filesystem && from_path) {
                cache_key.append(from_path);
                cache_key.push_back('|');
            }
            cache_key.append(import_path);
            const std::string direct_key = relative_or_filesystem ? cache_key : import_path;
            const auto direct = direct_selection_paths.find(direct_key);
            if (direct != direct_selection_paths.end() && !direct->second.empty()) {
                if (direct->second.size() >= resolved_path_size) return false;
                memcpy(resolved_path, direct->second.c_str(), direct->second.size() + 1);
                ++selection_direct_hits;
                return true;
            }
            const auto cached = resolved_selection_paths.find(cache_key);
            if (cached != resolved_selection_paths.end()) {
                if (cached->second.empty()) return false;
                if (cached->second.size() >= resolved_path_size) return false;
                memcpy(resolved_path, cached->second.c_str(), cached->second.size() + 1);
                return true;
            }

            const auto resolve_start = std::chrono::steady_clock::now();
            const bool resolved = module_loader_resolve_canonical_path(
                const_cast<VJModuleLoader*>(loader), import_path.c_str(), from_path,
                resolved_path, resolved_path_size);
            selection_resolution_ms += std::chrono::duration<double, std::milli>(
                                           std::chrono::steady_clock::now() - resolve_start)
                                           .count();
            ++selection_resolution_count;
            resolved_selection_paths.emplace(
                std::move(cache_key), resolved ? std::string(resolved_path) : std::string());
            return resolved;
        };
        std::vector<size_t> pending;
        for (size_t i = 0; i < entry_ast->import_count; ++i) {
            const VJImportDecl* import_decl = entry_ast->imports[i];
            if (!import_decl || !import_decl->module_path) continue;
            char resolved_path[PATH_MAX] = {};
            std::string import_path(import_decl->module_path,
                                    import_decl->module_path_length);
            const bool resolved = resolve_selection_path(
                import_path, entry_path, resolved_path, sizeof(resolved_path));
            if (!resolved) {
                // Only an explicitly relative/filesystem edge can belong to
                // the application graph outside this pack. A logical package
                // name (for example vj-express/appServer) that fails canonical
                // resolution means the pack loader has an incomplete resolver
                // view; accepting it here would publish a partial interface
                // closure and later lose imported symbols in IR.
                const bool application_owned_edge =
                    !import_path.empty() &&
                    (import_path[0] == '.' || import_path[0] == '/' ||
                     import_path[0] == '\\');
                if (!application_owned_edge) return false;
                continue;
            }
            const auto found = by_path.find(resolved_path);
            if (found != by_path.end()) pending.push_back(found->second);
        }
        while (!pending.empty()) {
            const size_t current = pending.back();
            pending.pop_back();
            if (selected[current]) continue;
            selected[current] = true;
            for (const std::string& import_path : module_index[current].imports) {
                char resolved_path[PATH_MAX] = {};
                const bool resolved = resolve_selection_path(
                    import_path, module_index[current].resolved_path.c_str(),
                    resolved_path, sizeof(resolved_path));
                if (!resolved) {
                    const bool application_owned_edge =
                        !import_path.empty() &&
                        (import_path[0] == '.' || import_path[0] == '/' ||
                         import_path[0] == '\\');
                    if (application_owned_edge) continue;
                    if (debug_enabled()) {
                        fprintf(stderr,
                                "[semantic-pack] unresolved logical dependency during closure selection: module=%s import=%s\n",
                                module_index[current].resolved_path.c_str(),
                                import_path.c_str());
                    }
                    return false;
                }
                const auto found = by_path.find(resolved_path);
                if (found != by_path.end()) pending.push_back(found->second);
            }
        }
    }
    trace_pack_phase("module.semantic-pack.selection", pack_start);
    if (debug_enabled() && entry_path && entry_path[0] != '\0') {
        for (size_t index = 0; index < module_index.size(); ++index) {
            if (module_index[index].resolved_path.find("express/appServer.vj") ==
                std::string::npos) continue;
            fprintf(stderr,
                    "[semantic-pack] entry-closure appServer selected=%d identity=%s imports=%zu\n",
                    selected[index] ? 1 : 0, module_index[index].identity.c_str(),
                    module_index[index].imports.size());
        }
    }

    std::vector<uint8_t> selected_types(type_count, 0);
    std::vector<uint32_t> pending_types;
    for (size_t i = 0; i < module_index.size(); ++i) {
        if (!selected[i]) continue;
        pending_types.insert(pending_types.end(), module_index[i].type_roots.begin(),
                             module_index[i].type_roots.end());
    }
    size_t materialized_type_count = 0;
    while (!pending_types.empty()) {
        const uint32_t type_id = pending_types.back();
        pending_types.pop_back();
        if (type_id == 0 || type_id > type_count) return false;
        const size_t type_index = type_id - 1;
        if (selected_types[type_index] != 0) continue;
        selected_types[type_index] = 1;
        const TypeHeader& header = type_headers[type_index];
        const size_t references_end = header.references_at + header.reference_count;
        if (references_end > type_references.size()) return false;
        pending_types.insert(pending_types.end(),
                             type_references.begin() + header.references_at,
                             type_references.begin() + references_end);
        ++materialized_type_count;
    }

    for (uint32_t i = 0; i < type_count; ++i) {
        if (selected_types[i] == 0) continue;
        Type* type = primitive_type(type_ctx, type_headers[i].kind);
        // Primitive singletons are immutable canonical bases. A packed
        // nullable/const primitive must receive its own materialization;
        // mutating the singleton would leak modifiers across every module.
        if (type && type_headers[i].flags != type->flags) {
            Type* materialized = static_cast<Type*>(arena_alloc(loader->arena, sizeof(Type)));
            if (!materialized) return false;
            *materialized = *type;
            materialized->flags = type_headers[i].flags;
            materialized->id = type_headers[i].original_id;
            type = materialized;
        }
        if (!type) {
            type = static_cast<Type*>(arena_alloc(loader->arena, sizeof(Type)));
            if (type) memset(type, 0, sizeof(Type));
        }
        if (!type) return false;
        types[i] = type;
    }

    for (uint32_t i = 0; i < type_count; ++i) {
        if (selected_types[i] == 0) continue;
        Reader body{in.data, type_headers[i].body_end, type_headers[i].body_at};
        Type* type = types[i];
        const auto type_kind = type_headers[i].kind;
        if (!primitive_type(type_ctx, type_kind) ||
            type_headers[i].flags != primitive_type(type_ctx, type_kind)->flags) {
            type->kind = type_kind;
            type->flags = type_headers[i].flags;
            type->id = type_headers[i].original_id;
        }
        auto read_params = [&](size_t* count) {
            return read_type_params(body, loader->arena, types, count);
        };
        auto read_refs = [&](Type*** values, size_t* count) {
            const uint32_t value_count = body.u32();
            if (!body.count(value_count)) return;
            *count = value_count;
            *values = value_count
                ? static_cast<Type**>(arena_alloc(loader->arena,
                                                  sizeof(Type*) * value_count))
                : nullptr;
            if (value_count && !*values) { body.ok = false; return; }
            for (uint32_t j = 0; j < value_count; ++j) {
                (*values)[j] = type_ref(types, body.u32(), body);
            }
        };
        switch (type_kind) {
            case TypeKind::TYPE_ARRAY:
                type->as.array.element_type = type_ref(types, body.u32(), body);
                type->as.array.size = body.i64();
                break;
            case TypeKind::TYPE_TASK:
                type->as.task.result_type = type_ref(types, body.u32(), body);
                break;
            case TypeKind::TYPE_FUNCTION:
                read_refs(&type->as.function.param_types,
                          &type->as.function.param_count);
                type->as.function.min_arity = body.u32();
                type->as.function.return_type = type_ref(types, body.u32(), body);
                type->as.function.is_variadic = body.u8();
                type->as.function.type_params = read_params(
                    &type->as.function.type_param_count);
                break;
            case TypeKind::TYPE_STRUCT: {
                const auto name = body.string();
                type->as.structure.name = arena_string(loader->arena, name);
                type->as.structure.name_length = name.size();
                if (!name.empty() && !type->as.structure.name) { body.ok = false; break; }
                const uint32_t field_count = body.u32();
                if (!body.count(field_count)) break;
                type->as.structure.field_count = field_count;
                type->as.structure.fields = field_count
                    ? static_cast<TypeField*>(arena_alloc(
                          loader->arena, sizeof(TypeField) * field_count))
                    : nullptr;
                if (field_count && !type->as.structure.fields) { body.ok = false; break; }
                for (uint32_t j = 0; j < field_count; ++j) {
                    const auto field_name = body.string();
                    auto& field = type->as.structure.fields[j];
                    field.name = arena_string(loader->arena, field_name);
                    field.name_length = field_name.size();
                    if (!field_name.empty() && !field.name) { body.ok = false; break; }
                    field.type = type_ref(types, body.u32(), body);
                    field.is_optional = body.u8();
                    field.is_readonly = body.u8();
                }
                type->as.structure.type_params = read_params(
                    &type->as.structure.type_param_count);
                read_refs(&type->as.structure.applied_args,
                          &type->as.structure.applied_arg_count);
                read_refs(&type->as.structure.implemented_interfaces,
                          &type->as.structure.implemented_interface_count);
                const auto owner_path = body.string();
                std::string resolved_owner;
                if (!owner_path.empty() && !resolve_identity(loader, std::string(owner_path), &resolved_owner)) {
                    body.ok = false;
                    break;
                }
                type->as.structure.defining_module_path = owner_path.empty()
                    ? nullptr : arena_string(loader->arena, resolved_owner);
                const uint8_t has_offset = body.u8();
                const uint64_t offset = body.u64();
                if (has_offset > 1 || offset > SIZE_MAX ||
                    (!owner_path.empty() && !type->as.structure.defining_module_path) ||
                    (has_offset && owner_path.empty()) ||
                    (!owner_path.empty() && !has_offset)) body.ok = false;
                type->as.structure.has_declaration_offset = has_offset == 1;
                type->as.structure.declaration_offset = static_cast<size_t>(offset);
                const uint32_t constructor_count = body.u32();
                if (!body.count(constructor_count)) break;
                type->as.structure.checked_enum_constructor_count = constructor_count;
                type->as.structure.checked_enum_constructors = constructor_count
                    ? static_cast<Type**>(arena_alloc(loader->arena, sizeof(Type*) * constructor_count))
                    : nullptr;
                if (constructor_count && !type->as.structure.checked_enum_constructors) {
                    body.ok = false;
                    break;
                }
                for (uint32_t j = 0; j < constructor_count; ++j)
                    type->as.structure.checked_enum_constructors[j] = type_ref(types, body.u32(), body);
                break;
            }
            case TypeKind::TYPE_INTERFACE: {
                const auto name = body.string();
                auto& value = type->as.interface_type;
                value.name = arena_string(loader->arena, name);
                value.name_length = name.size();
                if (!name.empty() && !value.name) { body.ok = false; break; }
                uint32_t count = body.u32();
                if (!body.count(count)) break;
                value.method_count = count;
                value.methods = count
                    ? static_cast<TypeInterfaceMethod*>(arena_alloc(
                          loader->arena, sizeof(TypeInterfaceMethod) * count))
                    : nullptr;
                if (count && !value.methods) { body.ok = false; break; }
                for (uint32_t j = 0; j < count; ++j) {
                    const auto method_name = body.string();
                    auto& method = value.methods[j];
                    method.name = arena_string(loader->arena, method_name);
                    method.name_length = method_name.size();
                    if (!method_name.empty() && !method.name) { body.ok = false; break; }
                    read_refs(&method.param_types, &method.param_count);
                    method.return_type = type_ref(types, body.u32(), body);
                    method.is_static = body.u8();
                }
                count = body.u32();
                if (!body.count(count)) break;
                value.field_count = count;
                value.fields = count
                    ? static_cast<TypeInterfaceField*>(arena_alloc(
                          loader->arena, sizeof(TypeInterfaceField) * count))
                    : nullptr;
                if (count && !value.fields) { body.ok = false; break; }
                for (uint32_t j = 0; j < count; ++j) {
                    const auto field_name = body.string();
                    auto& field = value.fields[j];
                    field.name = arena_string(loader->arena, field_name);
                    field.name_length = field_name.size();
                    if (!field_name.empty() && !field.name) { body.ok = false; break; }
                    field.type = type_ref(types, body.u32(), body);
                    field.is_readonly = body.u8();
                }
                read_refs(&value.base_interfaces, &value.base_count);
                value.type_params = read_params(&value.type_param_count);
                read_refs(&value.applied_args, &value.applied_arg_count);
                value.generic_abi = body.u8();
                break;
            }
            case TypeKind::TYPE_UNION: {
                const auto name = body.string();
                type->as.union_type.name = arena_string(loader->arena, name);
                type->as.union_type.name_length = name.size();
                if (!name.empty() && !type->as.union_type.name) { body.ok = false; break; }
                read_refs(&type->as.union_type.variants,
                          &type->as.union_type.variant_count);
                break;
            }
            case TypeKind::TYPE_POINTER:
                type->as.pointer.pointee_type = type_ref(types, body.u32(), body);
                type->as.pointer.is_mutable = body.u8();
                break;
            case TypeKind::TYPE_REFERENCE:
                type->as.reference.referenced_type = type_ref(types, body.u32(), body);
                type->as.reference.is_mutable = body.u8();
                break;
            case TypeKind::TYPE_VAR: {
                type->as.var.id = body.u32();
                type->as.var.resolved = type_ref(types, body.u32(), body);
                const auto name = body.string();
                type->as.var.name = arena_string(loader->arena, name);
                if (!name.empty() && !type->as.var.name) body.ok = false;
                type->as.var.origin = type_ref(types, body.u32(), body);
                if (!type->as.var.origin) body.ok = false;
                break;
            }
            case TypeKind::TYPE_ALIAS: {
                const auto name = body.string();
                type->as.alias.name = arena_string(loader->arena, name);
                type->as.alias.name_length = name.size();
                if (!name.empty() && !type->as.alias.name) { body.ok = false; break; }
                type->as.alias.aliased_type = type_ref(types, body.u32(), body);
                type->as.alias.type_params = read_params(
                    &type->as.alias.type_param_count);
                type->as.alias.is_resolved = body.u8();
                break;
            }
            default:
                break;
        }
        if (!body.ok || body.at != body.size) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] malformed hydrated type body at %u at=%zu size=%zu\n",
                                          i, body.at, body.size);
            return false;
        }
    }
    for (const auto* type : types) {
        if (!type || type->kind != TypeKind::TYPE_VAR) continue;
        const auto* origin = type->as.var.origin;
        if (!origin || origin->kind != TypeKind::TYPE_VAR || origin->as.var.origin != origin)
            return false;
    }
    trace_pack_phase("module.semantic-pack.types", pack_start);

    std::vector<VJModule*> modules;
    std::unordered_map<std::string, uint64_t> authenticated_owner_sizes;
    size_t synthesized_declaration_count = 0;
    double synthesized_declaration_ms = 0.0;
    double source_metadata_ms = 0.0;
    size_t source_metadata_checks = 0;
    for (size_t module_index_position = 0;
         module_index_position < module_index.size(); ++module_index_position) {
        if (!selected[module_index_position]) continue;
        const clock_t module_decode_start = clock();
        in.at = module_index[module_index_position].record_at;
        const auto identity = in.string(); const auto name = in.string();
        const uint64_t expected_source_hash = in.u64(); const uint64_t expected_source_size = in.u64();
        const uint64_t expected_source_write_time = in.u64();
        const auto interface_fingerprint = in.string();
        const auto dependency_interface_fingerprint = in.string();
        std::string resolved = module_index[module_index_position].resolved_path;
        if (!in.ok || identity != module_index[module_index_position].identity ||
            resolved.empty()) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] unresolved identity: %s\n", identity.c_str());
            return false;
        }
        uint64_t source_size = 0;
        uint64_t source_write_time = 0;
        const bool strict_source_check = getenv("VJ_SEMANTIC_PACK_STRICT_SOURCE_CHECK") != nullptr;
        const auto metadata_start = std::chrono::steady_clock::now();
        const bool metadata_matches =
            file_metadata(resolved, &source_size, &source_write_time) &&
            source_size == expected_source_size &&
            source_write_time == expected_source_write_time;
        source_metadata_ms += std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() - metadata_start)
                                  .count();
        ++source_metadata_checks;
        uint64_t source_hash = 0;
        // Installed dependency packs are relocatable artifacts.  Their
        // logical identity resolves the module into the current installation
        // root, so the producer's absolute path and filesystem timestamp are
        // not part of the consumer contract.  When metadata differs (as it
        // normally does after copying an installation), authenticate the
        // relocated source by content hash instead of rejecting the pack.
        // Application packs retain the cheaper metadata guard unless strict
        // source checking was explicitly requested.
        const bool relocated_dependency =
            kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES && !metadata_matches;
        const bool needs_source_hash = strict_source_check || relocated_dependency;
        const bool source_matches =
            (metadata_matches || relocated_dependency) &&
            (!needs_source_hash ||
             (file_fingerprint(resolved, &source_hash, &source_size) &&
              source_hash == expected_source_hash));
        if (!source_matches) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] source mismatch: %s\n", resolved.c_str());
            return false;
        }
        authenticated_owner_sizes.emplace(resolved, expected_source_size);
        VJModule* module = module_create(loader->arena, name.data(), name.size(), resolved.data(), resolved.size()); if (!module) return false;
        module->resolved_path = arena_string(loader->arena, resolved); module->resolved_path_length = resolved.size();
        module->semantic_interface_only = true;
        module->semantic_pack_ownership =
            !aggregate_name.empty() &&
                    kind == VJSemanticPackKind::APPLICATION &&
                    identity.rfind("project/", 0) == 0
                ? VJSemanticPackOwnership::MODULE_BYTECODE_ARTIFACT
                : (aggregate_name.empty() ? VJSemanticPackOwnership::NONE
                                          : VJSemanticPackOwnership::INSTALLED_AGGREGATE);
        if (!aggregate_name.empty() && aggregate_valid) {
            const std::string owner_path = aggregate_path.lexically_normal().string();
            module->semantic_pack_owner_path = arena_string(loader->arena, owner_path);
            if (!module->semantic_pack_owner_path) return false;
        }
        module->interface_fingerprint = arena_string(loader->arena, interface_fingerprint);
        module->dependency_interface_fingerprint =
            arena_string(loader->arena, dependency_interface_fingerprint);
        auto* ast = static_cast<ASTProgram*>(arena_alloc(loader->arena, sizeof(ASTProgram))); if (!ast) return false; memset(ast, 0, sizeof(*ast)); module->ast = ast;
        const uint32_t import_count = in.u32();
        if (!in.count(import_count)) return false;
        ast->import_count = import_count;
        ast->imports = import_count
                           ? static_cast<VJImportDecl**>(arena_alloc(
                                 loader->arena, sizeof(VJImportDecl*) * import_count))
                           : nullptr;
        if (import_count && !ast->imports) return false;
        for (uint32_t j = 0; j < import_count; ++j) {
            const uint8_t raw_kind = in.u8();
            if (raw_kind > static_cast<uint8_t>(IMPORT_SIDE_EFFECT)) return false;
            const auto kind = static_cast<VJImportKind>(raw_kind);
            const std::string path = in.string();
            const std::string namespace_alias = in.string();
            const uint32_t specifier_count = in.u32();
            if (!in.count(specifier_count)) return false;
            auto* import = import_decl_create(loader->arena, kind, path.data(), path.size(), {});
            if (!import) return false;
            if (!namespace_alias.empty()) {
                import->namespace_alias = arena_string(loader->arena, namespace_alias);
                import->namespace_alias_length = namespace_alias.size();
                if (!import->namespace_alias) return false;
            }
            import->specifier_count = specifier_count;
            import->specifiers = specifier_count
                                     ? static_cast<VJImportSpecifier*>(arena_alloc(
                                           loader->arena,
                                           sizeof(VJImportSpecifier) * specifier_count))
                                     : nullptr;
            if (specifier_count && !import->specifiers) return false;
            for (uint32_t k = 0; k < specifier_count; ++k) {
                const std::string name = in.string();
                const std::string alias = in.string();
                VJImportSpecifier* specifier = import_specifier_create(
                    loader->arena, name.data(), name.size(),
                    alias.empty() ? nullptr : alias.data(), alias.size());
                if (!specifier || (name.empty())) return false;
                import->specifiers[k] = *specifier;
            }
            ast->imports[j] = import;
            module_add_import(module, import, loader->arena);
        }
        auto* table = symbol_table_create(); if (!table) return false; module->semantic_symbol_table = table;
        const uint32_t symbol_count = in.u32(); if (!in.count(symbol_count)) return false;
        std::vector<ASTDecl*> declarations;
        for (uint32_t j = 0; j < symbol_count; ++j) {
            const auto symbol_name = in.string(); const auto kind = static_cast<SymbolKind>(in.u32()); const uint32_t flags = in.u32(); const VJFunctionEffectMask function_effects = in.u32(); const auto visibility = static_cast<Visibility>(in.u32()); const uint32_t type_id = in.u32(); Type* type = type_ref(types, type_id, in); const auto link_name = in.string(); const uint32_t overload_index = in.u32(); const uint32_t enum_discriminant = in.u32();
            ASTTypeExpr* async_result_type = nullptr;
            if (in.u8() != 0) {
                async_result_type = read_ast_type_expr(in, loader->arena);
                if (!async_result_type) return false;
            }
            Symbol* symbol = overload_index == 0 ? symbol_table_define(table, symbol_name.c_str(), kind, flags, {}) : symbol_table_define_overload(table, symbol_name.c_str(), flags, {});
            if (!symbol) {
                if (debug_enabled()) fprintf(stderr, "[semantic-pack] duplicate symbol: %s in %s\n", symbol_name.c_str(), resolved.c_str());
                return false;
            }
            symbol->kind = kind; symbol->type = type; symbol->visibility = visibility; symbol->link_name = arena_string(loader->arena, link_name); symbol->overload_index = overload_index; symbol->enum_discriminant = enum_discriminant; symbol->function_effects = function_effects; symbol->module_path = module->resolved_path;
            // Source-loaded definition symbols carry their canonical owner;
            // restore the same identity for packed symbols so checked
            // lowering can authenticate calls after source promotion.
            symbol->definition_owner = module;
            symbol->module = module;
            if (async_result_type && kind == SYMBOL_FUNCTION) {
                ASTDecl* async_decl = synthesize_decl(loader->arena, symbol);
                if (!async_decl || async_decl->type != ASTDeclType::DECL_FUNCTION) return false;
                async_decl->as.func.is_async_wrapper = true;
                async_decl->as.func.was_async = true;
                async_decl->as.func.async_result_type_expr = async_result_type;
                symbol->declaration = async_decl;
                declarations.push_back(async_decl);
            }
            // Keep the restored interface metadata-first. Non-enum private
            // symbols do not participate in import binding, so their AST
            // declarations can be materialized when an exported symbol first
            // needs one below. Enums retain their declaration payload because
            // variant data is encoded separately from the type graph.
            ASTDecl* decl = kind == SYMBOL_ENUM ? synthesize_decl(loader->arena, symbol) : nullptr;
            if (kind == SYMBOL_ENUM && !read_enum_decl(in, loader->arena, decl)) return false;
            if (decl) {
                symbol->declaration = decl;
                declarations.push_back(decl);
            }
            if (kind == SYMBOL_INTERFACE && decl) { symbol->interface_decl = &decl->as.interface_decl; if (type && type->kind == TypeKind::TYPE_INTERFACE) type->as.interface_type.decl = symbol->interface_decl; }
            if (kind == SYMBOL_ENUM && decl) symbol->enum_decl = &decl->as.enum_decl;
        }
        const uint32_t export_count = in.u32(); if (!in.count(export_count)) return false;
        module->symbol_count = export_count; module->symbols = export_count ? static_cast<VJModuleSymbol*>(arena_alloc(loader->arena, sizeof(VJModuleSymbol) * export_count)) : nullptr;
        for (uint32_t j = 0; j < export_count; ++j) {
            auto& symbol = module->symbols[j]; memset(&symbol, 0, sizeof(symbol)); const auto export_name = in.string(); const auto alias = in.string(); const auto link_name = in.string(); const auto origin = in.string();
            std::string resolved_origin;
            if (!origin.empty()) {
                const auto indexed_origin = identity_paths.find(origin);
                if (indexed_origin != identity_paths.end()) {
                    resolved_origin = indexed_origin->second;
                } else if (!resolve_identity(loader, origin, &resolved_origin)) {
                    if (debug_enabled()) {
                        fprintf(stderr, "[semantic-pack] unresolved export origin: %s\n",
                                origin.c_str());
                    }
                    return false;
                }
            }
            if (!origin.empty() && resolved_origin.empty()) {
                if (debug_enabled()) {
                    fprintf(stderr, "[semantic-pack] unresolved export origin: %s\n",
                            origin.c_str());
                }
                return false;
            }
            symbol.name = arena_string(loader->arena, export_name); symbol.name_length = export_name.size(); symbol.alias = arena_string(loader->arena, alias); symbol.alias_length = alias.size(); symbol.link_name = arena_string(loader->arena, link_name); symbol.link_name_length = link_name.size(); symbol.origin_module_path = origin.empty() ? module->resolved_path : arena_string(loader->arena, resolved_origin); symbol.origin_module_path_length = origin.empty() ? module->resolved_path_length : resolved_origin.size();
            symbol.is_function = in.u8(); symbol.is_type = in.u8(); symbol.is_variable = in.u8(); symbol.is_module = in.u8();
            if (debug_enabled() && export_name == "parameter") {
                fprintf(stderr, "[semantic-pack] export parameter module=%s origin=%s link=%s\n",
                    module->resolved_path ? module->resolved_path : "(null)",
                    symbol.origin_module_path ? symbol.origin_module_path : "(null)",
                    symbol.link_name ? symbol.link_name : "(null)");
            }
            ASTDecl* exported_alias_declaration = nullptr;
            const uint8_t has_alias_declaration = in.u8();
            if (has_alias_declaration > 1) return false;
            if (has_alias_declaration) {
                const std::string alias_name = in.string();
                const uint32_t type_param_count = in.u32();
                if (!in.count(type_param_count)) return false;
                auto* type_params = type_param_count
                    ? static_cast<ASTTypeParam*>(arena_alloc(
                          loader->arena, sizeof(ASTTypeParam) * type_param_count))
                    : nullptr;
                if (type_param_count && !type_params) return false;
                for (uint32_t parameter_index = 0;
                     parameter_index < type_param_count; ++parameter_index) {
                    const std::string parameter_name = in.string();
                    ASTTypeParam& parameter = type_params[parameter_index];
                    memset(&parameter, 0, sizeof(parameter));
                    parameter.name = arena_string(loader->arena, parameter_name);
                    parameter.name_length = parameter_name.size();
                    parameter.constraint = read_ast_type_expr(in, loader->arena);
                    parameter.default_type = read_ast_type_expr(in, loader->arena);
                    if ((!parameter_name.empty() && !parameter.name) || !in.ok) return false;
                }
                ASTTypeExpr* aliased_type = read_ast_type_expr(in, loader->arena);
                if (!in.ok || !aliased_type) return false;
                exported_alias_declaration = static_cast<ASTDecl*>(
                    arena_alloc(loader->arena, sizeof(ASTDecl)));
                if (!exported_alias_declaration) return false;
                memset(exported_alias_declaration, 0, sizeof(*exported_alias_declaration));
                exported_alias_declaration->type = ASTDeclType::DECL_TYPE_ALIAS;
                exported_alias_declaration->as.type_alias.name =
                    arena_string(loader->arena, alias_name);
                exported_alias_declaration->as.type_alias.name_length = alias_name.size();
                exported_alias_declaration->as.type_alias.type_params = type_params;
                exported_alias_declaration->as.type_alias.type_param_count = type_param_count;
                exported_alias_declaration->as.type_alias.aliased_type = aliased_type;
                if (!alias_name.empty() &&
                    !exported_alias_declaration->as.type_alias.name) return false;
                declarations.push_back(exported_alias_declaration);
            }
            Symbol* semantic = symbol_table_lookup(
                table, link_name.empty() ? export_name.c_str() : link_name.c_str());
            if (semantic && !semantic->declaration && semantic->kind != SYMBOL_ENUM) {
                const clock_t declaration_start = clock();
                semantic->declaration = synthesize_decl(loader->arena, semantic);
                synthesized_declaration_ms +=
                    static_cast<double>(clock() - declaration_start) * 1000.0 /
                    static_cast<double>(CLOCKS_PER_SEC);
                ++synthesized_declaration_count;
                if (semantic->declaration) declarations.push_back(semantic->declaration);
                if (semantic->kind == SYMBOL_INTERFACE && semantic->type &&
                    semantic->declaration) {
                    semantic->interface_decl = &semantic->declaration->as.interface_decl;
                    semantic->type->as.interface_type.decl = semantic->interface_decl;
                }
            }
            // The authenticated exported declaration carries source-level
            // aliases/import references that cannot be reconstructed from a
            // lossy `Any` Type. Prefer it over a synthesized declaration
            // derived from the serialized Type graph.
            if (exported_alias_declaration) {
                symbol.declaration = exported_alias_declaration;
            } else {
                symbol.declaration = semantic ? semantic->declaration : nullptr;
            }
            if (semantic && exported_alias_declaration) {
                semantic->declaration = exported_alias_declaration;
            }
            // Hydrated nominal types need the same canonical declaration
            // anchor as source-checked types. The serialized graph carries
            // the owner path and offset, while the declaration object is
            // reconstructed here; leaving the pointer unset makes later
            // checked-source admission reject an authenticated record.
            if (semantic && semantic->type && semantic->type->kind == TypeKind::TYPE_STRUCT &&
                semantic->declaration &&
                (semantic->declaration->type == ASTDeclType::DECL_STRUCT ||
                 semantic->declaration->type == ASTDeclType::DECL_ENUM) &&
                !vj::semantic::type_struct_set_definition_declaration(
                    semantic->type, semantic->declaration)) {
                return false;
            }
            hashtable_set(module->symbol_table, symbol.name, &symbol);
        }
        ast->decl_count = declarations.size(); ast->declarations = declarations.empty() ? nullptr : static_cast<ASTDecl**>(arena_alloc(loader->arena, sizeof(ASTDecl*) * declarations.size()));
        if (!declarations.empty()) memcpy(ast->declarations, declarations.data(), sizeof(ASTDecl*) * declarations.size());
        module->status = MODULE_STATUS_LOADED; module->compile_phase = MODULE_COMPILE_PHASE_FINALIZED; modules.push_back(module);
        if (profile_detail) {
            fprintf(stderr, "[semantic-pack] module=%s symbols=%zu decode_ms=%.3f\n",
                    module->resolved_path ? module->resolved_path : "(null)",
                    module->symbol_count,
                    static_cast<double>(clock() - module_decode_start) * 1000.0 /
                        static_cast<double>(CLOCKS_PER_SEC));
        }
    }
    trace_pack_phase("module.semantic-pack.modules", pack_start);
    // Re-exported nominal types keep their canonical type graph entry in the
    // forwarding module, but their declaration is owned by the origin module.
    // The serialized export table records that origin path; reconnect the
    // declaration after every module has been decoded so module order cannot
    // make a forwarder lose its type identity.
    for (VJModule* module : modules) {
        if (!module || !module->semantic_symbol_table || !module->symbols) continue;
        auto* table = static_cast<SymbolTable*>(module->semantic_symbol_table);
        for (size_t index = 0; index < module->symbol_count; ++index) {
            VJModuleSymbol& exported = module->symbols[index];
            if (!exported.is_type || exported.declaration ||
                !exported.origin_module_path || exported.origin_module_path[0] == '\0') {
                continue;
            }
            VJModule* origin_module = nullptr;
            for (VJModule* candidate : modules) {
                if (candidate && candidate->resolved_path &&
                    strcmp(candidate->resolved_path, exported.origin_module_path) == 0) {
                    origin_module = candidate;
                    break;
                }
            }
            if (!origin_module) continue;
            const char* origin_name = exported.link_name && exported.link_name[0]
                ? exported.link_name : exported.name;
            const size_t origin_name_length = exported.link_name && exported.link_name[0]
                ? exported.link_name_length : exported.name_length;
            VJModuleSymbol* origin_export = module_get_symbol(
                origin_module, origin_name, origin_name_length);
            Symbol* origin_semantic = origin_module->semantic_symbol_table
                ? symbol_table_lookup(static_cast<SymbolTable*>(origin_module->semantic_symbol_table),
                                      origin_name)
                : nullptr;
            ASTDecl* declaration = origin_export && origin_export->declaration
                ? origin_export->declaration
                : (origin_semantic ? origin_semantic->declaration : nullptr);
            if (!declaration) continue;
            exported.declaration = declaration;
            const char* local_name = exported.link_name && exported.link_name[0]
                ? exported.link_name : exported.name;
            Symbol* local_semantic = symbol_table_lookup(table, local_name);
            if (local_semantic && !local_semantic->declaration) {
                local_semantic->declaration = declaration;
            }
        }
    }
        if (profile_detail) {
        fprintf(stderr,
                "[semantic-pack] types=%u materialized_types=%zu "
                "type_references=%zu declarations=%zu "
                    "synthesis_ms=%.3f metadata_checks=%zu "
                    "metadata_ms=%.3f selection_resolves=%zu selection_ms=%.3f "
                    "selection_direct_hits=%zu modules=%zu\n",
                type_count, materialized_type_count, type_references.size(),
                    synthesized_declaration_count, synthesized_declaration_ms,
                source_metadata_checks, source_metadata_ms, selection_resolution_count,
                selection_resolution_ms, selection_direct_hits, modules.size());
    }
    if (!in.ok) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] malformed selected module payload at %zu/%zu\n", in.at, in.size);
        return false;
    }
    // A nominal owner must belong to an admitted source record, not merely
    // a resolvable file supplied by the type payload.
    for (const Type* type : types) {
        if (!type || type->kind != TypeKind::TYPE_STRUCT ||
            !type->as.structure.defining_module_path) continue;
        const auto owner = authenticated_owner_sizes.find(type->as.structure.defining_module_path);
        const VJModule* cached_owner = owner == authenticated_owner_sizes.end()
            ? module_cache_get(loader->cache, type->as.structure.defining_module_path)
            : nullptr;
        const bool authenticated_external_owner =
            module_is_authenticated_executable_owner(cached_owner);
        if ((!authenticated_external_owner && owner == authenticated_owner_sizes.end()) ||
            (!authenticated_external_owner &&
             (!type->as.structure.has_declaration_offset ||
              type->as.structure.declaration_offset >= owner->second))) {
            return false;
        }
    }
    const clock_t publish_start = clock();
    for (VJModule* module : modules) {
        module_cache_add(loader->cache, module);
        if (debug_enabled()) {
            fprintf(stderr, "[semantic-pack] loaded module: %s\n",
                    module->resolved_path ? module->resolved_path : "(null)");
        }
    }
    if (profile_detail) {
        fprintf(stderr, "[semantic-pack] publish_ms=%.3f modules=%zu\n",
                static_cast<double>(clock() - publish_start) * 1000.0 /
                    static_cast<double>(CLOCKS_PER_SEC), modules.size());
    }
    trace_pack_phase("module.semantic-pack.publish", pack_start);
    return true;
}

bool module_semantic_pack_load(VJModuleLoader* loader, TypeContext* type_ctx,
                               const char* pack_path,
                               const char* expected_compile_input_fingerprint) {
    return module_semantic_pack_load_for_entry(
        loader, type_ctx, pack_path, expected_compile_input_fingerprint, nullptr, nullptr);
}
