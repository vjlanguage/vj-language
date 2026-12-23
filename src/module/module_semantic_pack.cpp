#include "../module/binary_stdlib.hpp"
#include "vj/checked_artifact_format.hpp"
#include "vj/module.hpp"
#include "vj/package_compilation.hpp"
#include "module_internal.hpp"
#include "package_manifest.hpp"
#include "package_resolver.hpp"
#include "semantic_pack_owner.hpp"
#include "semantic_pack_entry_import_index.hpp"
#include "semantic_pack_type_marks.hpp"
#include "intrinsic_module_provider.hpp"

#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "vj/checked_function_parameters.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/checked_body_catalogue_codec.hpp"
#include "vj/checked_body_image_capture.hpp"
#include "vj/checked_declaration_identity.hpp"
#include "vj/semantic_body_store.hpp"
#include "vj/semantic_dependency_codec.hpp"
#include "vj/checked_enum_binding.hpp"
#include <map>
#include "vj/runtime/startup_trace_impl.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string_view>
#include <unordered_set>
#include <iterator>
#include <limits>
#include "../vendor/libsodium/src/libsodium/include/sodium/crypto_hash_sha256.h"
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace body_pack {
using namespace vj::semantic::body_image;
inline constexpr CatalogueSchema schema{source_schema,
    static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION),
    static_cast<std::uint32_t>(ASTDeclType::DECL_VARIABLE), SYMBOL_MODULE,
    static_cast<std::uint32_t>(Visibility::VISIBILITY_MODULE), static_cast<std::uint32_t>(ASTDeclType::DECL_MODULE)};
inline bool identity_from_hex(std::string_view text, Identity& output) {
    if (text.size() != output.size() * 2) return false;
    auto digit = [](char c) -> int { return c >= '0' && c <= '9' ? c-'0' : c >= 'a' && c <= 'f' ? c-'a'+10 : -1; };
    for (std::size_t i = 0; i < output.size(); ++i) {
        const auto a = digit(text[i*2]), b = digit(text[i*2+1]);
        if (a < 0 || b < 0) return false;
        output[i] = static_cast<std::uint8_t>(a*16+b);
    }
    return true;
}
}

namespace {

std::string source_sha256(std::string_view source) {
    unsigned char digest[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(digest,reinterpret_cast<const unsigned char*>(source.data()),source.size());
    constexpr char hex[] = "0123456789abcdef";
    std::string result; result.reserve(sizeof(digest)*2);
    for (const auto byte : digest) { result += hex[byte>>4]; result += hex[byte&15]; }
    return result;
}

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
// Version 14 retains the admitted module-source identity for executable export binding.
// Version 15 binds canonical transitive checked import contexts.
// Version 16 retains per-module nearest-manifest input witnesses.
// Version 17 adds manifest-declared dependency-chain module identities.
// Version 18 transports ordered canonical function parameter variables.
// Version 19 retains indexed checked bodies and their complete reference rows.
// Version 20 retains complete checked static dependency edges and generations.
// Version 21 adds an explicit ordinal to every serialized generic parameter;
// restored consumers must not infer parameter identity from names or source
// declaration pointers. Version 22 persists structural struct method sets and
// variadic interface method requirements. Version 23 preserves literal struct
// field defaults and records non-literal defaults that cannot be reconstructed
// from the exported type graph.
constexpr uint32_t kVersion = 24;
constexpr uint32_t kMaxItems = 1u << 20;
constexpr uint64_t kFnvOffset = 1469598103934665603ULL;
constexpr uint64_t kFnvPrime = 1099511628211ULL;

bool debug_enabled() {
    const char* value = getenv("VJ_SEMANTIC_PACK_DEBUG");
    return value && strcmp(value, "1") == 0;
}

void trace_pack_phase(const char* phase,
                      std::chrono::steady_clock::time_point& phase_started) {
    if (!std::getenv("VJ_STARTUP_TRACE_FILE")) return;
    // Report the interval owned by this phase, not cumulative time from pack
    // admission.  Consumers use these values for attribution and must be able
    // to sum/compare phases without counting earlier work repeatedly.
    const auto now = std::chrono::steady_clock::now();
    vj::runtime::startup_trace_runtime_event(
        phase, std::chrono::duration<double, std::milli>(
                   now - phase_started)
                   .count());
    phase_started = now;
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
        out.u64(variant.location.offset);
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
        const uint64_t offset = in.u64();
        if (offset > std::numeric_limits<size_t>::max()) return false;
        variant.location.offset = static_cast<size_t>(offset);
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

std::string encode_dependency_alias(std::string_view alias) {
    constexpr char hex[] = "0123456789abcdef";
    std::string result;
    for (const unsigned char ch : alias) { result += hex[ch >> 4]; result += hex[ch & 15]; }
    return result;
}

bool decode_dependency_alias(std::string_view encoded, std::string& alias) {
    if (encoded.empty() || encoded.size() % 2 || encoded.size() > 4096) return false;
    const auto digit = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        return -1;
    };
    alias.clear();
    for (std::size_t i = 0; i < encoded.size(); i += 2) {
        const int high = digit(encoded[i]), low = digit(encoded[i + 1]);
        if (high < 0 || low < 0) return false;
        alias += static_cast<char>((high << 4) | low);
    }
    return true;
}

bool declared_dependency_identity(const VJModuleLoader* loader,
    const std::filesystem::path& candidate, std::string& identity) {
    if (!loader->config.project_root) return false;
    struct Root { std::filesystem::path path; std::string chain; unsigned depth; };
    std::vector<Root> pending{{weak_canonical(loader->config.project_root), {}, 0}};
    std::unordered_set<std::string> seen;
    for (std::size_t i = 0; i < pending.size() && i < 1024; ++i) {
        // Appending may reallocate pending; do not borrow its current row.
        const Root current = pending[i];
        if (!seen.insert(current.path.string()).second) continue;
        const auto relative = candidate.lexically_relative(current.path);
        if (!current.chain.empty() && !relative.empty() && *relative.begin() != "..") {
            identity = "dependency/" + current.chain + "/" + relative.generic_string();
            return true;
        }
        if (current.depth == 64) continue;
        VjPackageManifest manifest; std::string error;
        if (!vj_package_manifest_read((current.path / "vj.json").string(), manifest, error)) continue;
        for (const auto& [alias, location] : manifest.dependencies) {
            if (pending.size() == 1024) return false;
            const auto root = weak_canonical((current.path / location).string().c_str());
            VjPackageManifest target; std::string target_error;
            if (!vj_package_manifest_read((root / "vj.json").string(), target, target_error) ||
                target.name != alias) continue;
            pending.push_back({root, current.chain + (current.chain.empty() ? "" : ".") +
                encode_dependency_alias(alias), current.depth + 1});
        }
    }
    return false;
}

bool checked_logical_module(const std::filesystem::path& root,
                            const std::filesystem::path& relative,
                            const VjPackageManifest& manifest, std::string& resolved) {
    if (manifest.checked_interface.empty() || manifest.checked_program.empty() ||
        relative.extension() != ".vj") return false;
    std::string interface_path, program_path;
    if (!vj_package_checked_paths(root.string(), manifest, interface_path, program_path)) return false;
    std::error_code error;
    if (!std::filesystem::is_regular_file(interface_path, error) || error ||
        !std::filesystem::is_regular_file(program_path, error) || error) return false;
    const auto candidate = root / relative;
    const auto status = std::filesystem::symlink_status(candidate, error);
    if (status.type() != std::filesystem::file_type::not_found ||
        (error && error != std::errc::no_such_file_or_directory)) return false;
    const auto canonical = std::filesystem::weakly_canonical(candidate, error);
    if (error) return false;
    const auto within = canonical.lexically_relative(root);
    if (within.empty() || *within.begin() == ".." || within == ".") return false;
    resolved = canonical.string();
    return true;
}

bool resolve_declared_dependency(const VJModuleLoader* loader, std::string_view identity,
                                  std::string& resolved) {
    if (!loader->config.project_root) return false;
    const auto slash = identity.find('/');
    if (slash == std::string_view::npos) return false;
    auto chain = identity.substr(0, slash);
    const auto relative = identity.substr(slash + 1);
    if (relative.empty() || relative.front() == '/' || relative.find('\\') != relative.npos ||
        relative.find(':') != relative.npos) return false;
    const std::filesystem::path private_path(relative);
    for (const auto& part : private_path) if (part == ".." || part == "." || part.empty()) return false;
    auto root = weak_canonical(loader->config.project_root);
    VjPackageManifest selected_manifest;
    for (unsigned depth = 0; ; ++depth) {
        if (depth == 64) return false;
        const auto dot = chain.find('.');
        const auto encoded = chain.substr(0, dot);
        std::string alias, error; VjPackageManifest manifest;
        if (!decode_dependency_alias(encoded, alias) ||
            !vj_package_manifest_read((root / "vj.json").string(), manifest, error)) return false;
        const auto found = manifest.dependencies.find(alias);
        if (found == manifest.dependencies.end()) return false;
        root = weak_canonical((root / found->second).string().c_str());
        VjPackageManifest target;
        if (!vj_package_manifest_read((root / "vj.json").string(), target, error) ||
            target.name != alias) return false;
        if (dot == chain.npos) { selected_manifest = std::move(target); break; }
        chain.remove_prefix(dot + 1);
    }
    std::error_code error;
    const auto target = std::filesystem::canonical(root / private_path, error);
    if (error || !std::filesystem::is_regular_file(target, error) || error) {
        return checked_logical_module(root, private_path, selected_manifest, resolved);
    }
    const auto within = target.lexically_relative(root);
    if (within.empty() || *within.begin() == "..") return false;
    resolved = target.string();
    return true;
}

bool relative_identity(const VJModuleLoader* loader, const char* path, std::string* identity) {
    if (!loader || !path || !identity) return false;
    if (const auto* intrinsic = vj_intrinsic_module_by_virtual_path(path);
        intrinsic && intrinsic->function_count == 0) {
        *identity = intrinsic->import_path;
        return true;
    }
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
    if (declared_dependency_identity(loader, candidate, *identity)) return true;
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
    if (const auto* intrinsic = vj_intrinsic_module_by_import_path(identity.c_str());
        intrinsic && intrinsic->function_count == 0) {
        *resolved = intrinsic->virtual_path;
        return true;
    }
    if (identity.starts_with("dependency/"))
        return resolve_declared_dependency(loader, std::string_view(identity).substr(11), *resolved);
    std::vector<std::filesystem::path> candidates;
    if (identity.rfind("std/", 0) == 0 && loader->config.std_lib_path) {
        if (vj_binary_stdlib(loader->config.std_lib_path) &&
            std::filesystem::path(identity).filename() == identity.substr(4) && identity.ends_with(".vj")) {
            *resolved = (std::filesystem::path(loader->config.std_lib_path) / identity.substr(4)).string();
            return true;
        }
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
        if (identity.starts_with("project/") && loader->config.project_root) {
            VjPackageManifest manifest; std::string manifest_error;
            const auto root = weak_canonical(loader->config.project_root);
            if (vj_package_manifest_read((root / "vj.json").string(), manifest, manifest_error) &&
                checked_logical_module(root, candidate.lexically_relative(root), manifest, *resolved))
                return true;
        }
    }
    return false;
}

struct ManifestWitness final {
    std::string identity;
    std::string digest;
    friend bool operator==(const ManifestWitness&, const ManifestWitness&) = default;
};

bool current_manifest_witness(const VJModuleLoader* loader, const std::string& module_identity,
    const char* source, VjPackageResolutionSession& session, ManifestWitness& result,
    std::shared_ptr<const VjPackageManifest>* retained = nullptr) {
    result = {};
    if (retained) retained->reset();
    // Reserved std contexts deliberately exclude application manifests.
    if (module_identity.starts_with("std/")) return true;
    std::string root;
    std::shared_ptr<const VjPackageManifest> manifest;
    const auto status = session.nearest_manifest(source, root, manifest);
    if (status < 0) return false;
    if (status == 0) return true;
    if (!manifest || !relative_identity(loader, manifest->source_path.c_str(), &result.identity)) return false;
    result.digest = source_sha256(manifest->source_bytes);
    if (retained) *retained = std::move(manifest);
    return true;
}

bool admitted_manifest_witness(const VJModuleLoader* loader, const VJModule& module,
    const std::string& module_identity, ManifestWitness& result) {
    result = {};
    if (module.checked_manifest_identity || module.checked_manifest_digest) {
        if (!module.checked_manifest_identity || !module.checked_manifest_digest) return false;
        result = {module.checked_manifest_identity, module.checked_manifest_digest};
        if (!result.identity.empty() &&
            !relative_identity(loader, result.identity.c_str(), &result.identity)) return false;
        return true;
    }
    if (module_identity.starts_with("std/")) return true;
    VjResolutionInputs inputs;
    const auto* authority = module.semantic_analyzer ? module.semantic_analyzer->module_loader : loader;
    if (!module_loader_resolution_inputs(authority, inputs)) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] admitted manifest has no resolver snapshot: %s analyzer=%d loader=%d\n",
            module.resolved_path, module.semantic_analyzer != nullptr, authority != nullptr);
        return false;
    }
    const auto path = weak_canonical(module.resolved_path);
    std::string nearest;
    std::shared_ptr<const VjPackageManifest> selected;
    for (const auto& [root, manifest] : inputs.manifests) {
        const auto relative = path.lexically_relative(root);
        if (relative.empty() || *relative.begin() == ".." || root.size() <= nearest.size()) continue;
        selected = manifest;
        nearest = root;
    }
    if (selected) {
        if (!relative_identity(loader, selected->source_path.c_str(), &result.identity)) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] admitted nearest manifest is not relocatable: module=%s root=%s file=%s\n",
                module.resolved_path, nearest.c_str(), selected->source_path.c_str());
            return false;
        }
        result.digest = source_sha256(selected->source_bytes);
    }
    return true;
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
        (void)in.u64();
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

struct SemanticPackSymbolIndex {
    std::string name;
    std::uint32_t kind = 0;
    std::uint32_t flags = 0;
    std::uint32_t effects = 0;
    std::uint32_t visibility = 0;
    std::uint32_t type_id = 0;
    std::string link_name;
    std::uint32_t overload_index = 0;
    std::uint32_t enum_discriminant = 0;
    std::uint32_t body_symbol_ref = 0;
    vj::semantic::body_image::Identity declaration_witness{};
};

struct SemanticPackModuleIndex {
    size_t record_at = 0;
    size_t body_at = 0;
    uint32_t body_size = 0;
    std::string identity;
    std::string resolved_path;
    std::string generation;
    std::vector<vj::semantic::SemanticModuleDependency> dependencies;
    size_t imports_at = 0;
    std::vector<std::string> imports;
    std::vector<uint32_t> type_roots;
    std::vector<uint32_t> named_function_types;
    std::vector<SemanticPackSymbolIndex> symbols;
    vj::semantic::body_image::Catalogue bodies;
};

bool scan_semantic_pack_module_record(
    Reader& in, const VJModuleLoader* loader, uint32_t type_count,
    SemanticPackModuleIndex* index,
    size_t& dependency_budget, SemanticPackTypeMarks& type_root_marks,
    uint32_t type_root_generation) {
    if (!index) return false;
    index->record_at = in.at;
    index->identity = in.string();
    (void)in.string();
    (void)in.u64();
    (void)in.u64();
    (void)in.u64();
    (void)in.string();
    (void)in.string();
    const auto source_identity = in.string();
    index->generation = source_identity;
    const auto source_digest = in.string();
    if (source_identity.size() != 64 || source_digest.size() != 64) return false;
    const auto manifest_identity = in.string();
    const auto manifest_digest = in.string();
    if ((manifest_identity.empty() && !manifest_digest.empty()) ||
        (!manifest_identity.empty() && manifest_digest.size() != 64)) return false;
    index->body_size = in.u32();
    if (!in.ok || index->body_size > vj::semantic::body_image::max_bytes ||
        index->body_size > in.size - in.at) return false;
    index->body_at = in.at;
    const auto body_wire = std::span<const std::uint8_t>(in.data + index->body_at,
                                                         index->body_size);
    vj::semantic::body_image::detail::Reader body_prefix{body_wire};
    for (auto expected : vj::semantic::body_image::detail::catalogue_magic)
        if (body_prefix.byte() != expected) return false;
    std::uint32_t body_version = 0; body_prefix.field(body_version);
    vj::semantic::body_image::Universe body_universe; body_prefix.field(body_universe);
    if (!body_prefix.good || body_version != 1 || body_universe.types != type_count ||
        !body_pack::identity_from_hex(source_identity, body_universe.identity)) return false;
    in.at += index->body_size;
    if (!vj::semantic::read_semantic_dependencies(in, index->dependencies, dependency_budget)) return false;
    index->imports_at = in.at;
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
    index->symbols.reserve(symbol_count);
    for (uint32_t j = 0; j < symbol_count; ++j) {
        SemanticPackSymbolIndex symbol;
        symbol.name = in.string();
        symbol.kind = in.u32();
        symbol.flags = in.u32();
        symbol.effects = in.u32();
        symbol.visibility = in.u32();
        symbol.type_id = in.u32();
        if (symbol.type_id > type_count) in.ok = false;
        // Keep symbol roots unique during indexing. Body roots are collected
        // later, only after this module is known to be reachable.
        if (symbol.type_id != 0 && symbol.type_id <= type_count &&
            type_root_marks.mark_once(symbol.type_id, type_root_generation)) {
            index->type_roots.push_back(symbol.type_id);
        }
        if (symbol.type_id != 0 && symbol.kind == SYMBOL_FUNCTION)
            index->named_function_types.push_back(symbol.type_id);
        symbol.link_name = in.string();
        symbol.overload_index = in.u32();
        symbol.enum_discriminant = in.u32();
        symbol.body_symbol_ref = in.u32();
        for (auto& byte : symbol.declaration_witness) byte = in.u8();
        const auto kind = static_cast<SymbolKind>(symbol.kind);
        const uint8_t has_async_result_type = in.u8();
        if (has_async_result_type && !skip_ast_type_expr(in)) return false;
        if (kind == static_cast<uint32_t>(SYMBOL_ENUM) && !skip_enum_decl(in)) {
            return false;
        }
        index->symbols.push_back(std::move(symbol));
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

bool decode_selected_semantic_pack_bodies(
    Reader& in, uint32_t type_count, SemanticPackModuleIndex* index,
    vj::semantic::body_image::CatalogueReadBudget* body_budget,
    SemanticPackTypeMarks& type_root_marks) {
    if (!index || index->body_at > in.size || index->body_size > in.size - index->body_at)
        return false;
    const auto body_wire = std::span<const std::uint8_t>(in.data + index->body_at,
                                                         index->body_size);
    vj::semantic::body_image::detail::Reader body_prefix{body_wire};
    for (auto expected : vj::semantic::body_image::detail::catalogue_magic)
        if (body_prefix.byte() != expected) return false;
    std::uint32_t body_version = 0;
    body_prefix.field(body_version);
    vj::semantic::body_image::Universe body_universe;
    body_prefix.field(body_universe);
    if (!body_prefix.good || body_version != 1 || body_universe.types != type_count ||
        !body_pack::identity_from_hex(index->generation, body_universe.identity)) return false;

    std::string body_error;
    auto bodies = vj::semantic::body_image::decode_catalogue(
        body_wire, body_universe, body_pack::schema, body_error, body_budget);
    if (!bodies || bodies->module != index->identity) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] selected body catalogue: %s\n",
                                     body_error.c_str());
        return false;
    }
    index->bodies = std::move(*bodies);

    // Body roots participate in type hydration only after this module is known
    // to be reachable from the entry closure.
    const auto root_generation = type_root_marks.begin_record();
    for (const auto type_id : index->type_roots)
        (void)type_root_marks.mark_once(type_id, root_generation);
    bool roots_valid = true;
    vj::semantic::body_image::detail::references(index->bodies, [&](const auto& ref) {
        using R = std::remove_cvref_t<decltype(ref)>;
        if constexpr (R::reference_kind == vj::semantic::body_image::ReferenceKind::Type) {
            if (!ref.empty() && ref.value > type_count) {
                roots_valid = false;
            } else if (!ref.empty() && type_root_marks.mark_once(ref.value, root_generation)) {
                index->type_roots.push_back(ref.value);
            }
        }
    });
    if (!roots_valid) {
        if (debug_enabled()) fprintf(stderr,
            "[semantic-pack] selected body type root out of range: %s\n",
            index->identity.c_str());
        return false;
    }

    // The full-pack index pass records symbol facts. Cross-check body-derived
    // symbol and declaration identities only for reachable modules.
    for (const auto& symbol : index->symbols) {
        const auto kind = static_cast<SymbolKind>(symbol.kind);
        const auto body_symbol_ref = symbol.body_symbol_ref;
        if (body_symbol_ref == 0 || body_symbol_ref > index->bodies.symbols.size()) {
            if (debug_enabled()) fprintf(stderr,
                "[semantic-pack] selected body symbol reference invalid: %s symbol=%s ref=%u count=%zu\n",
                index->identity.c_str(), symbol.name.c_str(), body_symbol_ref,
                index->bodies.symbols.size());
            return false;
        }
        const auto& body_symbol = index->bodies.symbols[body_symbol_ref - 1];
        const auto* body_declaration = body_symbol.declaration.empty() ? nullptr :
            &index->bodies.declarations[body_symbol.declaration.value - 1];
        if ((body_declaration ? body_declaration->identity :
             vj::semantic::body_image::Identity{}) != symbol.declaration_witness) {
            if (debug_enabled()) fprintf(stderr,
                "[semantic-pack] selected declaration witness mismatch: %s symbol=%s\n",
                index->identity.c_str(), symbol.name.c_str());
            return false;
        }
        if (body_declaration &&
            (kind == SYMBOL_FUNCTION || kind == SYMBOL_VARIABLE || kind == SYMBOL_CONSTANT)) {
            const auto expected_kind = kind == SYMBOL_FUNCTION
                ? ASTDeclType::DECL_FUNCTION : ASTDeclType::DECL_VARIABLE;
            if (body_declaration->kind != static_cast<std::uint32_t>(expected_kind) ||
                body_declaration->signature != body_symbol.type ||
                body_symbol.lexical_owner != body_declaration->enclosing) {
                if (debug_enabled()) fprintf(stderr,
                    "[semantic-pack] selected declaration contract mismatch: %s symbol=%s\n",
                    index->identity.c_str(), symbol.name.c_str());
                return false;
            }
        }
        if (body_symbol.name != symbol.name ||
            body_symbol.kind != static_cast<std::uint32_t>(kind) ||
            body_symbol.flags != symbol.flags || body_symbol.effects != symbol.effects ||
            body_symbol.visibility != symbol.visibility || body_symbol.type.value != symbol.type_id ||
            body_symbol.link_name != symbol.link_name ||
            body_symbol.overload_index != symbol.overload_index ||
            body_symbol.enum_discriminant != symbol.enum_discriminant ||
            body_symbol.source_offset > UINT32_MAX) {
            if (debug_enabled()) fprintf(stderr,
                "[semantic-pack] selected body symbol mismatch: %s symbol=%s\n",
                index->identity.c_str(), symbol.name.c_str());
            return false;
        }
    }
    return true;
}

bool file_fingerprint(const std::string& path, uint64_t* hash_out, uint64_t* size_out,
                      std::string* digest_out = nullptr) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    uint64_t hash = kFnvOffset;
    uint64_t size = 0;
    crypto_hash_sha256_state digest_state;
    if (digest_out) crypto_hash_sha256_init(&digest_state);
    std::array<char, 16384> buffer;
    while (stream) {
        stream.read(buffer.data(), buffer.size());
        const auto count = static_cast<std::size_t>(stream.gcount());
        for (std::size_t i = 0; i < count; ++i) {
            hash ^= static_cast<unsigned char>(buffer[i]);
            hash *= kFnvPrime;
        }
        if (count > UINT64_MAX - size) return false;
        size += count;
        if (digest_out) crypto_hash_sha256_update(&digest_state,
            reinterpret_cast<const unsigned char*>(buffer.data()), count);
    }
    if (stream.bad() || !stream.eof()) return false;
    if (digest_out) {
        unsigned char digest[crypto_hash_sha256_BYTES];
        crypto_hash_sha256_final(&digest_state, digest);
        constexpr char hex[] = "0123456789abcdef";
        digest_out->clear();
        digest_out->reserve(sizeof(digest) * 2);
        for (const auto byte : digest) {
            *digest_out += hex[byte >> 4];
            *digest_out += hex[byte & 15];
        }
    }
    *hash_out = hash;
    *size_out = size;
    return true;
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
    if (magic != vj::checked_artifact_format::magic || version != vj::checked_artifact_format::version) return false;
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
                if (type->as.function.type_param_variables)
                    for (size_t i = 0; i < type->as.function.type_param_count; ++i)
                        add(type->as.function.type_param_variables[i]);
                break;
            case TypeKind::TYPE_STRUCT:
                for (size_t i = 0; i < type->as.structure.field_count; ++i) add(type->as.structure.fields[i].type);
                if (type->as.structure.methods)
                    for (size_t i = 0; i < type->as.structure.method_count; ++i)
                        add(type->as.structure.methods[i].function_type);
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
        out.u32(static_cast<uint32_t>(i));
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
            if (type->as.function.type_param_variables &&
                !vj::semantic::function_parameter_variables_valid(type->as.function)) return false;
            out.u32(type->as.function.type_param_variables
                ? static_cast<uint32_t>(type->as.function.type_param_count) : 0);
            if (type->as.function.type_param_variables)
                for (size_t i = 0; i < type->as.function.type_param_count; ++i) {
                    const auto id = graph.get(type->as.function.type_param_variables[i]);
                    if (!id) return false;
                    out.u32(id);
                }
            break;
        case TypeKind::TYPE_STRUCT:
            out.string(type->as.structure.name, type->as.structure.name_length);
            out.u32(static_cast<uint32_t>(type->as.structure.field_count));
            for (size_t i = 0; i < type->as.structure.field_count; ++i) {
                const auto& field = type->as.structure.fields[i];
                out.string(field.name, field.name_length); out.u32(graph.get(field.type));
                out.u8(field.is_optional); out.u8(field.is_readonly);
                if (field.default_kind > TypeField::DefaultKind::Unsupported ||
                    (field.default_kind == TypeField::DefaultKind::String &&
                     ((field.default_string_length && !field.default_string) ||
                      field.default_string_length > kMaxItems))) return false;
                out.u8(static_cast<uint8_t>(field.default_kind));
                switch (field.default_kind) {
                    case TypeField::DefaultKind::None:
                    case TypeField::DefaultKind::Null:
                    case TypeField::DefaultKind::Unsupported:
                        break;
                    case TypeField::DefaultKind::Boolean:
                        out.u8(field.default_boolean);
                        break;
                    case TypeField::DefaultKind::Integer:
                        out.i64(field.default_integer);
                        break;
                    case TypeField::DefaultKind::Float: {
                        uint64_t bits = 0;
                        memcpy(&bits, &field.default_float, sizeof(bits));
                        out.u64(bits);
                        break;
                    }
                    case TypeField::DefaultKind::String:
                        out.string(field.default_string ? field.default_string : "",
                                   field.default_string_length);
                        break;
                }
            }
            if (type->as.structure.method_count > kMaxItems ||
                (type->as.structure.method_count && !type->as.structure.methods)) return false;
            out.u32(static_cast<uint32_t>(type->as.structure.method_count));
            for (size_t i = 0; i < type->as.structure.method_count; ++i) {
                const auto& method = type->as.structure.methods[i];
                if (!method.name || !method.name_length || !method.function_type) return false;
                const auto function_id = graph.get(method.function_type);
                if (!function_id) return false;
                out.string(method.name, method.name_length);
                out.u32(function_id);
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
                out.u32(graph.get(method.return_type)); out.u8(method.is_static); out.u8(method.is_variadic);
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
        const uint32_t ordinal = in.u32();
        if (!in.ok || ordinal != i) { in.ok = false; return nullptr; }
        params[i].ordinal = ordinal;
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
        if (type.param_count && !func.params) return nullptr;
        for (size_t i = 0; i < type.param_count; ++i) {
            memset(&func.params[i], 0, sizeof(ASTParam));
            const auto name = std::string("arg") + std::to_string(i); func.params[i].name = arena_string(arena, name); func.params[i].name_length = name.size();
            func.params[i].type_expr = ast_type_from_type(arena, type.param_types[i]);
            if (!func.params[i].name || !func.params[i].type_expr) return nullptr;
            if (i >= type.min_arity) {
                func.params[i].default_expr = ast_null_lit(arena, {});
                if (!func.params[i].default_expr) return nullptr;
            }
        }
        func.return_type_expr = ast_type_from_type(arena, type.return_type); func.is_variadic = type.is_variadic;
        if (!func.return_type_expr) return nullptr;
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
        if (type.field_count && !value.fields) return nullptr;
        for (size_t i = 0; i < type.field_count; ++i) {
            auto& field = value.fields[i];
            memset(&field, 0, sizeof(field));
            field.name = type.fields[i].name;
            field.name_length = type.fields[i].name_length;
            field.type_expr = ast_type_from_type(arena, type.fields[i].type);
            if (!field.type_expr) return nullptr;
            field.is_readonly = type.fields[i].is_readonly;
            field.is_public = true;
            const auto& source = type.fields[i];
            switch (source.default_kind) {
                case TypeField::DefaultKind::None:
                case TypeField::DefaultKind::Unsupported:
                    break;
                case TypeField::DefaultKind::Null:
                    field.default_value = ast_null_lit(arena, {});
                    break;
                case TypeField::DefaultKind::Boolean:
                    field.default_value = ast_bool_lit(arena, source.default_boolean, {});
                    break;
                case TypeField::DefaultKind::Integer:
                    field.default_value = ast_integer_lit(arena, source.default_integer, {});
                    break;
                case TypeField::DefaultKind::Float:
                    field.default_value = ast_float_lit(arena, source.default_float, {});
                    break;
                case TypeField::DefaultKind::String: {
                    const std::string text(source.default_string ? source.default_string : "",
                                           source.default_string_length);
                    const auto* copied = arena_string(arena, text);
                    if (!copied) return nullptr;
                    field.default_value = ast_string_lit(arena, copied, text.size(), {});
                    break;
                }
            }
            if (source.default_kind != TypeField::DefaultKind::None &&
                source.default_kind != TypeField::DefaultKind::Unsupported &&
                !field.default_value) return nullptr;
        }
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
        value.aliased_type = ast_type_from_type(arena, type.aliased_type); return value.aliased_type?decl:nullptr;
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

const char* module_compiler_intrinsic_owner(const VJModule* module) {
    const auto* intrinsic=module && module->resolved_path
        ? vj_intrinsic_module_by_virtual_path(module->resolved_path):nullptr;
    if (!intrinsic) return nullptr;
    if (module->source && module->source_length==intrinsic->source_length &&
        !std::memcmp(module->source,intrinsic->source,intrinsic->source_length))
        return intrinsic->builtin_owner_module;
    if (module_is_authenticated_executable_owner(module) && module->checked_source_digest &&
        source_sha256(std::string_view(intrinsic->source,intrinsic->source_length))==module->checked_source_digest)
        return intrinsic->builtin_owner_module;
    return nullptr;
}

bool module_loader_checked_context_identities(const VJModuleLoader* loader,
                                  std::span<const VJModule* const> modules,
                                  std::vector<std::string>& identities, std::string& error) {
    if (!loader) { error = "dependency export requires a canonical module owner"; return false; }
    std::unordered_map<const VJModule*, std::string> memo;
    std::unordered_set<const VJModule*> active;
    std::unordered_map<const VJModuleLoader*, VjResolutionInputs> resolution_inputs;
    std::optional<std::filesystem::path> standard_root;
    std::function<bool(const VJModule*, std::string&)> visit;
    visit = [&](const VJModule* current, std::string& result) {
        if (!current || !current->resolved_path) {
            error = "dependency export static edge has no canonical checked owner"; return false;
        }
        if (current->checked_context_identity) {
            const std::string_view cached(current->checked_context_identity);
            if (cached.size() != 64 || !std::all_of(cached.begin(), cached.end(), [](char c) {
                    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
                })) {
                error = "dependency export checked context is not a canonical SHA256 identity";
                return false;
            }
            result = cached;
            return true;
        }
        if (const auto found = memo.find(current); found != memo.end()) { result = found->second; return true; }
        if (current->semantic_interface_only || !current->source) {
            error = "dependency export owner has no admitted checked context"; return false;
        }
        if (!active.insert(current).second) {
            error = "dependency export checked context contains a cycle"; return false;
        }
        const auto path = weak_canonical(current->resolved_path);
        std::string owner = "canonical/" + path.generic_string();
        bool standard = false;
        if (loader->config.std_lib_path) {
            if (!standard_root) standard_root = weak_canonical(loader->config.std_lib_path);
            const auto relative = path.lexically_relative(*standard_root);
            if (!relative.empty() && *relative.begin() != "..") {
                owner = "std/" + relative.generic_string(); standard = true;
            }
        }
        const auto* intrinsic = vj_intrinsic_module_by_virtual_path(current->resolved_path);
        if (intrinsic) owner = intrinsic->import_path;
        std::string manifest_bytes, manifest_root;
        if (!standard && !intrinsic) {
            const auto* authority = current->semantic_analyzer ? current->semantic_analyzer->module_loader : loader;
            const auto [inputs, inserted] = resolution_inputs.try_emplace(authority);
            if (inserted && !module_loader_resolution_inputs(authority, inputs->second)) {
                error = "dependency export context has no admitted package resolution"; return false;
            }
            for (const auto& [root, manifest] : inputs->second.manifests) {
                const auto relative = path.lexically_relative(root);
                if (!relative.empty() && *relative.begin() != ".." && root.size() > manifest_root.size()) {
                    manifest_root = root; manifest_bytes = manifest->source_bytes;
                }
            }
            if (!manifest_root.empty()) {
                const auto relative = path.lexically_relative(weak_canonical(manifest_root.c_str()));
                if (relative.empty() || *relative.begin() == "..") {
                    error = "dependency export module escaped its admitted package root"; return false;
                }
                owner = "package/" + relative.generic_string();
            }
        }
        std::vector<std::pair<std::string,std::string>> edges;
        if (current->semantic_analyzer) {
            for (const auto& edge : current->semantic_analyzer->checked_module_edges) {
                std::size_t length = 0;
                const char* specifier = edge.declaration ? semantic_static_module_specifier(*edge.declaration,length) : nullptr;
                std::string target;
                if (!specifier || !length || !visit(edge.definition_owner,target)) {
                    if (error.empty()) error = "dependency export context has an incomplete checked static edge";
                    return false;
                }
                edges.emplace_back(std::string(specifier,length),std::move(target));
            }
        } else if (!intrinsic) {
            error = "dependency export source has no checked static edge authority"; return false;
        }
        std::sort(edges.begin(),edges.end());
        crypto_hash_sha256_state state{};
        crypto_hash_sha256_init(&state);
        const auto feed = [&](std::string_view value) {
            unsigned char size[8];
            for (unsigned i = 0; i < 8; ++i) size[i] = static_cast<unsigned char>(std::uint64_t(value.size()) >> (8 * i));
            crypto_hash_sha256_update(&state,size,sizeof(size));
            crypto_hash_sha256_update(&state,reinterpret_cast<const unsigned char*>(value.data()),value.size());
        };
        // A checked module generation follows logical package identity. The
        // manifest bytes and package-relative module path authenticate the
        // owner; the absolute checkout/install root is intentionally excluded
        // so a valid package remains linkable after relocation.
        feed("vj-checked-module-context/v3"); feed(owner);
        feed(std::string_view(current->source,current->source_length));
        feed(manifest_root.empty() ? std::string_view{} : std::string_view{"manifest-root/v1"});
        feed(manifest_bytes); feed(std::to_string(edges.size()));
        for (const auto& [specifier,target] : edges) { feed(specifier); feed(target); }
        unsigned char digest[crypto_hash_sha256_BYTES]; crypto_hash_sha256_final(&state,digest);
        constexpr char hex[] = "0123456789abcdef";
        std::string output; output.reserve(sizeof(digest)*2);
        for (const auto byte : digest) { output += hex[byte>>4]; output += hex[byte&15]; }
        active.erase(current); memo.emplace(current,output); result = std::move(output); return true;
    };
    std::vector<std::string> staged;
    staged.reserve(modules.size());
    for (const auto* module : modules) {
        std::string result;
        if (!visit(module,result)) return false;
        staged.push_back(std::move(result));
    }
    identities = std::move(staged); error.clear(); return true;
}

bool module_loader_checked_context_identity(const VJModuleLoader* loader, const VJModule* module,
                                  std::string& identity, std::string& error) {
    const VJModule* modules[] = {module};
    std::vector<std::string> identities;
    if (!module_loader_checked_context_identities(loader, modules, identities, error)) return false;
    identity = std::move(identities.front());
    return true;
}

#include "semantic_body_publisher.hpp"

bool module_semantic_pack_write(VJModuleLoader* loader, const char* output_path,
                                const char* producer_identity,
                                const char* compile_input_fingerprint,
                                VJSemanticPackKind kind) {
    if (!loader || !loader->cache || !output_path || !producer_identity ||
        producer_identity[0] == '\0' || !compile_input_fingerprint ||
        compile_input_fingerprint[0] == '\0') return false;
    struct ModuleRecord { VJModule* module; std::string identity; std::vector<SymbolRecord> symbols; vj::semantic::body_image::Catalogue bodies; std::vector<std::uint32_t> body_symbols; std::vector<vj::semantic::SemanticModuleDependency> dependencies; };
    std::vector<ModuleRecord> modules;
    TypeGraph graph;
    std::unordered_set<std::string> forwarded_origins;
    for (size_t i=0;i<loader->cache->module_count;++i) {
        const auto* module=loader->cache->module_list[i];
        if (!module_is_ready_for_semantic_reuse(module)) continue;
        for (size_t j=0;j<module->symbol_count;++j) {
            const auto& item=module->symbols[j];
            if (item.is_function && item.origin_module_path && module->resolved_path &&
                std::strcmp(item.origin_module_path,module->resolved_path)!=0)
                forwarded_origins.emplace(item.origin_module_path);
        }
    }
    for (size_t i = 0; i < loader->cache->module_count; ++i) {
        VJModule* module = loader->cache->module_list[i]; std::string identity;
        if (loader->cli_entry_path && module->resolved_path &&
            strcmp(loader->cli_entry_path, module->resolved_path) == 0) {
            continue;
        }
        // The compiler supplies intrinsic source. Retain references to its
        // checked declarations without serializing a second source owner.
        if (module->resolved_path && vj_intrinsic_module_by_virtual_path(module->resolved_path)) continue;
        if (!module_is_ready_for_semantic_reuse(module) || !relative_identity(loader, module->resolved_path, &identity)) continue;
        // A forwarding function retains its defining record, including a
        // reserved-package origin. Collision admission reuses the exact
        // canonical owner rather than publishing a shadow declaration owner.
        if (kind==VJSemanticPackKind::APPLICATION && identity.rfind("std/",0)==0 &&
            !forwarded_origins.contains(module->resolved_path)) continue;
        ModuleRecord record{module, std::move(identity), {}, {}, {}, {}};
        auto* table = static_cast<SymbolTable*>(module->semantic_symbol_table);
        scope_foreach(table->global_scope, collect_symbol, &record.symbols);
        for (const auto& item : record.symbols) {
            const auto* symbol = item.symbol;
            if (symbol && symbol->kind == SYMBOL_FUNCTION && symbol->type &&
                symbol->type->kind == TypeKind::TYPE_FUNCTION &&
                !vj::semantic::function_parameter_variables_valid(symbol->type->as.function)) return false;
        }
        // The admitted signature is immutable; serialization does not reconstruct it from source.
        std::sort(record.symbols.begin(), record.symbols.end(), [](const auto& a, const auto& b) { return strcmp(a.symbol->name, b.symbol->name) < 0 || (strcmp(a.symbol->name, b.symbol->name) == 0 && a.symbol->overload_index < b.symbol->overload_index); });
        for (const auto& symbol : record.symbols) graph.add(symbol.symbol->type);
        modules.push_back(std::move(record));
    }
    std::sort(modules.begin(), modules.end(), [](const auto& a, const auto& b) { return a.identity < b.identity; });
    if (modules.empty()) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] no reusable modules\n");
        return false;
    }

    body_pack::Publisher body_publisher(loader, graph);
    if (!body_publisher.discover()) {
        fprintf(stderr, "Error: checked package body discovery: %s\n", body_publisher.error().c_str());
        return false;
    }
    size_t dependency_budget = kMaxItems;
    for (auto& record : modules) {
        if (!body_publisher.publish(record.module, record.identity, record.symbols, record.bodies, record.body_symbols)) {
            fprintf(stderr, "Error: checked package body publication %s: %s\n", record.identity.c_str(), body_publisher.error().c_str());
            return false;
        }
        std::unordered_map<std::string, std::string> seen_dependencies;
        const auto reject_dependency = [&](const char* reason, const VJModule* owner) {
            fprintf(stderr, "Error: checked package dependency publication %s -> %s: %s\n",
                record.identity.c_str(), owner && owner->resolved_path ? owner->resolved_path : "<missing>", reason);
            return false;
        };
        const auto append_dependency = [&](const VJModule* owner, std::string_view required_generation) {
            std::string identity, generation, error;
            if (!owner || !owner->resolved_path ||
                (!module_is_authenticated_executable_owner(owner) && !module_is_body_complete_owner(owner)))
                return reject_dependency("owner is not body-complete or authenticated", owner);
            if (!module_loader_checked_context_identity(loader, owner, generation, error))
                return reject_dependency(error.empty() ? "owner lacks a checked generation" : error.c_str(), owner);
            if (!required_generation.empty() && generation != required_generation)
                return reject_dependency("owner generation disagrees with retained proof", owner);
            // Registered compiler capabilities retain their checked context and
            // host catalogue authority, not a second relocatable wrapper owner.
            if (const auto* intrinsic = vj_intrinsic_module_by_virtual_path(owner->resolved_path);
                intrinsic && intrinsic->function_count != 0 && module_compiler_intrinsic_owner(owner)) return true;
            if (!relative_identity(loader, owner->resolved_path, &identity))
                return reject_dependency("owner has no relocatable package identity", owner);
            const auto [found, inserted] = seen_dependencies.emplace(identity, generation);
            if (!inserted) return found->second == generation || reject_dependency("conflicting dependency generations", owner);
            if (!dependency_budget) return reject_dependency("package dependency row limit exceeded", owner);
            --dependency_budget;
            record.dependencies.push_back({std::move(identity), std::move(generation)});
            return true;
        };
        if (module_is_authenticated_executable_owner(record.module)) {
            const auto* store = record.module->checked_body_store;
            if (!store || !store->bindings) return reject_dependency("retained dependency bindings are absent", record.module);
            for (const auto& dependency : store->dependencies) {
                const auto path = store->bindings->module_paths.find(dependency.module);
                if (path == store->bindings->module_paths.end())
                    return reject_dependency("retained dependency identity is unresolved", record.module);
                if (!append_dependency(module_cache_get(loader->cache, path->second.c_str()), dependency.generation)) return false;
            }
        } else {
            if (!record.module->semantic_analyzer) return reject_dependency("source dependency owner lacks an analyzer", record.module);
            for (const auto& edge : record.module->semantic_analyzer->checked_module_edges) {
                if (!edge.declaration) return reject_dependency("checked edge has no declaration", edge.definition_owner);
                if (!append_dependency(edge.definition_owner, {})) return false;
            }
        }
    }
    // Type discovery is now complete. Every image sees this exact final table.
    for (auto& record : modules) {
        record.bodies.universe.types = static_cast<std::uint32_t>(graph.types.size());
        for (auto& image : record.bodies.bodies) image.universe = record.bodies.universe;
    }
    std::unordered_set<std::string> packed_paths;
    for (const auto& record : modules) packed_paths.emplace(record.module->resolved_path);
    constexpr std::string_view nominal_witness_prefix = "nominal-owner/";
    std::map<std::string, std::string> nominal_witnesses;
    for (const Type* type : graph.types) {
        if (!type || type->kind != TypeKind::TYPE_STRUCT ||
            !type->as.structure.defining_module_path ||
            packed_paths.contains(type->as.structure.defining_module_path)) continue;
        const VJModule* owner = module_cache_get(loader->cache,
                                                 type->as.structure.defining_module_path);
        std::string identity;
        if (!owner || (!module_is_authenticated_executable_owner(owner) &&
                       !module_is_body_complete_owner(owner)) ||
            !relative_identity(loader, owner->resolved_path, &identity)) return false;
        const std::string digest = owner->checked_source_digest
            ? owner->checked_source_digest
            : owner->source ? source_sha256(std::string_view(owner->source, owner->source_length))
                            : std::string();
        if (digest.size() != 64) return false;
        const auto [found, inserted] = nominal_witnesses.emplace(std::move(identity), digest);
        if (!inserted && found->second != digest) return false;
    }
    for (auto& record : modules) {
        for (const auto& [identity, digest] : nominal_witnesses) {
            if (!dependency_budget) return false;
            --dependency_budget;
            record.dependencies.push_back({std::string(nominal_witness_prefix) + identity, digest});
        }
    }
    vj::semantic::body_image::detail::Budget body_budget;
    for (const auto& record : modules) body_budget.field(record.bodies);
    if (!body_budget.good) return false;
    std::size_t body_wire_total = 0;
    Writer payload;
    const char* aggregate_path = getenv("VJ_BYTECODE_AGGREGATE_OUTPUT");
    std::string declared_program;
    if (kind == VJSemanticPackKind::APPLICATION && loader->cli_entry_path) {
        VjPackageResolutionSession manifest_session;
        std::shared_ptr<const VjPackageManifest> manifest; std::string root;
        const int status = manifest_session.nearest_manifest(loader->cli_entry_path, root, manifest);
        if (status < 0) return false;
        if (status > 0 && manifest && !manifest->checked_interface.empty()) {
            std::string declared_interface;
            if (!vj_package_checked_paths(root, *manifest, declared_interface, declared_program) ||
                weak_canonical(output_path) != weak_canonical(declared_interface.c_str())) return false;
            aggregate_path = declared_program.c_str();
        }
    }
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
    VjPackageResolutionSession observed_manifest_session;
    for (const auto& record : modules) {
        payload.string(record.identity.data(), record.identity.size());
        payload.string(record.module->name, record.module->name_length);
        // Publish freshness fields and source identity for one admitted generation.
        // An edit between semantic checking and pack writing must reject, rather
        // than give old declarations the new file's freshness metadata.
        std::string source_identity, identity_error;
        if (!module_loader_checked_context_identity(loader, record.module, source_identity, identity_error)) return false;
        uint64_t before_size = 0, before_write_time = 0;
        if (!file_metadata(record.module->resolved_path, &before_size, &before_write_time)) return false;
        std::ifstream stream(record.module->resolved_path, std::ios::binary);
        if (!stream) return false;
        const std::string observed_bytes{std::istreambuf_iterator<char>(stream), {}};
        if (stream.bad()) return false;
        const auto observed_digest = source_sha256(observed_bytes);
        const std::string source_digest = record.module->checked_source_digest
            ? record.module->checked_source_digest
            : (record.module->source ? source_sha256(std::string_view(record.module->source,record.module->source_length)) : "");
        if (source_digest != observed_digest) return false;
        uint64_t source_write_time = 0, metadata_size = 0;
        if (!file_metadata(record.module->resolved_path, &metadata_size, &source_write_time) ||
            metadata_size != observed_bytes.size() || metadata_size != before_size ||
            source_write_time != before_write_time) return false;
        const auto source_hash = fingerprint(reinterpret_cast<const unsigned char*>(observed_bytes.data()), observed_bytes.size());
        const auto source_size = observed_bytes.size();
        payload.u64(source_hash);
        payload.u64(source_size);
        payload.u64(source_write_time);
        payload.string(record.module->interface_fingerprint);
        payload.string(record.module->dependency_interface_fingerprint);
        payload.string(source_identity.data(), source_identity.size());
        payload.string(source_digest.data(), source_digest.size());
        ManifestWitness admitted_manifest, observed_manifest;
        const bool admitted_manifest_valid = admitted_manifest_witness(
            loader, *record.module, record.identity, admitted_manifest);
        const bool observed_manifest_valid = current_manifest_witness(
            loader, record.identity, record.module->resolved_path, observed_manifest_session, observed_manifest);
        if (!admitted_manifest_valid || !observed_manifest_valid || admitted_manifest != observed_manifest) {
            if (debug_enabled()) fprintf(stderr,
                "[semantic-pack] publication manifest mismatch: module=%s admitted=%s:%s (%d) observed=%s:%s (%d)\n",
                record.module->resolved_path, admitted_manifest.identity.c_str(), admitted_manifest.digest.c_str(),
                admitted_manifest_valid, observed_manifest.identity.c_str(), observed_manifest.digest.c_str(),
                observed_manifest_valid);
            return false;
        }
        payload.string(admitted_manifest.identity.data(), admitted_manifest.identity.size());
        payload.string(admitted_manifest.digest.data(), admitted_manifest.digest.size());
        std::string body_error;
        const auto body_bytes = vj::semantic::body_image::encode_catalogue(record.bodies, body_pack::schema, body_error);
        if (!body_bytes || body_bytes->size() > vj::semantic::body_image::max_bytes - body_wire_total) return false;
        body_wire_total += body_bytes->size();
        payload.u32(static_cast<std::uint32_t>(body_bytes->size()));
        payload.bytes.insert(payload.bytes.end(), body_bytes->begin(), body_bytes->end());
        if (!vj::semantic::write_semantic_dependencies(payload, record.dependencies)) return false;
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
        for (std::size_t symbol_index = 0; symbol_index < record.symbols.size(); ++symbol_index) {
            const Symbol* symbol = record.symbols[symbol_index].symbol;
            payload.string(symbol->name);
            payload.u32(static_cast<uint32_t>(symbol->kind));
            payload.u32(symbol->flags);
            payload.u32(symbol->function_effects);
            payload.u32(static_cast<uint32_t>(symbol->visibility)); payload.u32(graph.get(symbol->type)); payload.string(symbol->link_name); payload.u32(symbol->overload_index);
            payload.u32(static_cast<uint32_t>(symbol->enum_discriminant));
            payload.u32(record.body_symbols[symbol_index]);
            const auto declaration_ref = record.bodies.symbols[record.body_symbols[symbol_index]-1].declaration;
            const auto declaration_witness = declaration_ref.empty() ? vj::semantic::body_image::Identity{}
                : record.bodies.declarations[declaration_ref.value-1].identity;
            for (const auto byte : declaration_witness) payload.u8(byte);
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
    const ASTProgram* entry_ast, const char* package_root, const char* expected_program,
    VJSemanticPackLoadOutcome* outcome, const VJSemanticPackKind* expected_kind,
    const std::vector<std::string>* additional_imports,
    const vj::PackageCompilationSession* discovered_package) {
    if (outcome) *outcome = VJSemanticPackLoadOutcome::REJECTED;
    if (!loader || loader->read_only_view || !loader->cache || !loader->arena || !type_ctx || !pack_path ||
        !expected_compile_input_fingerprint ||
        expected_compile_input_fingerprint[0] == '\0') return false;
    // The scoped view changes resolution coordinates and the allocation region.
    // Published modules retain their pack owner, never this stack view.
    VJModuleLoader* const owning_loader = loader;
    VJModuleLoader scoped_loader = *loader;
    if (package_root) scoped_loader.config.project_root = package_root;
    // Closure-selection resolution is call-local, including package-root views.
    // Rejected pack probes cannot populate the accepted loader resolution memo.
    scoped_loader.resolution_cache = nullptr;
    loader = &scoped_loader;
    const auto pack_start = std::chrono::steady_clock::now();
    auto phase_started = pack_start;
    FILE* stream = fopen(pack_path, "rb");
    if (!stream) {
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
        return false;
    }
    if (fseek(stream, 0, SEEK_END) != 0) {
        fclose(stream);
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
        return false;
    }
    const long length = ftell(stream);
    if (length < 28 || fseek(stream, 0, SEEK_SET) != 0) {
        fclose(stream);
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
        return false;
    }
    std::vector<unsigned char> bytes(static_cast<size_t>(length));
    if (fread(bytes.data(), 1, bytes.size(), stream) != bytes.size()) {
        fclose(stream);
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
        return false;
    }
    fclose(stream);
    trace_pack_phase("module.semantic-pack.read", phase_started);
    Reader header{bytes.data(), bytes.size()};
    for (unsigned char expected : kMagic) if (header.u8() != expected) header.ok = false;
    const uint32_t version = header.u32(); const uint64_t expected_hash = header.u64(); const uint64_t payload_size = header.u64();
    if (!header.ok || version != kVersion || payload_size != bytes.size() - header.at || fingerprint(bytes.data() + header.at, payload_size) != expected_hash) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] invalid header or payload fingerprint\n");
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
        return false;
    }
    trace_pack_phase("module.semantic-pack.authenticate", phase_started);
    Reader in{bytes.data() + header.at, static_cast<size_t>(payload_size)};
    const std::string aggregate_name = in.string();
    const uint64_t expected_aggregate_hash = in.u64();
    const uint64_t expected_aggregate_size = in.u64();
    const auto kind = static_cast<VJSemanticPackKind>(in.u8());
    if (!in.ok || kind > VJSemanticPackKind::APPLICATION ||
        (expected_kind && kind != *expected_kind)) {
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
        return false;
    }
    const char* configured_aggregate = expected_program ? nullptr : getenv("VJ_STDLIB_BYTECODE_AGGREGATE");
    std::filesystem::path aggregate_path =
        expected_program ? std::filesystem::path(expected_program) :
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
    // Declaration-only tooling may omit an executable claim. Any claimed
    // program must authenticate even when this call has no execution entry.
    const bool aggregate_required = kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES ||
        executable_application || !aggregate_name.empty();
    const bool aggregate_valid = !aggregate_required ||
        (!aggregate_name.empty() &&
         checked_package_image_header(aggregate_path.string()) &&
         file_fingerprint(aggregate_path.string(), &aggregate_hash, &aggregate_size) &&
         aggregate_hash == expected_aggregate_hash &&
         aggregate_size == expected_aggregate_size);
    if (!aggregate_valid) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] aggregate bytecode mismatch kind=%u aggregate=%s\n",
                                      static_cast<unsigned>(kind), aggregate_valid ? "valid" : "invalid");
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
        return false;
    }
    const std::string packed_producer_identity = in.string();
    const std::string packed_compile_input_fingerprint = in.string();
    if (!in.ok || packed_producer_identity.empty() ||
        packed_compile_input_fingerprint != expected_compile_input_fingerprint) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] compiler producer mismatch\n");
        if (outcome) *outcome = VJSemanticPackLoadOutcome::INVALID_ARTIFACT;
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
    // Function type-variable rows need duplicate detection while the scanner
    // is still operating on the authenticated byte image. Reuse the same
    // dense mark table later used for per-module root de-duplication instead
    // of constructing an allocating hash set for every function type.
    SemanticPackTypeMarks type_root_marks(type_count);
    // The scanner records a small, bounded set of type edges per record.  A
    // one-time capacity plan avoids repeated growth while retaining the same
    // authenticated ordering and fail-closed bounds checks.
    if (static_cast<size_t>(type_count) <= SIZE_MAX / 2)
        type_references.reserve(static_cast<size_t>(type_count) * 2);
    std::vector<uint32_t> body_references;
    body_references.reserve(8);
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
        const auto skip_type_params = [&](Reader& source) -> uint32_t {
            const uint32_t count = source.u32();
            if (!source.count(count)) return 0;
            for (uint32_t i = 0; i < count; ++i) {
                (void)source.string();
                read_type_id(source);
                read_type_id(source);
                // Version 21 carries the explicit declaration-parameter
                // ordinal. The scanner must consume and validate it before
                // advancing to the function/struct/interface body tail;
                // otherwise module records become misaligned even though the
                // full decoder would reject the same package later.
                if (source.u32() != i) source.ok = false;
            }
            return count;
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
                const auto parameters = skip_type_params(body);
                const auto variables = body.u32();
                if (!body.count(variables) || (variables && variables != parameters)) return false;
                const auto type_root_generation = variables
                    ? type_root_marks.begin_record() : 0;
                for (uint32_t i = 0; i < variables; ++i) {
                    const auto id = body.u32();
                    if (!type_root_marks.mark_once(id, type_root_generation)) return false;
                    if (references) references->push_back(id);
                }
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
                    const uint8_t default_kind = body.u8();
                    if (default_kind > static_cast<uint8_t>(TypeField::DefaultKind::Unsupported)) {
                        body.ok = false;
                        break;
                    }
                    switch (static_cast<TypeField::DefaultKind>(default_kind)) {
                        case TypeField::DefaultKind::None:
                        case TypeField::DefaultKind::Null:
                        case TypeField::DefaultKind::Unsupported:
                            break;
                        case TypeField::DefaultKind::Boolean:
                            if (body.u8() > 1) body.ok = false;
                            break;
                        case TypeField::DefaultKind::Integer:
                            (void)body.i64();
                            break;
                        case TypeField::DefaultKind::Float:
                            (void)body.u64();
                            break;
                        case TypeField::DefaultKind::String:
                            (void)body.string();
                            break;
                    }
                    if (!body.ok) break;
                }
                count = body.u32();
                if (!body.count(count)) break;
                for (uint32_t i = 0; i < count; ++i) {
                    (void)body.string();
                    read_type_id(body);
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
    vj::semantic::body_image::CatalogueReadBudget body_read_budget;
    size_t dependency_budget = kMaxItems;
    const bool profile_detail = getenv("VJ_SEMANTIC_PACK_PROFILE_DETAIL") != nullptr;
    for (uint32_t i = 0; i < module_count; ++i) {
        const auto type_root_generation = type_root_marks.begin_record();
        SemanticPackModuleIndex index;
        if (!scan_semantic_pack_module_record(in, loader, type_count, &index,
                                              dependency_budget, type_root_marks,
                                              type_root_generation)) {
            if (debug_enabled()) {
                fprintf(stderr, "[semantic-pack] malformed module index at %u\n", i);
            }
            return false;
        }
        module_index.push_back(std::move(index));
    }
    trace_pack_phase("module.semantic-pack.index", phase_started);
    if (!in.ok || in.at != in.size) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] module index trailing data or malformed input at=%zu size=%zu\n",
                                      in.at, in.size);
        return false;
    }

    std::vector<bool> selected(module_index.size(), true);
    double selection_resolution_ms = 0.0;
    size_t selection_resolution_count = 0;
    size_t selection_direct_hits = 0;
    size_t selection_discovery_hits = 0;
    // A source entry with an authenticated, empty import closure cannot reach
    // any dependency module, so retain the authenticated index but defer all
    // module/type hydration. For a non-empty closure, both application packs
    // and installed dependency packs use the same indexed transitive-closure
    // resolver. Dependency rows retain nominal/re-export ownership that is not
    // necessarily named by the entry's direct imports; selecting the complete
    // authenticated closure preserves that authority without hydrating
    // unrelated package interfaces.
    if (kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES && entry_ast &&
        entry_path && entry_path[0] != '\0' && entry_ast->import_count == 0) {
        selected.assign(module_index.size(), false);
        trace_pack_phase("module.semantic-pack.empty-entry-closure", phase_started);
    }
    const bool resolve_entry_imports =
        (kind == VJSemanticPackKind::APPLICATION ||
         kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES) &&
        entry_path && entry_path[0] != '\0' && entry_ast;
    std::vector<std::string> entry_import_paths;
    if (resolve_entry_imports) {
        entry_import_paths.reserve(entry_ast->import_count);
        for (size_t i = 0; i < entry_ast->import_count; ++i) {
            const VJImportDecl* import_decl = entry_ast->imports[i];
            if (!import_decl || !import_decl->module_path) continue;
            entry_import_paths.emplace_back(import_decl->module_path,
                                            import_decl->module_path_length);
        }
    }
    if (resolve_entry_imports && additional_imports) {
        entry_import_paths.insert(entry_import_paths.end(), additional_imports->begin(),
                                  additional_imports->end());
    }
    std::string entry_manifest_root;
    std::shared_ptr<const VjPackageManifest> entry_manifest;
    const int entry_manifest_status = resolve_entry_imports && entry_path
        ? module_loader_nearest_manifest(owning_loader, entry_path, entry_manifest_root,
                                         entry_manifest)
        : 0;
    if (entry_manifest_status < 0) return false;
    const std::string_view project_namespace = entry_manifest && !entry_manifest->name.empty()
        ? std::string_view(entry_manifest->name) : std::string_view{};
    const std::vector<std::string> empty_selection_imports;
    const auto& selection_imports = resolve_entry_imports
        ? entry_import_paths : empty_selection_imports;
    auto selection_indexes = semantic_pack_authenticated_entry_selection_indexes(
        entry_path ? entry_path : "", module_index, selection_imports,
        [](const SemanticPackModuleIndex& module) -> const std::string& {
            return module.resolved_path;
        },
        [](const SemanticPackModuleIndex& module) -> const std::string& {
            return module.identity;
        },
        [](const SemanticPackModuleIndex& module, std::string_view project_namespace,
           auto&& add_direct_path) {
            semantic_pack_add_identity_import_aliases(
                module.identity, module.resolved_path, project_namespace,
                add_direct_path);
        }, project_namespace);
    if (!selection_indexes.valid) return false;
    auto& identity_paths = selection_indexes.identity_paths;

    if (resolve_entry_imports) {
        selected.assign(module_index.size(), false);
        auto& by_path = selection_indexes.modules_by_path;
        auto& direct_selection_paths = selection_indexes.direct_paths;
        const auto* discovered_entry = discovered_package && !package_root &&
            kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES &&
            discovered_package->owns_completed_discovery(owning_loader, entry_ast) &&
            discovered_package->is_entry_path(entry_path)
            ? discovered_package->modules().front().canonical_path.c_str() : nullptr;
        std::unordered_map<std::string, std::string> resolved_selection_paths;
        resolved_selection_paths.reserve(entry_import_paths.size());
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
            if (discovered_entry) {
                if (const auto* path = discovered_package->lookup_module_path(import_path.c_str(), discovered_entry)) {
                    const auto size = std::strlen(path);
                    if (size >= resolved_path_size) return false;
                    std::memcpy(resolved_path, path, size + 1);
                    ++selection_discovery_hits;
                    return true;
                }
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
        const std::filesystem::path project_root = loader->config.project_root
            ? weak_canonical(loader->config.project_root)
            : std::filesystem::path();
        const auto is_project_owned_path = [&](const std::string& resolved_path) {
            if (project_root.empty()) return false;
            const auto relative = weak_canonical(resolved_path.c_str()).lexically_relative(project_root);
            return !relative.empty() && relative != "." && relative != ".." &&
                relative.native().rfind(".." + std::string(1, std::filesystem::path::preferred_separator), 0) != 0;
        };
        const auto is_declared_dependency = [&](const std::string& import_path) {
            if (!entry_manifest) return false;
            for (const auto& [name, path] : entry_manifest->dependencies) {
                (void)path;
                if (import_path == name || (import_path.size() > name.size() &&
                    import_path.compare(0, name.size(), name) == 0 && import_path[name.size()] == '/'))
                    return true;
            }
            return false;
        };
        std::vector<size_t> pending;
        for (const auto& import_path : entry_import_paths) {
            const auto direct_import = direct_selection_paths.find(import_path);
            const bool direct_import_indexed =
                direct_import != direct_selection_paths.end() &&
                !direct_import->second.empty();
            if (semantic_pack_defer_unindexed_entry_package_import(
                    import_path, project_namespace, direct_import_indexed)) {
                continue;
            }
            char resolved_path[PATH_MAX] = {};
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
                if (!application_owned_edge) {
                    // Selection has not hydrated any types or modules. The
                    // ordinary package graph can diagnose the entry import.
                    if (outcome) *outcome = VJSemanticPackLoadOutcome::UNRESOLVED_ENTRY_IMPORT;
                    return false;
                }
                continue;
            }
            const auto found = by_path.find(resolved_path);
            if (found == by_path.end()) {
                // The entry source owns its relative/filesystem imports; an
                // installed dependency pack must not absorb application
                // modules. Logical/package imports, however, are part of the
                // installed pack's claimed authenticated closure and must be
                // present in its index.
                const bool application_owned_edge =
                    !import_path.empty() &&
                    (import_path[0] == '.' || import_path[0] == '/' ||
                     import_path[0] == '\\');
                if (kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES &&
                    !application_owned_edge && !is_project_owned_path(resolved_path) &&
                    !is_declared_dependency(import_path)) {
                    if (debug_enabled()) fprintf(stderr,
                        "[semantic-pack] installed entry import outside index: %s -> %s\n",
                        entry_path ? entry_path : "", resolved_path);
                    return false;
                }
                continue;
            }
            pending.push_back(found->second);
        }
        while (!pending.empty()) {
            const size_t current = pending.back();
            pending.pop_back();
            if (selected[current]) continue;
            selected[current] = true;
            for (const auto& dependency : module_index[current].dependencies) {
                if (dependency.module.starts_with("nominal-owner/")) continue;
                // The authenticated index already resolved each represented
                // identity using this loader and rejected conflicting paths.
                const auto indexed = identity_paths.find(dependency.module);
                std::string external_path;
                if (indexed == identity_paths.end() &&
                    !resolve_identity(loader, dependency.module, &external_path)) return false;
                const auto& resolved_path = indexed == identity_paths.end()
                    ? external_path : indexed->second;
                const auto found = by_path.find(resolved_path);
                if (found == by_path.end()) {
                    if (vj_intrinsic_module_by_virtual_path(resolved_path.c_str())) continue;
                    if (kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES) {
                        if (debug_enabled()) fprintf(stderr,
                            "[semantic-pack] installed dependency outside index: %s -> %s\n",
                            dependency.module.c_str(), resolved_path.c_str());
                        return false;
                    }
                    continue;
                }
                pending.push_back(found->second);
            }
        }
    }
    trace_pack_phase("module.semantic-pack.selection", phase_started);
    if (package_root && loader->config.std_lib_path &&
        vj_binary_stdlib(loader->config.std_lib_path)) {
        std::vector<std::string> stdlib_imports;
        for (std::size_t module_id = 0; module_id < module_index.size(); ++module_id) {
            if (!selected[module_id]) continue;
            for (const auto& dependency : module_index[module_id].dependencies) {
                std::string_view identity(dependency.module);
                if (identity.starts_with("nominal-owner/"))
                    identity.remove_prefix(sizeof("nominal-owner/") - 1);
                if (!identity.starts_with("std/") || !identity.ends_with(".vj")) continue;
                identity.remove_prefix(4);
                identity.remove_suffix(3);
                std::string import = "std.";
                for (char character : identity)
                    import += character == '/' ? '.' : character;
                stdlib_imports.push_back(std::move(import));
            }
        }
        std::sort(stdlib_imports.begin(), stdlib_imports.end());
        stdlib_imports.erase(std::unique(stdlib_imports.begin(), stdlib_imports.end()),
                            stdlib_imports.end());
        if (!stdlib_imports.empty()) {
            const auto pack = (std::filesystem::path(loader->config.std_lib_path)
                .parent_path() / "stdlib.vjsi").string();
            ASTProgram empty_entry{};
            const auto expected_kind = VJSemanticPackKind::INSTALLED_DEPENDENCIES;
            if (!module_semantic_pack_load_for_entry(
                    owning_loader, type_ctx, pack.c_str(),
                    expected_compile_input_fingerprint, entry_path, &empty_entry,
                    nullptr, nullptr, nullptr, &expected_kind, &stdlib_imports)) return false;
        }
    }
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

    for (size_t i = 0; i < module_index.size(); ++i) {
        if (!selected[i]) continue;
        if (!decode_selected_semantic_pack_bodies(
                in, type_count, &module_index[i], &body_read_budget,
                type_root_marks)) {
            if (debug_enabled()) fprintf(stderr,
                "[semantic-pack] selected module body mismatch: %s\n",
                module_index[i].identity.c_str());
            return false;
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

    auto pack_owner = std::make_unique<vj::semantic::SemanticPackOwner>();
    if (!pack_owner->arena) return false;
    scoped_loader.arena = pack_owner->arena;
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
            case TypeKind::TYPE_FUNCTION: {
                read_refs(&type->as.function.param_types,
                          &type->as.function.param_count);
                type->as.function.min_arity = body.u32();
                type->as.function.return_type = type_ref(types, body.u32(), body);
                type->as.function.is_variadic = body.u8();
                type->as.function.type_params = read_params(
                    &type->as.function.type_param_count);
                size_t variables = 0;
                read_refs(&type->as.function.type_param_variables, &variables);
                if (variables && variables != type->as.function.type_param_count) body.ok = false;
                break;
            }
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
                    const uint8_t default_kind = body.u8();
                    if (default_kind > static_cast<uint8_t>(TypeField::DefaultKind::Unsupported)) {
                        body.ok = false;
                        break;
                    }
                    field.default_kind = static_cast<TypeField::DefaultKind>(default_kind);
                    switch (field.default_kind) {
                        case TypeField::DefaultKind::None:
                        case TypeField::DefaultKind::Null:
                        case TypeField::DefaultKind::Unsupported:
                            break;
                        case TypeField::DefaultKind::Boolean: {
                            const uint8_t value = body.u8();
                            if (value > 1) body.ok = false;
                            field.default_boolean = value != 0;
                            break;
                        }
                        case TypeField::DefaultKind::Integer:
                            field.default_integer = body.i64();
                            break;
                        case TypeField::DefaultKind::Float: {
                            const uint64_t bits = body.u64();
                            memcpy(&field.default_float, &bits, sizeof(bits));
                            break;
                        }
                        case TypeField::DefaultKind::String: {
                            const auto value = body.string();
                            field.default_string = arena_string(loader->arena, value);
                            field.default_string_length = value.size();
                            if (!value.empty() && !field.default_string) body.ok = false;
                            break;
                        }
                    }
                }
                uint32_t method_count = body.u32();
                if (!body.count(method_count)) break;
                type->as.structure.method_count = method_count;
                type->as.structure.methods = method_count
                    ? static_cast<TypeStructMethod*>(arena_alloc(
                          loader->arena, sizeof(TypeStructMethod) * method_count))
                    : nullptr;
                if (method_count && !type->as.structure.methods) { body.ok = false; break; }
                for (uint32_t j = 0; j < method_count; ++j) {
                    const auto method_name = body.string();
                    auto& method = type->as.structure.methods[j];
                    method.name = arena_string(loader->arena, method_name);
                    method.name_length = method_name.size();
                    if (!method_name.empty() && !method.name) { body.ok = false; break; }
                    method.function_type = type_ref(types, body.u32(), body);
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
                    method.is_variadic = body.u8();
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
        if (type && type->kind == TypeKind::TYPE_FUNCTION &&
            type->as.function.type_param_variables &&
            !vj::semantic::function_parameter_variables_valid(type->as.function)) return false;
        if (!type || type->kind != TypeKind::TYPE_VAR) continue;
        const auto* origin = type->as.var.origin;
        if (!origin || origin->kind != TypeKind::TYPE_VAR || origin->as.var.origin != origin)
            return false;
    }
    trace_pack_phase("module.semantic-pack.types", phase_started);

    // Reject incomplete named binders before acquiring any unpublished module
    // or heap symbol-table owners. Constructor/anonymous type records retain
    // their separate metadata contract.
    for (size_t index = 0; index < module_index.size(); ++index) {
        if (!selected[index]) continue;
        for (const auto id : module_index[index].named_function_types) {
            const auto* type = types[id - 1];
            if (type && type->kind == TypeKind::TYPE_FUNCTION &&
                !vj::semantic::function_parameter_variables_valid(type->as.function)) return false;
        }
    }

    std::vector<VJModule*> modules;
    std::unordered_map<std::string, uint64_t> authenticated_owner_sizes;
    size_t synthesized_declaration_count = 0;
    double synthesized_declaration_ms = 0.0;
    double source_metadata_ms = 0.0;
    size_t source_metadata_checks = 0;
    VjPackageResolutionSession current_manifest_session;
    auto body_bindings = std::make_shared<vj::semantic::SemanticBodyBindings>();
    body_bindings->types = types;
    body_bindings->module_paths = identity_paths;
    // Only selected modules can publish bodies into this entry's authenticated
    // closure. Resolving body/dependency identities for every indexed module
    // defeated demand-driven hydration and made source-cold admission pay for
    // unrelated package interfaces. The selected closure already contains
    // every transitive body/dependency edge that can be referenced by a
    // published declaration; keep the full index above for authentication and
    // fail-closed selection, but resolve binding paths only for that closure.
    for (std::size_t module_id = 0; module_id < module_index.size(); ++module_id) {
        if (!selected[module_id]) continue;
        const auto& indexed = module_index[module_id];
        for (const auto& declaration : indexed.bodies.declarations) {
            if (body_bindings->module_paths.contains(declaration.module)) continue;
            std::string path;
            if (!resolve_identity(loader, declaration.module, &path)) return false;
            body_bindings->module_paths.emplace(declaration.module, std::move(path));
        }
        for (const auto& dependency : indexed.dependencies) {
            if (dependency.module.starts_with("nominal-owner/")) continue;
            if (body_bindings->module_paths.contains(dependency.module)) continue;
            std::string path;
            if (!resolve_identity(loader, dependency.module, &path)) return false;
            body_bindings->module_paths.emplace(dependency.module, std::move(path));
        }
    }
    auto& body_stores = pack_owner->stores;
    for (std::size_t module_id = 0; module_id < module_index.size(); ++module_id) {
        if (!selected[module_id]) continue;
        for (const auto& declaration : module_index[module_id].bodies.declarations) {
            for (const auto parameter : declaration.parameters) {
                const auto* variable = type_ref(types, parameter.value, in);
                if (!variable || variable->kind != TypeKind::TYPE_VAR || variable->as.var.origin != variable) return false;
            }
            if (declaration.kind != static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION)) continue;
            const auto* signature = type_ref(types, declaration.signature.value, in);
            if (!signature || signature->kind != TypeKind::TYPE_FUNCTION ||
                !vj::semantic::function_parameter_variables_valid(signature->as.function) ||
                signature->as.function.type_param_count != declaration.own_parameter_count) return false;
            const auto outer = declaration.parameters.size() - declaration.own_parameter_count;
            for (std::size_t i = 0; i < declaration.own_parameter_count; ++i)
                if (type_ref(types, declaration.parameters[outer+i].value, in) != signature->as.function.type_param_variables[i]) return false;
        }
    }

    for (size_t module_index_position = 0;
         module_index_position < module_index.size(); ++module_index_position) {
        if (!selected[module_index_position]) continue;
        const clock_t module_decode_start = clock();
        in.at = module_index[module_index_position].record_at;
        const auto identity = in.string(); const auto name = in.string();
        const uint64_t expected_source_hash = in.u64(); const uint64_t expected_source_size = in.u64();
        (void)in.u64(); // Producer mtime is diagnostic, never content authority.
        const auto interface_fingerprint = in.string();
        const auto dependency_interface_fingerprint = in.string();
        const auto source_identity = in.string();
        const auto source_digest = in.string();
        if (source_identity.size() != 64 || source_digest.size() != 64) return false;
        const ManifestWitness expected_manifest{in.string(), in.string()};
        if ((expected_manifest.identity.empty() && !expected_manifest.digest.empty()) ||
            (!expected_manifest.identity.empty() && expected_manifest.digest.size() != 64)) return false;
        const auto indexed_body_size = in.u32();
        if (!in.ok || indexed_body_size > in.size - in.at) return false;
        in.at += indexed_body_size;
        // The authenticated index already bounded and decoded dependency rows.
        in.at = module_index[module_index_position].imports_at;
        std::string resolved = module_index[module_index_position].resolved_path;
        if (!in.ok || identity != module_index[module_index_position].identity ||
            resolved.empty()) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] unresolved identity: %s\n", identity.c_str());
            return false;
        }
        ManifestWitness observed_manifest;
        std::shared_ptr<const VjPackageManifest> retained_manifest;
        if (!current_manifest_witness(loader, identity, resolved.c_str(), current_manifest_session,
                                      observed_manifest, &retained_manifest) || expected_manifest != observed_manifest) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] manifest input mismatch: %s\n", resolved.c_str());
            return false;
        }
        uint64_t source_size = 0;
        const auto metadata_start = std::chrono::steady_clock::now();
        uint64_t source_hash = 0;
        std::string observed_digest;
        // Metadata cannot authorize a checked generation: an edit can preserve
        // both size and mtime. Authenticate the same source bytes against every
        // recorded content identity, including relocated installed providers.
        const auto std_root = std::filesystem::path(resolved).parent_path();
        const bool binary_stdlib = kind == VJSemanticPackKind::INSTALLED_DEPENDENCIES &&
            identity.starts_with("std/") && vj_binary_stdlib(std_root) &&
            std::filesystem::equivalent(pack_path, std_root.parent_path() / "stdlib.vjsi") &&
            std::filesystem::equivalent(aggregate_path, std_root.parent_path() / "stdlib.vjp");
        bool binary_package = false;
        if (retained_manifest && package_root) {
            const auto root = std::filesystem::path(retained_manifest->source_path).parent_path();
            const auto source_status = std::filesystem::symlink_status(resolved);
            std::string declared_interface, declared_program;
            std::error_code file_error;
            binary_package = source_status.type() == std::filesystem::file_type::not_found &&
                root == weak_canonical(package_root) &&
                vj_package_checked_paths(root.string(), *retained_manifest,
                                         declared_interface, declared_program) &&
                std::filesystem::equivalent(pack_path, declared_interface, file_error) &&
                !file_error &&
                std::filesystem::equivalent(aggregate_path, declared_program, file_error) &&
                !file_error;
        }
        const bool source_matches = binary_stdlib || binary_package || (
            file_fingerprint(resolved, &source_hash, &source_size, &observed_digest) &&
            source_size == expected_source_size && source_hash == expected_source_hash &&
            observed_digest == source_digest);
        source_metadata_ms += std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() - metadata_start)
                                  .count();
        ++source_metadata_checks;
        if (!source_matches) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] source mismatch: %s\n", resolved.c_str());
            return false;
        }
        authenticated_owner_sizes.emplace(resolved, expected_source_size);
        VJModule* module = module_create(loader->arena, name.data(), name.size(), resolved.data(), resolved.size()); if (!module) return false;
        pack_owner->modules.push_back(module);
        if (!module->symbol_table) return false;
        module->resolved_path = arena_string(loader->arena, resolved); module->resolved_path_length = resolved.size();
        module->semantic_interface_only = true;
        module->checked_context_identity = arena_string(loader->arena, source_identity);
        module->checked_source_digest = arena_string(loader->arena, source_digest);
        std::string canonical_manifest;
        if (!expected_manifest.identity.empty() &&
            !resolve_identity(loader, expected_manifest.identity, &canonical_manifest)) return false;
        module->checked_manifest_identity = arena_string(loader->arena, canonical_manifest);
        module->checked_manifest_digest = arena_string(loader->arena, expected_manifest.digest);
        if (!module->checked_context_identity || !module->checked_source_digest ||
            !module->checked_manifest_identity || !module->checked_manifest_digest) return false;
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
            module->semantic_pack_owner_fingerprint = {expected_aggregate_hash, expected_aggregate_size};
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
        auto body_store = std::make_unique<vj::semantic::SemanticBodyStore>();
        body_store->catalogue = std::move(module_index[module_index_position].bodies);
        for (const auto& dependency : module_index[module_index_position].dependencies) {
            if (!dependency.module.starts_with("nominal-owner/"))
                body_store->dependencies.push_back(dependency);
        }
        body_store->bindings = body_bindings;
        body_store->manifest = std::move(retained_manifest);
        module->checked_body_store = body_store.get();
        auto* table = symbol_table_create(); if (!table) return false; module->semantic_symbol_table = table;
        const uint32_t symbol_count = in.u32(); if (!in.count(symbol_count)) return false;
        std::vector<ASTDecl*> declarations;
        for (uint32_t j = 0; j < symbol_count; ++j) {
            const auto symbol_name = in.string(); const auto kind = static_cast<SymbolKind>(in.u32()); const uint32_t flags = in.u32(); const VJFunctionEffectMask function_effects = in.u32(); const auto visibility = static_cast<Visibility>(in.u32()); const uint32_t type_id = in.u32(); Type* type = type_ref(types, type_id, in); const auto link_name = in.string(); const uint32_t overload_index = in.u32(); const uint32_t enum_discriminant = in.u32();
            const auto body_symbol_ref = in.u32();
            if (body_symbol_ref == 0 || body_symbol_ref > body_store->catalogue.symbols.size()) return false;
            for (std::size_t k = 0; k < 32; ++k) (void)in.u8();
            const auto& body_symbol = body_store->catalogue.symbols[body_symbol_ref-1];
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
            symbol->location.offset = static_cast<std::uint32_t>(body_symbol.source_offset);
            body_store->symbols.emplace(symbol, vj::semantic::body_image::SymbolRef{body_symbol_ref});
            if (async_result_type && kind == SYMBOL_FUNCTION) {
                ASTDecl* async_decl = synthesize_decl(loader->arena, symbol);
                if (!async_decl || async_decl->type != ASTDeclType::DECL_FUNCTION) return false;
                async_decl->as.func.is_async_wrapper = true;
                async_decl->as.func.was_async = true;
                async_decl->as.func.async_result_type_expr = async_result_type;
                symbol->declaration = async_decl;
                declarations.push_back(async_decl);
            }
            // Private declarations need the same retained identity metadata as
            // exported declarations. This creates no execution body or initializer.
            const bool has_declaration_metadata=kind==SYMBOL_FUNCTION || kind==SYMBOL_VARIABLE ||
                kind==SYMBOL_CONSTANT || kind==SYMBOL_STRUCT || kind==SYMBOL_INTERFACE ||
                kind==SYMBOL_TYPE_ALIAS || kind==SYMBOL_TYPE;
            ASTDecl* decl = kind == SYMBOL_ENUM ||
                (has_declaration_metadata &&
                 !body_symbol.declaration.empty() && !symbol->declaration)
                ? synthesize_decl(loader->arena, symbol) : nullptr;
            if (has_declaration_metadata &&
                !body_symbol.declaration.empty() &&
                !symbol->declaration && !decl) return false;
            if (kind == SYMBOL_ENUM && !read_enum_decl(in, loader->arena, decl)) return false;
            if (decl) {
                symbol->declaration = decl;
                if (decl->type == ASTDeclType::DECL_VARIABLE) decl->as.var.checked_binding = symbol;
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
        // Packed applied nominal types retain their canonical owner path and
        // source offset, but the serialized Type graph intentionally carries
        // no borrowed AST pointer. Rebind every matching type node, not only
        // the exported symbol's generic root, to the declaration admitted for
        // this module. Otherwise an applied enum returned from a packed
        // function can enter checked admission as a plain record beside its
        // fully hydrated enum owner.
        using NominalSourceKey = std::pair<std::size_t, std::string>;
        std::map<NominalSourceKey, ASTDecl*> nominal_declarations;
        for (ASTDecl* declaration : declarations) {
            if (!declaration) continue;
            const char* name = nullptr;
            std::size_t name_length = 0;
            if (declaration->type == ASTDeclType::DECL_STRUCT) {
                name = declaration->as.struct_decl.name;
                name_length = declaration->as.struct_decl.name_length;
            } else if (declaration->type == ASTDeclType::DECL_ENUM) {
                name = declaration->as.enum_decl.name;
                name_length = declaration->as.enum_decl.name_length;
            } else {
                continue;
            }
            if (!name || !name_length) return false;
            const auto [owner, inserted] = nominal_declarations.emplace(
                NominalSourceKey{declaration->location.offset,
                                 std::string(name, name_length)}, declaration);
            if (!inserted && owner->second != declaration) return false;
        }
        for (Type* type : types) {
            if (!type || type->kind != TypeKind::TYPE_STRUCT) continue;
            auto& record = type->as.structure;
            if (!record.defining_module_path || !module->resolved_path ||
                std::strcmp(record.defining_module_path, module->resolved_path) != 0 ||
                !record.has_declaration_offset || !record.name) continue;
            const auto found = nominal_declarations.find(
                NominalSourceKey{record.declaration_offset,
                                 std::string(record.name, record.name_length)});
            if (found == nominal_declarations.end()) continue;
            ASTDecl* const owner = found->second;
            if (record.definition_declaration) {
                const ASTDecl* const previous = record.definition_declaration;
                const char* previous_name = previous->type == ASTDeclType::DECL_STRUCT
                    ? previous->as.struct_decl.name
                    : previous->type == ASTDeclType::DECL_ENUM
                        ? previous->as.enum_decl.name : nullptr;
                const std::size_t previous_name_length = previous->type == ASTDeclType::DECL_STRUCT
                    ? previous->as.struct_decl.name_length
                    : previous->type == ASTDeclType::DECL_ENUM
                        ? previous->as.enum_decl.name_length : 0;
                if (previous->location.offset != owner->location.offset ||
                    previous->type != owner->type || !previous_name ||
                    previous_name_length != record.name_length ||
                    std::memcmp(previous_name, record.name, record.name_length) != 0) return false;
            }
            record.definition_declaration = owner;
            record.enum_declaration = owner->type == ASTDeclType::DECL_ENUM
                ? &owner->as.enum_decl : nullptr;
        }

        ast->decl_count = declarations.size(); ast->declarations = declarations.empty() ? nullptr : static_cast<ASTDecl**>(arena_alloc(loader->arena, sizeof(ASTDecl*) * declarations.size()));
        if (!declarations.empty()) memcpy(ast->declarations, declarations.data(), sizeof(ASTDecl*) * declarations.size());
        for (const auto& [symbol, reference] : body_store->symbols) {
            if (!symbol->declaration) continue;
            const auto declared = body_store->catalogue.symbols[reference.value-1].declaration;
            if (declared.empty()) continue;
            const auto& row = body_store->catalogue.declarations[declared.value-1];
            if (row.source_offset > UINT32_MAX || row.kind!=static_cast<std::uint32_t>(symbol->declaration->type)) return false;
            symbol->declaration->location.offset = static_cast<std::uint32_t>(row.source_offset);
            const auto [previous, inserted] = body_store->declarations.emplace(symbol->declaration, declared);
            if (!inserted && previous->second != declared) return false;
            // Private nominal metadata has the same ownership requirement as
            // public metadata; attach the exact admitted declaration once.
            if (symbol->type && symbol->type->kind==TypeKind::TYPE_STRUCT &&
                (symbol->declaration->type==ASTDeclType::DECL_STRUCT || symbol->declaration->type==ASTDeclType::DECL_ENUM) &&
                !vj::semantic::type_struct_set_definition_declaration(symbol->type, symbol->declaration)) return false;
        }
        for (const auto& [symbol, reference] : body_store->symbols) {
            (void)reference;
            std::string enum_error;
            if (!bind_checked_enum_symbol(*const_cast<Symbol*>(symbol), enum_error)) return false;
        }
        body_stores.push_back(std::move(body_store));
        module->status = MODULE_STATUS_LOADED; module->compile_phase = MODULE_COMPILE_PHASE_FINALIZED; modules.push_back(module);
        if (profile_detail) {
            fprintf(stderr, "[semantic-pack] module=%s symbols=%zu decode_ms=%.3f\n",
                    module->resolved_path ? module->resolved_path : "(null)",
                    module->symbol_count,
                    static_cast<double>(clock() - module_decode_start) * 1000.0 /
                        static_cast<double>(CLOCKS_PER_SEC));
        }
    }
    trace_pack_phase("module.semantic-pack.modules", phase_started);
    // Re-exported nominal types keep their canonical type graph entry in the
    // forwarding module, but their declaration is owned by the origin module.
    // The serialized export table records that origin path; reconnect the
    // declaration after every module has been decoded so module order cannot
    // make a forwarder lose its type identity.
    // Build the authenticated path index once. The previous nested scan made
    // re-export repair O(M²) in the number of hydrated modules even though
    // each origin lookup is an exact canonical-path lookup. Preserve the
    // first module for duplicate paths, matching the old scan's semantics.
    std::unordered_map<std::string_view, VJModule*> modules_by_path;
    modules_by_path.reserve(modules.size());
    for (VJModule* module : modules) {
        if (!module || !module->resolved_path) continue;
        modules_by_path.emplace(std::string_view(module->resolved_path), module);
    }
    for (VJModule* module : modules) {
        if (!module || !module->semantic_symbol_table || !module->symbols) continue;
        auto* table = static_cast<SymbolTable*>(module->semantic_symbol_table);
        for (size_t index = 0; index < module->symbol_count; ++index) {
            VJModuleSymbol& exported = module->symbols[index];
            if (!exported.is_type || exported.declaration ||
                !exported.origin_module_path || exported.origin_module_path[0] == '\0') {
                continue;
            }
            const auto origin = modules_by_path.find(exported.origin_module_path);
            VJModule* origin_module = origin == modules_by_path.end() ? nullptr : origin->second;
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
                    "selection_direct_hits=%zu modules=%zu selection_discovery_hits=%zu\n",
                type_count, materialized_type_count, type_references.size(),
                    synthesized_declaration_count, synthesized_declaration_ms,
                source_metadata_checks, source_metadata_ms, selection_resolution_count,
                selection_resolution_ms, selection_direct_hits, modules.size(), selection_discovery_hits);
    }
    if (!in.ok) {
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] malformed selected module payload at %zu/%zu\n", in.at, in.size);
        return false;
    }
    const clock_t publish_start = clock();
    // Validate all collisions before publishing any module from this pack.
    const auto equal_text = [](const char* a, const char* b) {
        return a && b && std::strcmp(a, b) == 0;
    };
    std::unordered_map<std::string, uint64_t> witnessed_owner_sizes;
    for (const VJModule* module : modules) {
        const VJModule* prior = module_cache_get(loader->cache, module->resolved_path);
        if (!prior) continue;
        if (!module_is_authenticated_executable_owner(prior) ||
            !equal_text(prior->checked_context_identity, module->checked_context_identity) ||
            !equal_text(prior->checked_source_digest, module->checked_source_digest) ||
            !equal_text(prior->checked_manifest_identity, module->checked_manifest_identity) ||
            !equal_text(prior->checked_manifest_digest, module->checked_manifest_digest) ||
            !equal_text(prior->interface_fingerprint, module->interface_fingerprint) ||
            !equal_text(prior->dependency_interface_fingerprint, module->dependency_interface_fingerprint) ||
            !prior->checked_body_store || !module->checked_body_store ||
            !vj::semantic::semantic_dependency_tables_equal(*prior->checked_body_store, *module->checked_body_store)) return false;
    }
    // Resolve function exports only after every canonical module collision
    // has passed. A facade borrows its defining Symbol; it owns no duplicate
    // function or synthesized signature. Reuse an existing identical owner.
    std::unordered_map<std::string,VJModule*> canonical_modules;
    for (VJModule* module:modules) {
        auto* prior=module_cache_get(loader->cache,module->resolved_path);
        canonical_modules.emplace(module->resolved_path,prior?prior:module);
    }
    for (std::size_t module_id = 0; module_id < module_index.size(); ++module_id) {
        if (!selected[module_id]) continue;
        for (const auto& dependency : module_index[module_id].dependencies) {
            constexpr std::string_view prefix = "nominal-owner/";
            if (!dependency.module.starts_with(prefix)) continue;
            std::string path;
            if (!resolve_identity(loader, dependency.module.substr(prefix.size()), &path) ||
                canonical_modules.contains(path)) return false;
            VJModule* owner = module_cache_get(loader->cache, path.c_str());
            if (!owner || owner->compile_phase == MODULE_COMPILE_PHASE_PARSED) {
                struct RestoreParseMode {
                    VJModuleLoader* loader;
                    bool previous;
                    ~RestoreParseMode() { loader->parse_only = previous; }
                } restore{owning_loader, owning_loader->parse_only};
                owning_loader->parse_only = false;
                owner = module_loader_load_resolved(owning_loader, path.c_str());
            }
            if (!owner || !owner->resolved_path || path != owner->resolved_path ||
                (!module_is_authenticated_executable_owner(owner) &&
                 !module_is_body_complete_owner(owner))) return false;
            const std::string digest = owner->checked_source_digest
                ? owner->checked_source_digest
                : owner->source ? source_sha256(std::string_view(owner->source, owner->source_length))
                                : std::string();
            if (digest != dependency.generation) return false;
            uint64_t owner_size = 0, owner_time = 0;
            if (!file_metadata(path.c_str(), &owner_size, &owner_time) &&
                !module_is_authenticated_executable_owner(owner)) return false;
            const auto [found, inserted] = witnessed_owner_sizes.emplace(path, owner_size);
            if (!inserted && found->second != owner_size) return false;
        }
    }
    for (const VJModule* module : modules) {
        const auto* store = module->checked_body_store;
        if (!store || !store->bindings) return false;
        std::unordered_set<std::string_view> dependency_paths;
        for (const auto& dependency : store->dependencies) {
            const auto path = store->bindings->module_paths.find(dependency.module);
            if (path == store->bindings->module_paths.end() ||
                !dependency_paths.emplace(path->second).second) {
                if (debug_enabled()) fprintf(stderr, "[semantic-pack] dependency path rejected\n");
                return false;
            }
            const auto staged = canonical_modules.find(path->second);
            VJModule* owner = staged == canonical_modules.end()
                ? module_cache_get(loader->cache, path->second.c_str()) : staged->second;
            if (staged == canonical_modules.end() && (!owner || owner->compile_phase == MODULE_COMPILE_PHASE_PARSED)) {
                struct RestoreParseMode { VJModuleLoader* loader; bool previous; ~RestoreParseMode() { loader->parse_only = previous; } } restore{owning_loader, owning_loader->parse_only};
                owning_loader->parse_only = false;
                owner = module_loader_load_resolved(owning_loader, path->second.c_str());
            }
            std::string generation, error;
            if (!owner || !owner->resolved_path || path->second != owner->resolved_path ||
                (!module_is_authenticated_executable_owner(owner) && !module_is_body_complete_owner(owner)) ||
                !module_loader_checked_context_identity(loader, owner, generation, error) ||
                generation != dependency.generation) {
                if (debug_enabled()) fprintf(stderr,
                    "[semantic-pack] dependency owner rejected: %s owner=%p phase=%u authenticated=%d body=%d expected=%s observed=%s error=%s\n",
                    path->second.c_str(), static_cast<void*>(owner),
                    owner ? static_cast<unsigned>(owner->compile_phase) : 0,
                    owner && module_is_authenticated_executable_owner(owner),
                    owner && module_is_body_complete_owner(owner),
                    dependency.generation.c_str(), generation.c_str(), error.c_str());
                return false;
            }
            uint64_t owner_size = 0, owner_time = 0;
            if (staged == canonical_modules.end() &&
                !file_metadata(owner->resolved_path, &owner_size, &owner_time) &&
                !module_is_authenticated_executable_owner(owner)) return false;
            if (staged == canonical_modules.end())
                witnessed_owner_sizes.emplace(path->second, owner_size);
        }
    }
    for (const Type* type : types) {
        if (!type || type->kind != TypeKind::TYPE_STRUCT ||
            !type->as.structure.defining_module_path) continue;
        const auto packed = authenticated_owner_sizes.find(type->as.structure.defining_module_path);
        const auto witnessed = witnessed_owner_sizes.find(type->as.structure.defining_module_path);
        const bool external = packed == authenticated_owner_sizes.end();
        const uint64_t source_size = external
            ? (witnessed == witnessed_owner_sizes.end() ? 0 : witnessed->second)
            : packed->second;
        if ((!external || witnessed != witnessed_owner_sizes.end()) &&
            type->as.structure.has_declaration_offset &&
            (source_size == 0 || type->as.structure.declaration_offset < source_size)) continue;
        if (debug_enabled()) fprintf(stderr, "[semantic-pack] nominal owner rejected: %s offset=%zu size=%zu\n",
            type->as.structure.defining_module_path,
            static_cast<std::size_t>(type->as.structure.declaration_offset),
            static_cast<std::size_t>(source_size));
        return false;
    }
    for (VJModule* module:modules) for (size_t i=0;i<module->symbol_count;++i) {
        auto& exported=module->symbols[i];
        if (!exported.is_function) continue;
        if (!exported.origin_module_path || !exported.link_name || !exported.link_name_length) return false;
        const auto found=canonical_modules.find(exported.origin_module_path);
        if (found==canonical_modules.end() || !found->second->semantic_symbol_table) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] function origin rejected: %s\n",
                exported.origin_module_path);
            return false;
        }
        const std::string name(exported.link_name,exported.link_name_length);
        const auto* binding=symbol_table_lookup(
            static_cast<SymbolTable*>(found->second->semantic_symbol_table),name.c_str());
        if (!binding || binding->kind!=SYMBOL_FUNCTION || !binding->type ||
            !type_is_function(binding->type) || !binding->declaration) {
            if (debug_enabled()) fprintf(stderr, "[semantic-pack] function binding rejected: %s in %s\n",
                name.c_str(), exported.origin_module_path);
            return false;
        }
        exported.checked_binding=binding;
        exported.declaration=binding->declaration;
    }
    if (!module_loader_publish_semantic_pack(owning_loader, std::move(pack_owner))) return false;
    if (profile_detail) {
        fprintf(stderr, "[semantic-pack] publish_ms=%.3f modules=%zu\n",
                static_cast<double>(clock() - publish_start) * 1000.0 /
                    static_cast<double>(CLOCKS_PER_SEC), modules.size());
    }
    trace_pack_phase("module.semantic-pack.publish", phase_started);
    if (outcome) *outcome = VJSemanticPackLoadOutcome::LOADED;
    return true;
}

bool module_semantic_pack_load(VJModuleLoader* loader, TypeContext* type_ctx,
                               const char* pack_path,
                               const char* expected_compile_input_fingerprint) {
    return module_semantic_pack_load_for_entry(
        loader, type_ctx, pack_path, expected_compile_input_fingerprint, nullptr, nullptr);
}
