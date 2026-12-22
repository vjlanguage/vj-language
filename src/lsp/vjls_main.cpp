/**
 * VJ native language server (Phase A).
 *
 * The server deliberately keeps the first implementation small and explicit:
 * full-document snapshots are parsed through the production LL(*) bridge and
 * diagnostics are published over standard LSP/JSON-RPC stdio framing.
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/ast.hpp"
#include "vj/formatter.hpp"
#include "vj/ast_visitor.hpp"
using enum ASTVisitorResult;
using enum ASTVisitorOrder;
#include "vj/language_tooling_version.hpp"
#include "vj/module.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/semantic_analyzer.hpp"

using enum ASTPatternKind;
using enum ASTTypeExprKind;
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;
#include "vj/workflow_compiler.hpp"

#include "yyjson.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t kMaxHeaderBytes = 64 * 1024;
constexpr std::size_t kMaxMessageBytes = 8 * 1024 * 1024;
constexpr std::size_t kMaxDocumentBytes = 16 * 1024 * 1024;
constexpr std::size_t kMaxWorkspaceBytes = 256 * 1024 * 1024;
constexpr std::size_t kMaxWorkspaceDocuments = 4096;
constexpr const char* kServerVersion = VJ_VERSION_STRING;
constexpr const char* kGrammarVersion = VJ_LSP_GRAMMAR_VERSION;
constexpr const char* kParserVersion = VJ_PARSER_VERSION_STRING;
constexpr const char* kTargetPlatform = VJ_TOOLING_TARGET_PLATFORM;
constexpr const char* kBuildRevision = VJ_BUILD_REVISION;

std::string server_identity_json() {
    return "\"serverSchemaVersion\":" +
           std::to_string(VJ_LSP_SERVER_SCHEMA_VERSION) +
           ",\"languageVersion\":\"" + std::string(VJ_VERSION_STRING) +
           "\",\"parserVersion\":\"" + std::string(kParserVersion) +
           "\",\"grammarVersion\":\"" + std::string(kGrammarVersion) +
           "\",\"astSchemaVersion\":" + std::to_string(VJ_AST_SCHEMA_VERSION) +
           ",\"semanticIndexVersion\":" +
           std::to_string(VJ_SEMANTIC_INDEX_VERSION) +
           ",\"workflowIrVersion\":" +
           std::to_string(VJ_WORKFLOW_IR_ABI_VERSION) +
           ",\"targetPlatform\":\"" + std::string(kTargetPlatform) +
           "\",\"buildRevision\":\"" + std::string(kBuildRevision) + "\"";
}

struct RequestId {
    std::string raw = "null";
    bool present = false;
};

struct DocumentSymbol {
    std::string name;
    int kind = 13;  // LSP SymbolKind::Variable
    Location start{};
    Location end{};
    std::vector<DocumentSymbol> children;
};

struct SymbolOccurrence {
    std::string name;
    Location location{};
    std::string symbol_id;
};

struct InlayHint {
    std::string name;
    Location location{};
    std::string label;
};

struct IndexedBinding {
    std::string name;
    std::string symbol_id;
    Location location{};
    std::string type_name;
};

struct FunctionBinding {
    std::string symbol_id;
    std::size_t min_arity = 0;
    std::size_t max_arity = 0;
    std::vector<std::string> parameter_types;
    std::vector<std::string> parameter_names;
    std::vector<std::string> generic_parameters;
    std::vector<std::string> generic_parameter_labels;
    std::vector<std::string> owner_generic_parameters;
    std::string return_type;
};

struct ImportBinding {
    std::string local_name;
    std::string imported_name;
    std::string target_uri;
    Location location{};
    bool is_reexport = false;
};

struct FunctionSignature {
    std::string name;
    std::string symbol_id;
    std::vector<std::string> parameters;
    std::vector<std::string> parameter_types;
    std::vector<std::string> generic_parameters;
    std::vector<std::string> generic_parameter_labels;
    std::string return_type;
    std::size_t min_arity = 0;
    std::size_t max_arity = 0;
    Location location{};
};

struct CallBinding {
    std::string caller_symbol_id;
    std::string callee_symbol_id;
    std::string callee_name;
    std::size_t argument_count = 0;
    std::vector<std::string> argument_types;
    std::vector<std::string> explicit_type_arguments;
    std::string receiver_type;
    bool ambiguous = false;
    Location location{};
    bool receiver_is_call = false;
};

struct ImplementationBinding {
    std::string type_name;
    std::string interface_name;
    std::string method_name;
    Location location{};
};

struct Document {
    std::string text;
    std::int64_t version = 0;
    std::uint64_t generation = 0;
    bool open = false;
    bool from_disk = false;
    std::vector<DocumentSymbol> symbols;
    std::vector<IndexedBinding> bindings;
    std::vector<SymbolOccurrence> references;
    std::vector<InlayHint> inlay_hints;
    std::vector<ImportBinding> imports;
    std::vector<FunctionSignature> signatures;
    std::vector<CallBinding> calls;
    std::map<std::string, std::map<std::string, std::vector<FunctionBinding>>> type_functions;
    std::map<std::string, std::map<std::string, std::string>> type_member_types;
    std::map<std::string, std::vector<std::string>> type_generic_parameters;
    std::map<std::string, std::vector<std::string>> interface_bases;
    std::set<std::string> ambiguous_type_functions;
    std::vector<ImplementationBinding> implementations;
    bool has_rejected_import = false;
    Location rejected_import_location{};
    bool has_resource_rejection = false;
    Location resource_rejection_location{};
    bool indexed = false;
};

struct IdentityScope {
    std::string path;
    std::map<std::string, std::string> bindings;
    std::map<std::string, std::string> types;
    // Path keys such as `box.value` for `if box.value != null` narrowing.
    std::map<std::string, std::string> path_types;
    std::map<std::string, std::vector<FunctionBinding>> functions;
    std::map<std::string, std::vector<std::string>> generic_constraints;
};

struct IdentityContext {
    std::string uri;
    std::string text;
    std::vector<IdentityScope> scopes;
    std::vector<IndexedBinding> bindings;
    std::vector<SymbolOccurrence> references;
    std::vector<InlayHint> inlay_hints;
    std::vector<CallBinding> calls;
    std::map<std::string, std::map<std::string, std::vector<FunctionBinding>>> type_functions;
    std::map<std::string, std::map<std::string, std::string>> type_member_types;
    std::map<std::string, std::vector<std::string>> type_generic_parameters;
    std::map<std::string, std::string> imported_function_return_types;
    std::map<std::string, std::vector<std::string>> interface_bases;
    std::set<std::string> ambiguous_type_functions;
    std::vector<std::string> function_stack;
    // Match subjects currently being indexed (nested match supported).
    // Type-pattern bindings select the matching applied union branch and
    // also shadow an identifier subject in-place for the active arm.
    std::vector<std::string> match_subject_types;
    std::vector<std::string> match_subject_names;
    // Positive `if value != null` / `if box.value != null` narrowing applied when
    // the then-block scope opens. `path` is a dotted expression path.
    struct PendingIfNarrowing {
        std::string path;
        std::string type_name;
        ASTStmt* then_branch = nullptr;
    };
    std::vector<PendingIfNarrowing> pending_if_narrowings;
    std::size_t next_scope_id = 1;
};

Location find_scope_member_location(const std::string& text, std::string_view name,
                                    Location fallback);
Location find_object_member_location(const std::string& text, std::string_view name,
                                     Location fallback);

std::string source_name(const char* name, std::size_t length) {
    return name && length ? std::string(name, length) : std::string();
}

std::string declaration_name(const ASTDecl* declaration) {
    if (!declaration) return {};
    switch (declaration->type) {
        case DECL_VARIABLE:
            return source_name(declaration->as.var.name, declaration->as.var.name_length);
        case DECL_FUNCTION:
            return source_name(declaration->as.func.name, declaration->as.func.name_length);
        case DECL_STRUCT:
            return source_name(declaration->as.struct_decl.name,
                               declaration->as.struct_decl.name_length);
        case DECL_ENUM:
            return source_name(declaration->as.enum_decl.name, declaration->as.enum_decl.name_length);
        case DECL_INTERFACE:
            return source_name(declaration->as.interface_decl.name,
                               declaration->as.interface_decl.name_length);
        case DECL_IMPL:
            return source_name(declaration->as.impl.type_name, declaration->as.impl.type_name_length);
        case DECL_MACRO:
            return source_name(declaration->as.macro.name, declaration->as.macro.name_length);
        case DECL_MODULE:
            return source_name(declaration->as.module.name, declaration->as.module.name_length);
        case DECL_TYPE_ALIAS:
            return source_name(declaration->as.type_alias.name,
                               declaration->as.type_alias.name_length);
        default:
            return {};
    }
}

bool declaration_opens_scope(ASTDeclType type) {
    return type == DECL_FUNCTION || type == DECL_STRUCT || type == DECL_ENUM ||
           type == DECL_INTERFACE || type == DECL_IMPL || type == DECL_MODULE ||
           type == DECL_MACRO;
}

std::string identity_lookup(const IdentityContext& context, std::string_view name) {
    for (auto it = context.scopes.rbegin(); it != context.scopes.rend(); ++it) {
        const auto binding = it->bindings.find(std::string(name));
        if (binding != it->bindings.end()) return binding->second;
    }
    return {};
}

std::string identity_current_function(const IdentityContext& context) {
    return context.function_stack.empty() ? std::string() : context.function_stack.back();
}

std::string call_callee_name(const ASTExpr* expression, std::size_t depth = 0) {
    if (!expression || depth > 32) return {};
    switch (expression->type) {
        case EXPR_IDENTIFIER:
            return source_name(expression->as.identifier.name, expression->as.identifier.length);
        case EXPR_MEMBER: {
            const std::string object = call_callee_name(expression->as.member.object, depth + 1);
            const std::string member = source_name(expression->as.member.member,
                                                   expression->as.member.member_length);
            return object.empty() ? member : object + "." + member;
        }
        case EXPR_SCOPE_ACCESS: {
            const std::string object = call_callee_name(expression->as.scope.object, depth + 1);
            const std::string member = source_name(expression->as.scope.name,
                                                   expression->as.scope.name_length);
            return object.empty() ? member : object + "::" + member;
        }
        default:
            return {};
    }
}

void identity_push_scope(IdentityContext& context) {
    const std::string path = context.scopes.empty()
                                 ? "0"
                                 : context.scopes.back().path + "." +
                                       std::to_string(context.next_scope_id++);
    context.scopes.push_back({path, {}, {}, {}});
}

void identity_pop_scope(IdentityContext& context) {
    if (context.scopes.size() > 1) context.scopes.pop_back();
}

std::string identity_add_binding(IdentityContext& context, std::string name, Location location) {
    if (name.empty() || context.scopes.empty()) return {};
    IdentityScope& scope = context.scopes.back();
    std::string symbol_id = context.uri + "#scope=" + scope.path + ":" + name;
    if (scope.bindings.contains(name)) {
        symbol_id += "#" + std::to_string(context.bindings.size());
    }
    scope.bindings[name] = symbol_id;
    context.bindings.push_back({std::move(name), symbol_id, location});
    return symbol_id;
}

std::string inferred_type_name(const ASTExpr* expression) {
    if (expression) {
        switch (expression->type) {
            case EXPR_INTEGER: return "int";
            case EXPR_FLOAT: return "float";
            case EXPR_STRING: return "string";
            case EXPR_BOOL: return "bool";
            case EXPR_NULL: return "null";
            default: break;
        }
    }
    const Type* type = expression && expression->inferred_type
                           ? type_resolve(expression->inferred_type)
                           : nullptr;
    if (!type) return {};
    char buffer[512]{};
    const std::size_t length = type_to_string(type, buffer, sizeof(buffer));
    return length > 0 ? std::string(buffer, length) : std::string();
}

std::string type_expression_name(const ASTTypeExpr* type) {
    if (!type) return {};
    switch (type->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            return source_name(type->as.named.name, type->as.named.length);
        case AST_TYPE_APPLIED: {
            std::string result = type_expression_name(type->as.applied.base);
            if (result.empty()) return {};
            result += '<';
            for (std::size_t i = 0; i < type->as.applied.arg_count; ++i) {
                if (i > 0) result += ", ";
                result += type_expression_name(type->as.applied.type_args[i]);
            }
            result += '>';
            return result;
        }
        case AST_TYPE_ARRAY:
            return "[" + type_expression_name(type->as.array.element_type) + "]";
        case AST_TYPE_NULLABLE:
            return type_expression_name(type->as.nullable.inner) + "?";
        case AST_TYPE_POINTER:
            return "*" + type_expression_name(type->as.pointer.pointee);
        case AST_TYPE_REFERENCE:
            return "&" + type_expression_name(type->as.pointer.pointee);
        case AST_TYPE_UNION: {
            std::string result;
            for (std::size_t i = 0; i < type->as.union_type.member_count; ++i) {
                if (i > 0) result += " | ";
                result += type_expression_name(type->as.union_type.members[i]);
            }
            return result;
        }
        case AST_TYPE_FUNCTION:
            return "function";
        default:
            return {};
    }
}

std::string parameter_type_name(const ASTParam& parameter) {
    if (parameter.type_expr) return type_expression_name(parameter.type_expr);
    return parameter.type_name && parameter.type_name_length
               ? source_name(parameter.type_name, parameter.type_name_length)
               : std::string();
}

std::vector<std::string> generic_parameter_names(const ASTTypeParam* parameters,
                                                 std::size_t count) {
    std::vector<std::string> result;
    result.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        result.push_back(source_name(parameters[i].name, parameters[i].name_length));
    }
    return result;
}

std::vector<std::string> generic_parameter_labels(const ASTTypeParam* parameters,
                                                  std::size_t count) {
    std::vector<std::string> result;
    result.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        std::string label = source_name(parameters[i].name, parameters[i].name_length);
        if (parameters[i].constraint) {
            label += ": ";
            label += type_expression_name(parameters[i].constraint);
        }
        if (parameters[i].default_type) {
            label += " = ";
            label += type_expression_name(parameters[i].default_type);
        }
        result.push_back(std::move(label));
    }
    return result;
}

int type_match_score(std::string_view expected, std::string_view actual) {
    if (expected.empty() || actual.empty()) return 0;
    if (expected == actual) return 3;
    if (expected == "any" || expected == "object") return 1;
    if (expected.size() == 1 && std::isupper(static_cast<unsigned char>(expected.front()))) {
        return 1;
    }
    return 0;
}

std::string type_owner_name(std::string_view type_name) {
    const std::size_t applied = type_name.find('<');
    if (applied == std::string_view::npos) return std::string(type_name);
    return std::string(type_name.substr(0, applied));
}

std::vector<std::string> type_application_arguments(std::string_view type_name) {
    const std::size_t open = type_name.find('<');
    if (open == std::string_view::npos || type_name.empty() || type_name.back() != '>') return {};
    std::vector<std::string> result;
    std::size_t start = open + 1;
    std::size_t depth = 0;
    for (std::size_t i = start; i < type_name.size() - 1; ++i) {
        if (type_name[i] == '<') ++depth;
        if (type_name[i] == '>') --depth;
        if (type_name[i] != ',' || depth != 0) continue;
        std::string value(type_name.substr(start, i - start));
        const auto first = value.find_first_not_of(" \t\n\r");
        const auto last = value.find_last_not_of(" \t\n\r");
        result.push_back(first == std::string::npos ? std::string()
                                                     : value.substr(first, last - first + 1));
        start = i + 1;
    }
    std::string value(type_name.substr(start, type_name.size() - 1 - start));
    const auto first = value.find_first_not_of(" \t\n\r");
    const auto last = value.find_last_not_of(" \t\n\r");
    if (first != std::string::npos) value = value.substr(first, last - first + 1);
    if (!value.empty()) result.push_back(std::move(value));
    return result;
}

std::vector<std::string> split_top_level_union(std::string_view type_name) {
    std::vector<std::string> result;
    std::size_t start = 0;
    std::size_t angle_depth = 0;
    std::size_t bracket_depth = 0;
    std::size_t paren_depth = 0;
    for (std::size_t index = 0; index < type_name.size(); ++index) {
        switch (type_name[index]) {
            case '<': ++angle_depth; break;
            case '>': if (angle_depth > 0) --angle_depth; break;
            case '[': ++bracket_depth; break;
            case ']': if (bracket_depth > 0) --bracket_depth; break;
            case '(': ++paren_depth; break;
            case ')': if (paren_depth > 0) --paren_depth; break;
            case '|':
                if (angle_depth == 0 && bracket_depth == 0 && paren_depth == 0) {
                    std::string part(type_name.substr(start, index - start));
                    const auto first = part.find_first_not_of(" \t\n\r");
                    const auto last = part.find_last_not_of(" \t\n\r");
                    if (first != std::string::npos) {
                        result.push_back(part.substr(first, last - first + 1));
                    }
                    start = index + 1;
                }
                break;
            default: break;
        }
    }
    std::string last(type_name.substr(start));
    const auto first = last.find_first_not_of(" \t\n\r");
    const auto end = last.find_last_not_of(" \t\n\r");
    if (first != std::string::npos) last = last.substr(first, end - first + 1);
    if (!last.empty()) result.push_back(std::move(last));
    return result.size() > 1 ? result : std::vector<std::string>{};
}

// Select the applied union/subject branch whose owner matches a type-pattern name.
// Mirrors type_checker narrow_match_pattern_bindings for TYPE_UNION subjects.
std::string matching_applied_union_branch(std::string_view subject_type,
                                          std::string_view pattern_name) {
    if (pattern_name.empty()) return {};
    if (subject_type.empty()) return std::string(pattern_name);
    std::vector<std::string> branches = split_top_level_union(subject_type);
    if (branches.empty()) branches.emplace_back(subject_type);
    for (const std::string& branch : branches) {
        if (type_owner_name(branch) == pattern_name) {
            return branch;
        }
    }
    return std::string(pattern_name);
}

std::string substitute_type_parameters(
    std::string_view type_name, const std::map<std::string, std::string>& substitutions) {
    std::string result;
    result.reserve(type_name.size());
    for (std::size_t index = 0; index < type_name.size();) {
        const unsigned char current = static_cast<unsigned char>(type_name[index]);
        if (std::isalpha(current) || current == '_') {
            const std::size_t start = index++;
            while (index < type_name.size()) {
                const unsigned char next = static_cast<unsigned char>(type_name[index]);
                if (!std::isalnum(next) && next != '_') break;
                ++index;
            }
            const std::string name(type_name.substr(start, index - start));
            const auto replacement = substitutions.find(name);
            result += replacement == substitutions.end() ? name : replacement->second;
            continue;
        }
        result.push_back(type_name[index++]);
    }
    return result;
}

std::string type_expression_owner_name(const ASTTypeExpr* type) {
    while (type && type->kind == AST_TYPE_APPLIED) type = type->as.applied.base;
    if (!type || (type->kind != AST_TYPE_NAMED && type->kind != AST_TYPE_PRIMITIVE)) {
        return {};
    }
    return source_name(type->as.named.name, type->as.named.length);
}

void append_type_expression_owners(const ASTTypeExpr* type,
                                   std::vector<std::string>& owners) {
    if (!type) return;
    if (type->kind == AST_TYPE_UNION) {
        for (std::size_t i = 0; i < type->as.union_type.member_count; ++i) {
            append_type_expression_owners(type->as.union_type.members[i], owners);
        }
        return;
    }
    const std::string owner = type_expression_owner_name(type);
    if (!owner.empty() && std::find(owners.begin(), owners.end(), owner) == owners.end()) {
        owners.push_back(owner);
    }
}

int generic_type_match_score(const std::string& expected, const std::string& actual,
                             const std::vector<std::string>& generic_parameters,
                             std::map<std::string, std::string>& substitutions) {
    const bool generic = std::find(generic_parameters.begin(), generic_parameters.end(),
                                   expected) != generic_parameters.end();
    if (generic) {
        if (actual.empty()) return 1;
        const auto existing = substitutions.find(expected);
        if (existing != substitutions.end() && existing->second != actual) return -1;
        substitutions[expected] = actual;
        return 3;
    }
    if (expected == actual) return 3;
    if (expected.size() >= 2 && actual.size() >= 2 && expected.front() == '[' &&
        expected.back() == ']' && actual.front() == '[' && actual.back() == ']') {
        const int nested = generic_type_match_score(
            expected.substr(1, expected.size() - 2), actual.substr(1, actual.size() - 2),
            generic_parameters, substitutions);
        return nested < 0 ? -1 : 2 + nested;
    }
    const std::vector<std::string> expected_arguments = type_application_arguments(expected);
    const std::vector<std::string> actual_arguments = type_application_arguments(actual);
    if (!expected_arguments.empty() && !actual_arguments.empty() &&
        type_owner_name(expected) == type_owner_name(actual) &&
        expected_arguments.size() == actual_arguments.size()) {
        int score = 3;
        for (std::size_t index = 0; index < expected_arguments.size(); ++index) {
            const int nested = generic_type_match_score(expected_arguments[index],
                                                        actual_arguments[index],
                                                        generic_parameters, substitutions);
            if (nested < 0) return -1;
            score += nested;
        }
        return score;
    }
    if (expected_arguments.empty() && !actual_arguments.empty() &&
        type_owner_name(expected) == type_owner_name(actual)) {
        return 2;
    }
    return type_match_score(expected, actual);
}

int function_binding_score(const FunctionBinding& binding,
                           const std::vector<std::string>& argument_types,
                           const std::vector<std::string>& explicit_type_arguments = {},
                           std::string_view receiver_type = {}) {
    if (!binding.generic_parameters.empty() &&
        !explicit_type_arguments.empty() &&
        explicit_type_arguments.size() != binding.generic_parameters.size()) {
        return -1;
    }
    if (binding.generic_parameters.empty() && !explicit_type_arguments.empty()) return -1;
    std::map<std::string, std::string> substitutions;
    if (!binding.owner_generic_parameters.empty()) {
        const std::vector<std::string> receiver_arguments =
            type_application_arguments(receiver_type);
        if (receiver_arguments.size() > binding.owner_generic_parameters.size()) return -1;
        for (std::size_t i = 0; i < receiver_arguments.size(); ++i) {
            substitutions[binding.owner_generic_parameters[i]] = receiver_arguments[i];
        }
    }
    for (std::size_t i = 0; i < explicit_type_arguments.size(); ++i) {
        substitutions[binding.generic_parameters[i]] = explicit_type_arguments[i];
    }
    int score = 0;
    const std::size_t count = std::min(binding.parameter_types.size(), argument_types.size());
    for (std::size_t index = 0; index < count; ++index) {
        const int match = generic_type_match_score(binding.parameter_types[index],
                                                   argument_types[index],
                                                   [&]() {
                                                       std::vector<std::string> all =
                                                           binding.owner_generic_parameters;
                                                       all.insert(all.end(),
                                                                  binding.generic_parameters.begin(),
                                                                  binding.generic_parameters.end());
                                                       return all;
                                                   }(),
                                                   substitutions);
        if (match == 0 && !argument_types[index].empty() &&
            !binding.parameter_types[index].empty()) return -1;
        if (match < 0) return -1;
        score += match;
    }
    return score;
}

int function_signature_score(const FunctionSignature& signature,
                             const std::vector<std::string>& argument_types,
                             const std::vector<std::string>& explicit_type_arguments = {}) {
    if (!signature.generic_parameters.empty() &&
        !explicit_type_arguments.empty() &&
        explicit_type_arguments.size() != signature.generic_parameters.size()) {
        return -1;
    }
    if (signature.generic_parameters.empty() && !explicit_type_arguments.empty()) return -1;
    std::map<std::string, std::string> substitutions;
    for (std::size_t i = 0; i < explicit_type_arguments.size(); ++i) {
        substitutions[signature.generic_parameters[i]] = explicit_type_arguments[i];
    }
    int score = 0;
    const std::size_t count = std::min(signature.parameter_types.size(), argument_types.size());
    for (std::size_t index = 0; index < count; ++index) {
        const int match = generic_type_match_score(signature.parameter_types[index],
                                                   argument_types[index],
                                                   signature.generic_parameters, substitutions);
        if (match == 0 && !argument_types[index].empty() &&
            !signature.parameter_types[index].empty()) return -1;
        if (match < 0) return -1;
        score += match;
    }
    return score;
}

std::string identity_add_function_binding(IdentityContext& context, std::string name,
                                          Location location, std::size_t min_arity,
                                          std::size_t max_arity,
                                          std::vector<std::string> parameter_types,
                                          std::vector<std::string> generic_parameters = {},
                                          std::string return_type = {}) {
    if (name.empty() || context.scopes.empty()) return {};
    IdentityScope& scope = context.scopes.back();
    auto& overloads = scope.functions[name];
    const std::string symbol_id = context.uri + "#scope=" + scope.path + ":" + name +
                                  (overloads.empty()
                                       ? std::string()
                                       : "#overload=" + std::to_string(overloads.size()));
    overloads.push_back({symbol_id, min_arity, max_arity, std::move(parameter_types),
                         {}, std::move(generic_parameters), {}, {}, std::move(return_type)});
    if (!scope.bindings.contains(name)) scope.bindings[name] = symbol_id;
    context.bindings.push_back({std::move(name), symbol_id, location});
    return symbol_id;
}

void identity_add_method_binding(IdentityContext& context, std::string owner,
                                 std::string name, std::size_t parameter_count,
                                 const ASTParam* parameters, bool variadic, Location location,
                                 std::vector<std::string> generic_parameters,
                                 std::vector<std::string> owner_generic_parameters = {},
                                 std::string return_type = {},
                                 std::string symbol_owner = {},
                                 std::vector<std::string> generic_parameter_labels = {}) {
    if (owner.empty() || name.empty()) return;
    std::size_t required_count = parameter_count;
    for (std::size_t i = 0; i < parameter_count; ++i) {
        if (parameters[i].default_expr) {
            required_count = i;
            break;
        }
    }
    std::vector<std::string> parameter_types;
    std::vector<std::string> parameter_names;
    parameter_types.reserve(parameter_count);
    parameter_names.reserve(parameter_count);
    for (std::size_t i = 0; i < parameter_count; ++i) {
        parameter_names.push_back(source_name(parameters[i].name, parameters[i].name_length));
        parameter_types.push_back(parameter_type_name(parameters[i]));
    }
    auto& overloads = context.type_functions[owner][name];
    const std::string identity_owner = symbol_owner.empty() ? owner : std::move(symbol_owner);
    const std::string symbol_id = context.uri + "#type=" + identity_owner + ":" + name +
                                  (overloads.empty()
                                       ? std::string()
                                       : "#overload=" + std::to_string(overloads.size()));
    overloads.push_back({symbol_id, required_count,
                         variadic ? std::numeric_limits<std::size_t>::max() : parameter_count,
                         std::move(parameter_types), std::move(parameter_names),
                         std::move(generic_parameters),
                         std::move(generic_parameter_labels),
                         std::move(owner_generic_parameters), std::move(return_type)});
    context.bindings.push_back({name, symbol_id, location});
}

void identity_add_type_function(IdentityContext& context, std::string owner,
                                const ASTFuncDecl& function, Location location,
                                std::vector<std::string> owner_generic_parameters = {},
                                std::string symbol_owner = {}) {
    identity_add_method_binding(
        context, std::move(owner), source_name(function.name, function.name_length),
        function.param_count, function.params, function.is_variadic, location,
        generic_parameter_names(function.type_params, function.type_param_count),
        std::move(owner_generic_parameters),
        function.return_type_expr
            ? type_expression_name(function.return_type_expr)
            : source_name(function.return_type, function.return_type_length),
        std::move(symbol_owner),
        generic_parameter_labels(function.type_params, function.type_param_count));
}

void identity_add_interface_function(IdentityContext& context, std::string owner,
                                     const ASTInterfaceMethod& method,
                                     const ASTInterfaceDecl& interface_decl) {
    identity_add_method_binding(
        context, std::move(owner), source_name(method.name, method.name_length),
        method.param_count, method.params, false, method.location,
        {}, generic_parameter_names(interface_decl.type_params, interface_decl.type_param_count),
        method.return_type ? type_expression_name(method.return_type) : std::string());
}

std::pair<std::string, int> identity_lookup_type_function_scored(
    const IdentityContext& context, std::string_view owner, std::string_view name,
    std::size_t argument_count, const std::vector<std::string>& argument_types,
    const std::vector<std::string>& explicit_type_arguments = {},
    std::string_view receiver_type = {}) {
    const auto owner_it = context.type_functions.find(std::string(owner));
    if (owner_it == context.type_functions.end()) return {{}, -1};
    const auto method_it = owner_it->second.find(std::string(name));
    if (method_it == owner_it->second.end()) return {{}, -1};
    const FunctionBinding* best = nullptr;
    int best_score = -1;
    for (const FunctionBinding& method : method_it->second) {
        if (argument_count < method.min_arity ||
            (method.max_arity != std::numeric_limits<std::size_t>::max() &&
             argument_count > method.max_arity)) {
            continue;
        }
        const int score = function_binding_score(method, argument_types, explicit_type_arguments,
                                                 receiver_type);
        if (score > best_score) {
            best = &method;
            best_score = score;
        }
    }
    return best ? std::pair{best->symbol_id, best_score} : std::pair<std::string, int>{{}, -1};
}

std::string identity_lookup_type_function(
    const IdentityContext& context, std::string_view owner, std::string_view name,
    std::size_t argument_count, const std::vector<std::string>& argument_types,
    const std::vector<std::string>& explicit_type_arguments = {},
    std::string_view receiver_type = {}) {
    return identity_lookup_type_function_scored(
               context, owner, name, argument_count, argument_types,
               explicit_type_arguments, receiver_type)
        .first;
}

std::string identity_lookup_declared_type_function(
    const IdentityContext& context, std::string_view owner, std::string_view name,
    std::size_t argument_count, const std::vector<std::string>& argument_types,
    const std::vector<std::string>& explicit_type_arguments = {},
    std::string_view receiver_type = {}) {
    const auto owner_it = context.type_functions.find(std::string(owner));
    if (owner_it == context.type_functions.end()) return {};
    const auto method_it = owner_it->second.find(std::string(name));
    if (method_it == owner_it->second.end()) return {};
    const std::string marker = "#type=" + std::string(owner) + ":" + std::string(name);
    const FunctionBinding* best = nullptr;
    int best_score = -1;
    for (const FunctionBinding& method : method_it->second) {
        if (method.symbol_id.find(marker) == std::string::npos ||
            argument_count < method.min_arity ||
            (method.max_arity != std::numeric_limits<std::size_t>::max() &&
             argument_count > method.max_arity)) {
            continue;
        }
        const int score = function_binding_score(method, argument_types,
                                                 explicit_type_arguments, receiver_type);
        if (score > best_score) {
            best = &method;
            best_score = score;
        }
    }
    return best ? best->symbol_id : std::string();
}

std::string identity_lookup_function(const IdentityContext& context, std::string_view name,
                                     std::size_t argument_count,
                                     const std::vector<std::string>& argument_types,
                                     const std::vector<std::string>& explicit_type_arguments = {}) {
    for (auto scope = context.scopes.rbegin(); scope != context.scopes.rend(); ++scope) {
        const auto it = scope->functions.find(std::string(name));
        if (it == scope->functions.end()) continue;
        const FunctionBinding* fallback = nullptr;
        const FunctionBinding* best = nullptr;
        int best_score = -1;
        for (const FunctionBinding& overload : it->second) {
            if (!fallback) fallback = &overload;
            if (argument_count >= overload.min_arity &&
                (overload.max_arity == std::numeric_limits<std::size_t>::max() ||
                 argument_count <= overload.max_arity)) {
                const int score = function_binding_score(overload, argument_types,
                                                         explicit_type_arguments);
                if (score > best_score) {
                    best = &overload;
                    best_score = score;
                }
            }
        }
        return best ? best->symbol_id : (fallback ? fallback->symbol_id : std::string());
    }
    return {};
}

void identity_add_typed_binding(IdentityContext& context, std::string name,
                                Location location, std::string type_name) {
    const std::string symbol_id = identity_add_binding(context, name, location);
    if (!symbol_id.empty() && !type_name.empty()) {
        for (IndexedBinding& binding : context.bindings) {
            if (binding.symbol_id == symbol_id) {
                binding.type_name = type_name;
                break;
            }
        }
    }
    if (!name.empty() && !type_name.empty() && !context.scopes.empty()) {
        context.scopes.back().types[name] = std::move(type_name);
    }
}

std::string identity_lookup_type(const IdentityContext& context, std::string_view name) {
    for (auto scope = context.scopes.rbegin(); scope != context.scopes.rend(); ++scope) {
        const auto it = scope->types.find(std::string(name));
        if (it != scope->types.end()) return it->second;
    }
    return {};
}

std::string identity_lookup_path_type(const IdentityContext& context, std::string_view path) {
    if (path.empty()) return {};
    for (auto scope = context.scopes.rbegin(); scope != context.scopes.rend(); ++scope) {
        const auto it = scope->path_types.find(std::string(path));
        if (it != scope->path_types.end()) return it->second;
    }
    return {};
}

std::string identity_expression_path(const ASTExpr* expression) {
    if (!expression) return {};
    if (expression->type == EXPR_IDENTIFIER) {
        return source_name(expression->as.identifier.name, expression->as.identifier.length);
    }
    if (expression->type == EXPR_MEMBER) {
        const std::string object = identity_expression_path(expression->as.member.object);
        const std::string member = source_name(expression->as.member.member,
                                               expression->as.member.member_length);
        if (object.empty() || member.empty()) return {};
        return object + "." + member;
    }
    if (expression->type == EXPR_GROUPING) {
        return identity_expression_path(expression->as.grouping.expr);
    }
    return {};
}

std::string identity_lookup_constrained_owner(const IdentityContext& context,
                                              std::string_view receiver_type,
                                              std::string_view member) {
    for (auto scope = context.scopes.rbegin(); scope != context.scopes.rend(); ++scope) {
        const auto constraints = scope->generic_constraints.find(std::string(receiver_type));
        if (constraints == scope->generic_constraints.end()) continue;
        for (const std::string& owner : constraints->second) {
            const auto owner_it = context.type_functions.find(owner);
            if (owner_it == context.type_functions.end()) continue;
            if (owner_it->second.contains(std::string(member))) return owner;
        }
    }
    return {};
}

std::string identity_lookup_constrained_type_function(
    const IdentityContext& context, std::string_view receiver_type, std::string_view member,
    std::size_t argument_count, const std::vector<std::string>& argument_types,
    const std::vector<std::string>& explicit_type_arguments = {},
    bool* ambiguous_out = nullptr) {
    std::string best_target;
    int best_score = -1;
    bool ambiguous = false;
    for (auto scope = context.scopes.rbegin(); scope != context.scopes.rend(); ++scope) {
        const auto constraints = scope->generic_constraints.find(std::string(receiver_type));
        if (constraints == scope->generic_constraints.end()) continue;
        for (const std::string& owner : constraints->second) {
            const auto candidate = identity_lookup_type_function_scored(
                context, owner, member, argument_count, argument_types, explicit_type_arguments);
            if (candidate.first.empty()) continue;
            if (candidate.second > best_score) {
                best_target = candidate.first;
                best_score = candidate.second;
                ambiguous = false;
            } else if (candidate.second == best_score && candidate.first != best_target) {
                ambiguous = true;
            }
        }
    }
    if (ambiguous_out) *ambiguous_out = ambiguous;
    return ambiguous ? std::string() : best_target;
}

std::string expression_type_name(const IdentityContext& context, const ASTExpr* expression) {
    if (expression && expression->type == EXPR_IDENTIFIER) {
        const std::string name = source_name(expression->as.identifier.name,
                                             expression->as.identifier.length);
        const std::string declared = identity_lookup_type(context, name);
        if (!declared.empty()) return declared;
    }
    return inferred_type_name(expression);
}

std::string identity_expression_type(const IdentityContext& context, const ASTExpr* expression);

std::string identity_receiver_type(const IdentityContext& context, const ASTExpr* expression) {
    if (!expression) return {};
    if (expression->type == EXPR_IDENTIFIER) {
        const std::string name = source_name(expression->as.identifier.name,
                                             expression->as.identifier.length);
        const std::string declared = identity_lookup_type(context, name);
        return declared.empty() ? inferred_type_name(expression) : declared;
    }
    if (expression->type == EXPR_INDEX) {
        const std::string array_type = identity_expression_type(context, expression->as.index.array);
        if (array_type.size() >= 2 && array_type.front() == '[' && array_type.back() == ']') {
            return array_type.substr(1, array_type.size() - 2);
        }
        return inferred_type_name(expression);
    }
    if (expression->type == EXPR_CALL) return identity_expression_type(context, expression);
    if (expression->type != EXPR_MEMBER) return inferred_type_name(expression);

    const std::string narrowed_path =
        identity_lookup_path_type(context, identity_expression_path(expression));
    if (!narrowed_path.empty()) return narrowed_path;

    const std::string parent = identity_receiver_type(context, expression->as.member.object);
    const bool nullable_parent = !parent.empty() && parent.back() == '?';
    const std::string normalized_parent = nullable_parent
                                              ? parent.substr(0, parent.size() - 1)
                                              : parent;
    // Open/dynamic object members are intentionally type-opaque at the
    // language boundary. The compiler may retain an object-literal field's
    // initializer type internally, but editor-facing reads must project
    // `unknown` until the user narrows the value explicitly.
    if (normalized_parent == "object" || normalized_parent == "any" ||
        normalized_parent == "unknown") {
        return nullable_parent ? "unknown?" : "unknown";
    }
    const std::string member = source_name(expression->as.member.member,
                                            expression->as.member.member_length);
    if (member.empty()) return inferred_type_name(expression);
    std::vector<std::string> receiver_branches = split_top_level_union(normalized_parent);
    if (receiver_branches.empty()) receiver_branches.push_back(normalized_parent);
    std::vector<std::string> field_results;
    for (const std::string& branch : receiver_branches) {
        const bool nullable_branch = !branch.empty() && branch.back() == '?';
        const std::string normalized_branch = nullable_branch
                                                  ? branch.substr(0, branch.size() - 1)
                                                  : branch;
        const std::string owner = type_owner_name(normalized_branch);
        if (owner.empty()) continue;
        const auto members = context.type_member_types.find(owner);
        if (members == context.type_member_types.end()) continue;
        const auto field = members->second.find(member);
        if (field == members->second.end()) continue;
        std::map<std::string, std::string> substitutions;
        const auto parameters = context.type_generic_parameters.find(owner);
        const std::vector<std::string> arguments =
            type_application_arguments(normalized_branch);
        if (parameters != context.type_generic_parameters.end()) {
            for (std::size_t index = 0;
                 index < arguments.size() && index < parameters->second.size(); ++index) {
                substitutions[parameters->second[index]] = arguments[index];
            }
        }
        std::string result = substitute_type_parameters(field->second, substitutions);
        if ((nullable_parent || nullable_branch) && (result.empty() || result.back() != '?')) {
            result += '?';
        }
        if (std::find(field_results.begin(), field_results.end(), result) == field_results.end()) {
            field_results.push_back(std::move(result));
        }
    }
    if (!field_results.empty()) {
        std::string result = field_results.front();
        for (std::size_t index = 1; index < field_results.size(); ++index) {
            result += " | " + field_results[index];
        }
        return result;
    }
    return inferred_type_name(expression);
}

std::string identity_return_type(const IdentityContext& context, std::string_view symbol_id) {
    if (symbol_id.empty()) return {};
    for (const IdentityScope& scope : context.scopes) {
        for (const auto& [name, overloads] : scope.functions) {
            for (const FunctionBinding& binding : overloads) {
                if (binding.symbol_id == symbol_id) return binding.return_type;
            }
        }
    }
    for (const auto& [owner, methods] : context.type_functions) {
        for (const auto& [name, overloads] : methods) {
            for (const FunctionBinding& binding : overloads) {
                if (binding.symbol_id == symbol_id) return binding.return_type;
            }
        }
    }
    return {};
}

std::string identity_call_return_type(const IdentityContext& context,
                                      std::string_view symbol_id,
                                      std::string_view receiver_type,
                                      const std::vector<std::string>& explicit_type_arguments) {
    if (symbol_id.empty()) return {};
    std::map<std::string, std::string> substitutions;
    for (const auto& [owner, methods] : context.type_functions) {
        for (const auto& [name, overloads] : methods) {
            for (const FunctionBinding& binding : overloads) {
                if (binding.symbol_id != symbol_id) continue;
                const std::vector<std::string> receiver_arguments =
                    type_application_arguments(receiver_type);
                for (std::size_t index = 0;
                     index < receiver_arguments.size() &&
                     index < binding.owner_generic_parameters.size();
                     ++index) {
                    substitutions[binding.owner_generic_parameters[index]] = receiver_arguments[index];
                }
                for (std::size_t index = 0;
                     index < explicit_type_arguments.size() &&
                     index < binding.generic_parameters.size();
                     ++index) {
                    substitutions[binding.generic_parameters[index]] = explicit_type_arguments[index];
                }
                return substitute_type_parameters(binding.return_type, substitutions);
            }
        }
    }
    return identity_return_type(context, symbol_id);
}

std::string identity_expression_type(const IdentityContext& context, const ASTExpr* expression) {
    if (!expression) return {};
    if (expression->type == EXPR_CAST && expression->as.cast.target_type) {
        const std::string target = type_expression_name(expression->as.cast.target_type);
        if (!target.empty()) {
            return target;
        }
    }
    if (expression->type == EXPR_BINARY &&
        expression->as.binary.op == ast_token_kind(TOKEN_QUESTION_DOT) &&
        expression->as.binary.left && expression->as.binary.right &&
        expression->as.binary.right->type == EXPR_IDENTIFIER) {
        // `receiver?.member` — project through the member path and keep nullability.
        ASTExpr member_expr{};
        member_expr.type = EXPR_MEMBER;
        member_expr.location = expression->location;
        member_expr.as.member.object = expression->as.binary.left;
        member_expr.as.member.member = expression->as.binary.right->as.identifier.name;
        member_expr.as.member.member_length = expression->as.binary.right->as.identifier.length;
        std::string field_type = identity_receiver_type(context, &member_expr);
        if (field_type.empty()) {
            field_type = "unknown";
        }
        if (field_type.back() != '?') {
            field_type += '?';
        }
        return field_type;
    }
    if (expression->type == EXPR_CALL && expression->as.call.callee) {
        const ASTExpr* callee = expression->as.call.callee;
        std::vector<std::string> argument_types;
        argument_types.reserve(expression->as.call.arg_count);
        for (std::size_t i = 0; i < expression->as.call.arg_count; ++i) {
            argument_types.push_back(identity_expression_type(context,
                                                               expression->as.call.arguments[i]));
        }
        std::vector<std::string> explicit_type_arguments;
        explicit_type_arguments.reserve(expression->as.call.type_arg_count);
        for (std::size_t i = 0; i < expression->as.call.type_arg_count; ++i) {
            explicit_type_arguments.push_back(type_expression_name(expression->as.call.type_args[i]));
        }
        std::string target;
        std::string receiver_type;
        if (callee->type == EXPR_IDENTIFIER) {
            const std::string name = source_name(callee->as.identifier.name,
                                                 callee->as.identifier.length);
            target = identity_lookup_function(context, name, expression->as.call.arg_count,
                                              argument_types, explicit_type_arguments);
        } else if (callee->type == EXPR_MEMBER) {
            receiver_type = identity_receiver_type(context, callee->as.member.object);
            const std::string owner = type_owner_name(receiver_type);
            const std::string member = source_name(callee->as.member.member,
                                                   callee->as.member.member_length);
            target = identity_lookup_type_function(context, owner, member,
                                                   expression->as.call.arg_count, argument_types,
                                                   explicit_type_arguments, receiver_type);
        }
        const std::string return_type = identity_call_return_type(
            context, target, receiver_type, explicit_type_arguments);
        if (!return_type.empty()) return return_type;
        if (callee->type == EXPR_IDENTIFIER) {
            const std::string name = source_name(callee->as.identifier.name,
                                                 callee->as.identifier.length);
            const auto imported = context.imported_function_return_types.find(name);
            if (imported != context.imported_function_return_types.end()) {
                return imported->second;
            }
        } else if (callee->type == EXPR_MEMBER && callee->as.member.object &&
                   callee->as.member.object->type == EXPR_IDENTIFIER) {
            const std::string alias = source_name(callee->as.member.object->as.identifier.name,
                                                  callee->as.member.object->as.identifier.length);
            const std::string member = source_name(callee->as.member.member,
                                                   callee->as.member.member_length);
            const auto imported =
                context.imported_function_return_types.find(alias + "." + member);
            if (imported != context.imported_function_return_types.end()) {
                return imported->second;
            }
        }
        // Unresolved calls on dynamic callees/receivers match field projection:
        // unknown. Cover both `receiver.method(...)` and bare `fn(...)` where
        // the callee binding is object/any/unknown.
        if (callee->type == EXPR_MEMBER) {
            std::string dynamic = receiver_type;
            if (!dynamic.empty() && dynamic.back() == '?') dynamic.pop_back();
            if (dynamic == "object" || dynamic == "any" || dynamic == "unknown") {
                return "unknown";
            }
        } else if (callee->type == EXPR_IDENTIFIER) {
            const std::string name = source_name(callee->as.identifier.name,
                                                 callee->as.identifier.length);
            std::string dynamic = identity_lookup_type(context, name);
            if (!dynamic.empty() && dynamic.back() == '?') dynamic.pop_back();
            if (dynamic == "object" || dynamic == "any" || dynamic == "unknown") {
                return "unknown";
            }
        }
    }
    if (expression->type == EXPR_MEMBER || expression->type == EXPR_INDEX) {
        return identity_receiver_type(context, expression);
    }
    if (expression->type == EXPR_IDENTIFIER) {
        const std::string name = source_name(expression->as.identifier.name,
                                             expression->as.identifier.length);
        const std::string declared = identity_lookup_type(context, name);
        if (!declared.empty()) return declared;
    }
    return inferred_type_name(expression);
}

std::string inferred_struct_owner(const ASTExpr* expression) {
    const Type* type = expression ? expression->inferred_type : nullptr;
    if (!type) return {};
    if (type->kind == TYPE_ALIAS && type->as.alias.aliased_type) {
        type = type->as.alias.aliased_type;
    }
    if (type->kind == TYPE_POINTER) type = type->as.pointer.pointee_type;
    if (type->kind == TYPE_REFERENCE) type = type->as.reference.referenced_type;
    if (!type || type->kind != TYPE_STRUCT) return {};
    const char* name = type_struct_name(type);
    return name ? std::string(name) : std::string();
}

std::string inferred_receiver_owner(const ASTExpr* expression) {
    Type* type = expression ? expression->inferred_type : nullptr;
    if (!type) return {};
    type = type_resolve(type);
    if (type && type->kind == TYPE_ALIAS && type->as.alias.aliased_type) {
        type = type_resolve(type->as.alias.aliased_type);
    }
    if (type && type->kind == TYPE_POINTER) type = type_resolve(type->as.pointer.pointee_type);
    if (type && type->kind == TYPE_REFERENCE) {
        type = type_resolve(type->as.reference.referenced_type);
    }
    if (!type) return {};
    if (type->kind == TYPE_STRUCT) {
        const char* name = type_struct_name(type);
        return name ? std::string(name) : std::string();
    }
    if (vj::TypeView(type).kind() == vj::TypeKindEnum::Interface) {
        const auto name = vj::TypeView(type).name();
        return std::string(name);
    }
    return {};
}

void identity_add_type_member(IdentityContext& context, std::string owner,
                              std::string name, Location location,
                              std::string type_name = {}) {
    if (owner.empty() || name.empty()) return;
    context.bindings.push_back({name, context.uri + "#type=" + owner + ":" + name, location});
    if (!type_name.empty()) context.type_member_types[owner][name] = std::move(type_name);
}

ASTVisitorResult identity_visit_expr(ASTExpr* expression, void* raw_context) {
    if (!expression || !raw_context) {
        return AST_VISIT_CONTINUE;
    }
    auto& context = *static_cast<IdentityContext*>(raw_context);
    if (expression->type == EXPR_MATCH) {
        identity_push_scope(context);
        context.match_subject_types.push_back(
            expression_type_name(context, expression->as.match.subject));
        std::string subject_name;
        if (expression->as.match.subject &&
            expression->as.match.subject->type == EXPR_IDENTIFIER) {
            subject_name = source_name(expression->as.match.subject->as.identifier.name,
                                       expression->as.match.subject->as.identifier.length);
        }
        context.match_subject_names.push_back(std::move(subject_name));
        return AST_VISIT_CONTINUE;
    }
    if (expression->type != EXPR_SCOPE_ACCESS && expression->type != EXPR_MEMBER) {
        return AST_VISIT_CONTINUE;
    }
    const bool qualified = expression->type == EXPR_SCOPE_ACCESS;
    ASTExpr* object = qualified ? expression->as.scope.object : expression->as.member.object;
    const std::string owner = call_callee_name(object);
    const std::string name = qualified
                                 ? source_name(expression->as.scope.name,
                                              expression->as.scope.name_length)
                                 : source_name(expression->as.member.member,
                                               expression->as.member.member_length);
    std::string type_owner = qualified ? owner
                                       : type_owner_name(identity_receiver_type(context, object));
    if (!qualified && !type_owner.empty()) {
        const std::string constrained_owner = identity_lookup_constrained_owner(
            context, type_owner, name);
        if (!constrained_owner.empty()) type_owner = constrained_owner;
    }
    if (type_owner.empty() && !qualified) type_owner = inferred_struct_owner(object);
    if ((!owner.empty() || !type_owner.empty()) && !name.empty()) {
        const Location location = qualified
                                      ? find_scope_member_location(context.text, name,
                                                                   expression->location)
                                      : find_object_member_location(context.text, name,
                                                                     expression->location);
        const bool direct_call_receiver = object && object->type == EXPR_CALL;
        if (!type_owner.empty() &&
            (direct_call_receiver ||
             !context.ambiguous_type_functions.contains(type_owner + ":" + name))) {
            context.references.push_back({name, location,
                                          context.uri + "#type=" + type_owner + ":" + name});
        }
    }
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult identity_visit_expr_post(ASTExpr* expression, void* raw_context) {
    if (expression && raw_context && expression->type == EXPR_MATCH) {
        auto& context = *static_cast<IdentityContext*>(raw_context);
        if (!context.match_subject_types.empty()) {
            context.match_subject_types.pop_back();
        }
        if (!context.match_subject_names.empty()) {
            context.match_subject_names.pop_back();
        }
        identity_pop_scope(context);
    }
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult identity_visit_call(ASTExpr* expression, void* raw_context) {
    if (!expression || !raw_context || expression->type != EXPR_CALL) {
        return AST_VISIT_CONTINUE;
    }
    auto& context = *static_cast<IdentityContext*>(raw_context);
    const std::string caller = identity_current_function(context);
    const std::string callee = call_callee_name(expression->as.call.callee);
    if (caller.empty() || callee.empty()) return AST_VISIT_CONTINUE;

    std::string target;
    std::string receiver_type;
    bool ambiguous_target = false;
    std::vector<std::string> argument_types;
    std::vector<std::string> explicit_type_arguments;
    argument_types.reserve(expression->as.call.arg_count);
    for (std::size_t i = 0; i < expression->as.call.arg_count; ++i) {
        argument_types.push_back(expression_type_name(context, expression->as.call.arguments[i]));
    }
    explicit_type_arguments.reserve(expression->as.call.type_arg_count);
    for (std::size_t i = 0; i < expression->as.call.type_arg_count; ++i) {
        explicit_type_arguments.push_back(type_expression_name(expression->as.call.type_args[i]));
    }
    const ASTExpr* callee_expression = expression->as.call.callee;
    const bool member_or_scope_callee =
        callee_expression &&
        (callee_expression->type == EXPR_MEMBER || callee_expression->type == EXPR_SCOPE_ACCESS);
    if (!member_or_scope_callee) {
        target = identity_lookup_function(context, callee, expression->as.call.arg_count,
                                          argument_types, explicit_type_arguments);
        if (target.empty()) target = identity_lookup(context, callee);
    } else if (expression->as.call.callee &&
               expression->as.call.callee->type == EXPR_MEMBER) {
        const ASTExpr* object = expression->as.call.callee->as.member.object;
        const std::string member = source_name(expression->as.call.callee->as.member.member,
                                               expression->as.call.callee->as.member.member_length);
        std::string receiver_owner;
        receiver_owner = identity_receiver_type(context, object);
        if (receiver_owner.empty()) receiver_owner = inferred_receiver_owner(object);
        receiver_type = receiver_owner;
        receiver_owner = type_owner_name(receiver_owner);
        target = identity_lookup_type_function(context, receiver_owner, member,
                                                expression->as.call.arg_count, argument_types,
                                                explicit_type_arguments, receiver_type);
        if (object && object->type == EXPR_CALL) {
            const std::string declared_target = identity_lookup_declared_type_function(
                context, receiver_owner, member, expression->as.call.arg_count,
                argument_types, explicit_type_arguments, receiver_type);
            if (!declared_target.empty()) target = declared_target;
        }
        if (target.empty()) {
            target = identity_lookup_constrained_type_function(
                context, receiver_owner, member, expression->as.call.arg_count, argument_types,
                explicit_type_arguments, &ambiguous_target);
        }
    }
    Location call_location = expression->as.call.callee ? expression->as.call.callee->location
                                                        : expression->location;
    if (expression->as.call.callee && expression->as.call.callee->type == EXPR_MEMBER) {
        const std::string member = source_name(expression->as.call.callee->as.member.member,
                                               expression->as.call.callee->as.member.member_length);
        call_location = find_object_member_location(context.text, member, call_location);
    }
    context.calls.push_back({caller, std::move(target), callee, expression->as.call.arg_count,
                             std::move(argument_types), std::move(explicit_type_arguments),
                             std::move(receiver_type),
                             false,
                             call_location});
    context.calls.back().ambiguous = ambiguous_target;
    context.calls.back().receiver_is_call =
        expression->as.call.callee && expression->as.call.callee->type == EXPR_MEMBER &&
        expression->as.call.callee->as.member.object &&
        expression->as.call.callee->as.member.object->type == EXPR_CALL;
    return AST_VISIT_CONTINUE;
}

void collect_type_members(ASTDecl* declaration, IdentityContext& context) {
    if (!declaration) return;
    if (declaration->type == DECL_STRUCT) {
        const std::string owner = source_name(declaration->as.struct_decl.name,
                                              declaration->as.struct_decl.name_length);
        context.type_generic_parameters[owner] = generic_parameter_names(
            declaration->as.struct_decl.type_params, declaration->as.struct_decl.type_param_count);
        for (std::size_t i = 0; i < declaration->as.struct_decl.field_count; ++i) {
            const ASTStructFieldDecl& field = declaration->as.struct_decl.fields[i];
            identity_add_type_member(context, owner,
                                     source_name(field.name, field.name_length), field.location,
                                     field.type_expr ? type_expression_name(field.type_expr)
                                                     : source_name(field.type_name,
                                                                   field.type_name_length));
        }
    } else if (declaration->type == DECL_ENUM) {
        const std::string owner = source_name(declaration->as.enum_decl.name,
                                              declaration->as.enum_decl.name_length);
        for (std::size_t i = 0; i < declaration->as.enum_decl.variant_count; ++i) {
            const ASTEnumVariant& variant = declaration->as.enum_decl.variants[i];
            identity_add_type_member(context, owner,
                                     source_name(variant.name, variant.name_length), variant.location);
        }
    } else if (declaration->type == DECL_INTERFACE) {
        const std::string owner = source_name(declaration->as.interface_decl.name,
                                              declaration->as.interface_decl.name_length);
        context.type_generic_parameters[owner] = generic_parameter_names(
            declaration->as.interface_decl.type_params,
            declaration->as.interface_decl.type_param_count);
        for (std::size_t i = 0; i < declaration->as.interface_decl.field_count; ++i) {
            const ASTInterfaceField& field = declaration->as.interface_decl.fields[i];
            identity_add_type_member(context, owner,
                                     source_name(field.name, field.name_length), field.location,
                                     type_expression_name(field.type));
        }
    } else if (declaration->type == DECL_MODULE) {
        for (std::size_t i = 0; i < declaration->as.module.decl_count; ++i) {
            collect_type_members(declaration->as.module.declarations[i], context);
        }
    } else if (declaration->type == DECL_EXPORT && declaration->as.export_decl &&
               declaration->as.export_decl->kind == EXPORT_DECLARATION) {
        collect_type_members(declaration->as.export_decl->as.decl.declaration, context);
    }
}

void collect_type_functions(ASTDecl* declaration, IdentityContext& context) {
    if (!declaration) return;
    if (declaration->type == DECL_STRUCT) {
        const std::string owner = source_name(declaration->as.struct_decl.name,
                                              declaration->as.struct_decl.name_length);
        for (std::size_t i = 0; i < declaration->as.struct_decl.method_count; ++i) {
            ASTDecl* method = declaration->as.struct_decl.methods[i];
            if (method && method->type == DECL_FUNCTION) {
                identity_add_type_function(
                    context, owner, method->as.func, method->location,
                    generic_parameter_names(declaration->as.struct_decl.type_params,
                                            declaration->as.struct_decl.type_param_count));
            }
        }
    } else if (declaration->type == DECL_IMPL) {
        const std::string owner = source_name(declaration->as.impl.type_name,
                                              declaration->as.impl.type_name_length);
        for (std::size_t i = 0; i < declaration->as.impl.method_count; ++i) {
            ASTDecl* method = declaration->as.impl.methods[i];
            if (method && method->type == DECL_FUNCTION) {
                identity_add_type_function(
                    context, owner, method->as.func, method->location,
                    generic_parameter_names(declaration->as.impl.type_params,
                                            declaration->as.impl.type_param_count));
            }
        }
    } else if (declaration->type == DECL_INTERFACE) {
        const std::string owner = source_name(declaration->as.interface_decl.name,
                                              declaration->as.interface_decl.name_length);
        for (std::size_t i = 0; i < declaration->as.interface_decl.method_count; ++i) {
            identity_add_interface_function(context, owner,
                                            declaration->as.interface_decl.methods[i],
                                            declaration->as.interface_decl);
        }
    } else if (declaration->type == DECL_MODULE) {
        for (std::size_t i = 0; i < declaration->as.module.decl_count; ++i) {
            collect_type_functions(declaration->as.module.declarations[i], context);
        }
    } else if (declaration->type == DECL_EXPORT && declaration->as.export_decl &&
               declaration->as.export_decl->kind == EXPORT_DECLARATION) {
        collect_type_functions(declaration->as.export_decl->as.decl.declaration, context);
    }
}

void collect_interface_declarations(
    ASTDecl* declaration, std::map<std::string, ASTInterfaceDecl*>& interfaces) {
    if (!declaration) return;
    if (declaration->type == DECL_INTERFACE) {
        const std::string name = source_name(declaration->as.interface_decl.name,
                                             declaration->as.interface_decl.name_length);
        if (!name.empty()) interfaces[name] = &declaration->as.interface_decl;
        return;
    }
    if (declaration->type == DECL_MODULE) {
        for (std::size_t i = 0; i < declaration->as.module.decl_count; ++i) {
            collect_interface_declarations(declaration->as.module.declarations[i], interfaces);
        }
    } else if (declaration->type == DECL_EXPORT && declaration->as.export_decl &&
               declaration->as.export_decl->kind == EXPORT_DECLARATION) {
        collect_interface_declarations(declaration->as.export_decl->as.decl.declaration,
                                       interfaces);
    }
}

void inherit_interface_type_functions(
    const std::string& owner, ASTInterfaceDecl* interface_decl,
    const std::map<std::string, ASTInterfaceDecl*>& interfaces, IdentityContext& context,
    std::set<std::string>& active) {
    if (!interface_decl || !active.insert(owner).second) return;
    auto& inherited = context.type_functions[owner];
    for (std::size_t i = 0; i < interface_decl->base_count; ++i) {
        const ASTTypeExpr* base_type = interface_decl->base_interfaces[i];
        const std::string base = type_expression_owner_name(base_type);
        const auto base_decl = interfaces.find(base);
        if (base_decl == interfaces.end()) continue;
        inherit_interface_type_functions(base, base_decl->second, interfaces, context, active);
        const auto base_functions = context.type_functions.find(base);
        if (base_functions == context.type_functions.end()) continue;

        const std::vector<std::string> child_parameters = generic_parameter_names(
            interface_decl->type_params, interface_decl->type_param_count);
        const std::vector<std::string> base_parameters = generic_parameter_names(
            base_decl->second->type_params, base_decl->second->type_param_count);
        const std::vector<std::string> base_arguments = type_application_arguments(
            type_expression_name(base_type));
        std::map<std::string, std::string> substitutions;
        for (std::size_t parameter = 0; parameter < base_parameters.size(); ++parameter) {
            if (parameter < base_arguments.size()) {
                substitutions[base_parameters[parameter]] = base_arguments[parameter];
            } else if (parameter < child_parameters.size()) {
                substitutions[base_parameters[parameter]] = child_parameters[parameter];
            }
        }
        for (const auto& [name, methods] : base_functions->second) {
            const std::string ambiguity_key = owner + ":" + name;
            if (context.ambiguous_type_functions.contains(ambiguity_key)) continue;
            const auto existing = inherited.find(name);
            if (existing == inherited.end()) {
                std::vector<FunctionBinding> inherited_methods;
                inherited_methods.reserve(methods.size());
                for (const FunctionBinding& method : methods) {
                    FunctionBinding inherited_method = method;
                    if (!substitutions.empty()) {
                        for (std::string& parameter_type : inherited_method.parameter_types) {
                            parameter_type = substitute_type_parameters(parameter_type,
                                                                         substitutions);
                        }
                    }
                    inherited_method.owner_generic_parameters = child_parameters;
                    inherited_methods.push_back(std::move(inherited_method));
                }
                inherited.emplace(name, std::move(inherited_methods));
                continue;
            }
            const std::string direct_marker = "#type=" + owner + ":";
            const bool direct_override = std::any_of(
                existing->second.begin(), existing->second.end(),
                [&direct_marker](const FunctionBinding& method) {
                    return method.symbol_id.find(direct_marker) != std::string::npos;
                });
            if (direct_override) continue;
            std::set<std::string> existing_ids;
            std::set<std::string> inherited_ids;
            for (const FunctionBinding& method : existing->second) {
                existing_ids.insert(method.symbol_id);
            }
            for (const FunctionBinding& method : methods) {
                inherited_ids.insert(method.symbol_id);
            }
            if (existing_ids != inherited_ids) {
                inherited.erase(existing);
                context.ambiguous_type_functions.insert(ambiguity_key);
            }
        }
    }
    active.erase(owner);
}

void collect_interface_inherited_functions(ASTDecl* const* declarations, std::size_t count,
                                           IdentityContext& context) {
    std::map<std::string, ASTInterfaceDecl*> interfaces;
    for (std::size_t i = 0; i < count; ++i) {
        collect_interface_declarations(declarations[i], interfaces);
    }
    for (const auto& [owner, interface_decl] : interfaces) {
        auto& bases = context.interface_bases[owner];
        for (std::size_t i = 0; i < interface_decl->base_count; ++i) {
            const std::string base = type_expression_owner_name(interface_decl->base_interfaces[i]);
            if (!base.empty()) bases.push_back(base);
        }
    }
    for (const auto& [owner, interface_decl] : interfaces) {
        std::set<std::string> active;
        inherit_interface_type_functions(owner, interface_decl, interfaces, context, active);
    }
}

ASTVisitorResult identity_visit_decl(ASTDecl* declaration, void* raw_context) {
    if (!declaration || !raw_context) return AST_VISIT_CONTINUE;
    auto& context = *static_cast<IdentityContext*>(raw_context);
    std::string function_id;
    if (declaration->type == DECL_FUNCTION || declaration->type == DECL_MACRO) {
        const std::size_t parameter_count = declaration->type == DECL_FUNCTION
                                                ? declaration->as.func.param_count
                                                : declaration->as.macro.param_count;
        std::size_t required_count = parameter_count;
        bool variadic = false;
        if (declaration->type == DECL_FUNCTION) {
            variadic = declaration->as.func.is_variadic;
            for (std::size_t i = 0; i < parameter_count; ++i) {
                if (declaration->as.func.params[i].default_expr) {
                    required_count = i;
                    break;
                }
            }
        } else {
            variadic = parameter_count > 0 &&
                       declaration->as.macro.params[parameter_count - 1].is_variadic;
            for (std::size_t i = 0; i < parameter_count; ++i) {
                if (declaration->as.macro.params[i].default_expr) {
                    required_count = i;
                    break;
                }
            }
        }
        std::vector<std::string> parameter_types;
        parameter_types.reserve(parameter_count);
        if (declaration->type == DECL_FUNCTION) {
            for (std::size_t i = 0; i < parameter_count; ++i) {
                parameter_types.push_back(parameter_type_name(declaration->as.func.params[i]));
            }
        } else {
            for (std::size_t i = 0; i < parameter_count; ++i) {
                parameter_types.push_back(parameter_type_name(declaration->as.macro.params[i]));
            }
        }
        function_id = identity_add_function_binding(
            context, declaration_name(declaration), declaration->location, required_count,
            variadic ? std::numeric_limits<std::size_t>::max() : parameter_count,
            std::move(parameter_types),
            declaration->type == DECL_FUNCTION
                ? generic_parameter_names(declaration->as.func.type_params,
                                           declaration->as.func.type_param_count)
                : std::vector<std::string>{},
            declaration->type == DECL_FUNCTION && declaration->as.func.return_type_expr
                ? type_expression_name(declaration->as.func.return_type_expr)
                : declaration->type == DECL_FUNCTION
                    ? source_name(declaration->as.func.return_type,
                                  declaration->as.func.return_type_length)
                    : std::string());
    } else if (declaration->type == DECL_VARIABLE) {
        // Prefer the full type expression so applied generics on locals
        // (`let box: BoxT<int>`) retain arguments the same way parameters do.
        std::string type_name =
            declaration->as.var.type_expr
                ? type_expression_name(declaration->as.var.type_expr)
                : source_name(declaration->as.var.type_name,
                              declaration->as.var.type_name_length);
        const bool inferred_variable = type_name.empty() && declaration->as.var.initializer;
        if (inferred_variable) {
            type_name = identity_expression_type(context, declaration->as.var.initializer);
        }
        const std::string name = declaration_name(declaration);
        identity_add_typed_binding(context, name, declaration->location, type_name);
        if (inferred_variable) {
            const std::string inferred = identity_expression_type(context,
                                                                  declaration->as.var.initializer);
            if (!inferred.empty() && inferred != "any" && inferred != "unknown" &&
                inferred != "null") {
                context.inlay_hints.push_back({name, declaration->location, ": " + inferred});
            }
        }
    } else {
        identity_add_binding(context, declaration_name(declaration), declaration->location);
    }
    if (declaration->type == DECL_FUNCTION || declaration->type == DECL_MACRO) {
        context.function_stack.push_back(function_id);
        identity_push_scope(context);
        if (declaration->type == DECL_FUNCTION) {
            for (std::size_t i = 0; i < declaration->as.func.param_count; ++i) {
                const ASTParam& parameter = declaration->as.func.params[i];
                identity_add_typed_binding(
                    context, source_name(parameter.name, parameter.name_length),
                    declaration->location,
                    parameter_type_name(parameter));
            }
            for (std::size_t i = 0; i < declaration->as.func.type_param_count; ++i) {
                const ASTTypeParam& parameter = declaration->as.func.type_params[i];
                const std::string parameter_name = source_name(parameter.name,
                                                               parameter.name_length);
                std::vector<std::string> owners;
                append_type_expression_owners(parameter.constraint, owners);
                if (!parameter_name.empty()) {
                    auto& constraints = context.scopes.back().generic_constraints[parameter_name];
                    for (std::string& owner : owners) {
                        if (std::find(constraints.begin(), constraints.end(), owner) ==
                            constraints.end()) {
                            constraints.push_back(std::move(owner));
                        }
                    }
                }
            }
        } else {
            for (std::size_t i = 0; i < declaration->as.macro.param_count; ++i) {
                const ASTParam& parameter = declaration->as.macro.params[i];
                identity_add_typed_binding(
                    context, source_name(parameter.name, parameter.name_length),
                    declaration->location,
                    parameter_type_name(parameter));
            }
        }
    } else if (declaration_opens_scope(declaration->type)) {
        identity_push_scope(context);
    }
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult identity_visit_decl_post(ASTDecl* declaration, void* raw_context) {
    if (!declaration || !raw_context) return AST_VISIT_CONTINUE;
    auto& context = *static_cast<IdentityContext*>(raw_context);
    if (declaration_opens_scope(declaration->type)) identity_pop_scope(context);
    if (declaration->type == DECL_FUNCTION || declaration->type == DECL_MACRO) {
        if (!context.function_stack.empty()) context.function_stack.pop_back();
    }
    return AST_VISIT_CONTINUE;
}

Location find_binding_name_location(const std::string& text, std::string_view name,
                                    Location fallback);

static bool identity_null_check_path(const IdentityContext& context, const ASTExpr* condition,
                                     std::string* out_path, std::string* out_declared,
                                     bool* out_is_not_null) {
    if (!condition || !out_path || !out_declared || !out_is_not_null ||
        condition->type != EXPR_BINARY) {
        return false;
    }
    const ASTTokenKind op = condition->as.binary.op;
    if (op != ast_token_kind(TOKEN_EQUAL) && op != ast_token_kind(TOKEN_NOT_EQUAL)) return false;
    ASTExpr* left = condition->as.binary.left;
    ASTExpr* right = condition->as.binary.right;
    ASTExpr* path_expr = nullptr;
    if (right && right->type == EXPR_NULL) {
        path_expr = left;
    } else if (left && left->type == EXPR_NULL) {
        path_expr = right;
    }
    if (!path_expr) return false;
    *out_path = identity_expression_path(path_expr);
    if (out_path->empty()) return false;
    if (path_expr->type == EXPR_IDENTIFIER) {
        *out_declared = identity_lookup_type(context, *out_path);
    } else {
        *out_declared = identity_receiver_type(context, path_expr);
    }
    *out_is_not_null = op == ast_token_kind(TOKEN_NOT_EQUAL);
    return !out_declared->empty();
}

static std::string identity_nonnull_type_name(std::string_view type_name) {
    if (type_name.empty() || type_name.back() != '?') return {};
    std::string inner(type_name.substr(0, type_name.size() - 1));
    while (!inner.empty() && inner.back() == '?') {
        inner.pop_back();
    }
    return inner;
}

// `subject.field == N` → narrow subject to union variant N when every branch
// exposes a common int discriminant field (mirrors language GUARD_COMPARISON).
static bool identity_tag_comparison_narrowing(const IdentityContext& context,
                                              const ASTExpr* condition, std::string* out_subject,
                                              std::string* out_narrowed) {
    if (!condition || !out_subject || !out_narrowed || condition->type != EXPR_BINARY ||
        condition->as.binary.op != ast_token_kind(TOKEN_EQUAL)) {
        return false;
    }
    ASTExpr* member_expr = nullptr;
    ASTExpr* literal_expr = nullptr;
    if (condition->as.binary.left && condition->as.binary.left->type == EXPR_MEMBER &&
        condition->as.binary.right && condition->as.binary.right->type == EXPR_INTEGER) {
        member_expr = condition->as.binary.left;
        literal_expr = condition->as.binary.right;
    } else if (condition->as.binary.right && condition->as.binary.right->type == EXPR_MEMBER &&
               condition->as.binary.left && condition->as.binary.left->type == EXPR_INTEGER) {
        member_expr = condition->as.binary.right;
        literal_expr = condition->as.binary.left;
    }
    if (!member_expr || !literal_expr || !member_expr->as.member.object ||
        member_expr->as.member.object->type != EXPR_IDENTIFIER ||
        !member_expr->as.member.member || member_expr->as.member.member_length == 0 ||
        literal_expr->as.integer_lit.requires_unary_minus ||
        literal_expr->as.integer_lit.value < 0) {
        return false;
    }
    *out_subject = source_name(member_expr->as.member.object->as.identifier.name,
                               member_expr->as.member.object->as.identifier.length);
    if (out_subject->empty()) return false;
    const std::string subject_type = identity_lookup_type(context, *out_subject);
    std::vector<std::string> branches = split_top_level_union(subject_type);
    if (branches.size() < 2) return false;
    const auto index = static_cast<std::size_t>(literal_expr->as.integer_lit.value);
    if (index >= branches.size()) return false;
    const std::string field =
        source_name(member_expr->as.member.member, member_expr->as.member.member_length);
    for (const auto& branch : branches) {
        const std::string owner = type_owner_name(branch);
        auto owner_it = context.type_member_types.find(owner);
        if (owner_it == context.type_member_types.end()) {
            owner_it = context.type_member_types.find(branch);
        }
        if (owner_it == context.type_member_types.end()) return false;
        auto field_it = owner_it->second.find(field);
        if (field_it == owner_it->second.end() || field_it->second != "int") {
            return false;
        }
    }
    *out_narrowed = branches[index];
    return !out_narrowed->empty() && *out_narrowed != "any" && *out_narrowed != "unknown";
}

ASTVisitorResult identity_visit_stmt(ASTStmt* statement, void* raw_context) {
    if (!statement || !raw_context) return AST_VISIT_CONTINUE;
    auto& context = *static_cast<IdentityContext*>(raw_context);
    if (statement->type == STMT_IF) {
        std::string path;
        std::string declared;
        bool is_not_null = false;
        if (identity_null_check_path(context, statement->as.if_stmt.condition, &path, &declared,
                                     &is_not_null) &&
            is_not_null) {
            const std::string narrowed = identity_nonnull_type_name(declared);
            if (!narrowed.empty() && narrowed != "any" && narrowed != "unknown") {
                context.pending_if_narrowings.push_back(
                    {path, narrowed, statement->as.if_stmt.then_branch});
            }
        }
        std::string tag_subject;
        std::string tag_narrowed;
        if (identity_tag_comparison_narrowing(context, statement->as.if_stmt.condition,
                                              &tag_subject, &tag_narrowed)) {
            context.pending_if_narrowings.push_back(
                {tag_subject, tag_narrowed, statement->as.if_stmt.then_branch});
        }
        if (statement->as.if_stmt.binding_name && statement->as.if_stmt.binding_value) {
            const std::string binding = source_name(statement->as.if_stmt.binding_name,
                                                    statement->as.if_stmt.binding_name_length);
            const std::string inferred = inferred_type_name(statement->as.if_stmt.binding_value);
            if (!binding.empty() && !inferred.empty() && inferred != "any" &&
                inferred != "unknown" && inferred != "null") {
                context.inlay_hints.push_back({
                    binding,
                    find_binding_name_location(context.text, binding, statement->location),
                    ": " + inferred
                });
            }
        }
    }
    if (statement->type == STMT_BLOCK) {
        identity_push_scope(context);
        if (!context.pending_if_narrowings.empty() &&
            context.pending_if_narrowings.back().then_branch == statement) {
            const auto& pending = context.pending_if_narrowings.back();
            if (pending.path.find('.') != std::string::npos) {
                context.scopes.back().path_types[pending.path] = pending.type_name;
            } else {
                identity_add_typed_binding(context, pending.path, statement->location,
                                           pending.type_name);
            }
        }
    }
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult identity_visit_stmt_post(ASTStmt* statement, void* raw_context) {
    if (!statement || !raw_context) return AST_VISIT_CONTINUE;
    auto& context = *static_cast<IdentityContext*>(raw_context);
    if (statement->type == STMT_BLOCK) {
        identity_pop_scope(context);
    }
    if (statement->type == STMT_IF && !context.pending_if_narrowings.empty() &&
        context.pending_if_narrowings.back().then_branch == statement->as.if_stmt.then_branch) {
        context.pending_if_narrowings.pop_back();
    }
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult identity_visit_identifier(ASTExpr* expression, void* raw_context) {
    if (!expression || !raw_context || expression->type != EXPR_IDENTIFIER) {
        return AST_VISIT_CONTINUE;
    }
    auto& context = *static_cast<IdentityContext*>(raw_context);
    const std::string name = source_name(expression->as.identifier.name,
                                         expression->as.identifier.length);
    if (!name.empty()) {
        context.references.push_back({name, expression->location,
                                      identity_lookup(context, name)});
    }
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult identity_visit_pattern(ASTPattern* pattern, void* raw_context) {
    if (!pattern || !raw_context) {
        return AST_VISIT_CONTINUE;
    }
    auto& context = *static_cast<IdentityContext*>(raw_context);
    if (pattern->kind == PATTERN_IDENTIFIER) {
        identity_add_binding(context,
                             source_name(pattern->as.identifier.name,
                                         pattern->as.identifier.name_length),
                             pattern->location);
    } else if (pattern->kind == PATTERN_VARIANT && pattern->as.variant.is_type_pattern &&
               pattern->as.variant.inner &&
               pattern->as.variant.inner->kind == PATTERN_IDENTIFIER) {
        const std::string name = source_name(pattern->as.variant.inner->as.identifier.name,
                                             pattern->as.variant.inner->as.identifier.name_length);
        const std::string pattern_type = source_name(pattern->as.variant.name,
                                                     pattern->as.variant.name_length);
        const std::string subject_type = context.match_subject_types.empty()
                                             ? std::string()
                                             : context.match_subject_types.back();
        const std::string type =
            matching_applied_union_branch(subject_type, pattern_type);
        if (!name.empty() && !type.empty() && type != "any" && type != "unknown") {
            identity_add_typed_binding(context, name, pattern->as.variant.inner->location, type);
            context.inlay_hints.push_back({
                name,
                find_binding_name_location(context.text, name, pattern->as.variant.inner->location),
                ": " + type
            });
            // In-place subject narrowing: `match value { DisjointLeft(x) => value.left }`
            // must see the narrowed branch on `value`, not the full union.
            if (!context.match_subject_names.empty()) {
                const std::string& subject_name = context.match_subject_names.back();
                if (!subject_name.empty() && subject_name != name) {
                    identity_add_typed_binding(context, subject_name, pattern->location, type);
                }
            }
            return AST_VISIT_SKIP_CHILDREN;
        }
    }
    return AST_VISIT_CONTINUE;
}

struct InferredSemanticNeed {
    bool has_member_access = false;
    bool has_untyped_binding = false;
};

ASTVisitorResult detect_member_access(ASTExpr* expression, void* raw_context) {
    if (expression && raw_context && expression->type == EXPR_MEMBER) {
        static_cast<InferredSemanticNeed*>(raw_context)->has_member_access = true;
    }
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult detect_untyped_binding(ASTDecl* declaration, void* raw_context) {
    if (declaration && raw_context && declaration->type == DECL_VARIABLE &&
        declaration->as.var.type_name_length == 0 && declaration->as.var.initializer) {
        static_cast<InferredSemanticNeed*>(raw_context)->has_untyped_binding = true;
    }
    return AST_VISIT_CONTINUE;
}

bool needs_inferred_semantics(ASTProgram* program) {
    if (!program) return false;
    InferredSemanticNeed need;
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.order = AST_VISIT_PRE_ORDER;
    visitor.visit_expr = detect_member_access;
    visitor.visit_decl = detect_untyped_binding;
    (void)ast_visitor_visit_program(&visitor, program, &need);
    return need.has_member_access || need.has_untyped_binding;
}

std::string json_escape(std::string_view value) {
    std::string result;
    result.reserve(value.size() + 8);
    for (unsigned char ch : value) {
        switch (ch) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (ch < 0x20) {
                    char buffer[7]{};
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", ch);
                    result += buffer;
                } else {
                    result.push_back(static_cast<char>(ch));
                }
        }
    }
    return result;
}

std::string json_string(std::string_view value) {
    return "\"" + json_escape(value) + "\"";
}

std::string json_number(const yyjson_val* value) {
    if (!value) return "null";
    if (yyjson_is_uint(const_cast<yyjson_val*>(value))) {
        return std::to_string(yyjson_get_uint(const_cast<yyjson_val*>(value)));
    }
    if (yyjson_is_sint(const_cast<yyjson_val*>(value))) {
        return std::to_string(yyjson_get_sint(const_cast<yyjson_val*>(value)));
    }
    return "null";
}

std::string json_value(const yyjson_val* value) {
    if (!value || yyjson_is_null(const_cast<yyjson_val*>(value))) return "null";
    yyjson_val* mutable_value = const_cast<yyjson_val*>(value);
    if (yyjson_is_str(mutable_value)) return json_string(yyjson_get_str(mutable_value));
    if (yyjson_is_bool(mutable_value)) return yyjson_get_bool(mutable_value) ? "true" : "false";
    if (yyjson_is_num(mutable_value)) {
        if (yyjson_is_real(mutable_value)) return std::to_string(yyjson_get_real(mutable_value));
        return json_number(mutable_value);
    }
    if (yyjson_is_arr(mutable_value)) {
        std::string result = "[";
        yyjson_arr_iter iterator = yyjson_arr_iter_with(mutable_value);
        bool first = true;
        while (yyjson_val* child = yyjson_arr_iter_next(&iterator)) {
            if (!first) result += ',';
            first = false;
            result += json_value(child);
        }
        return result + ']';
    }
    if (yyjson_is_obj(mutable_value)) {
        std::string result = "{";
        yyjson_obj_iter iterator = yyjson_obj_iter_with(mutable_value);
        bool first = true;
        while (yyjson_val* key = yyjson_obj_iter_next(&iterator)) {
            if (!first) result += ',';
            first = false;
            result += json_string(yyjson_get_str(key));
            result += ':';
            result += json_value(yyjson_obj_iter_get_val(key));
        }
        return result + '}';
    }
    return "null";
}

RequestId request_id(yyjson_val* root) {
    RequestId result;
    yyjson_val* value = yyjson_obj_get(root, "id");
    if (!value) return result;
    result.present = true;
    if (yyjson_is_str(value)) return {json_string(yyjson_get_str(value)), true};
    if (yyjson_is_int(value)) return {json_number(value), true};
    if (yyjson_is_null(value)) return {"null", true};
    return result;
}

RequestId request_id_value(yyjson_val* value) {
    if (!value) return {};
    if (yyjson_is_str(value)) return {json_string(yyjson_get_str(value)), true};
    if (yyjson_is_int(value)) return {json_number(value), true};
    if (yyjson_is_null(value)) return {"null", true};
    return {};
}

const char* string_value(yyjson_val* object, const char* key) {
    yyjson_val* value = yyjson_obj_get(object, key);
    return value && yyjson_is_str(value) ? yyjson_get_str(value) : nullptr;
}

std::int64_t integer_value(yyjson_val* object, const char* key, std::int64_t fallback) {
    yyjson_val* value = yyjson_obj_get(object, key);
    if (!value || !yyjson_is_int(value)) return fallback;
    if (yyjson_is_uint(value)) {
        const auto number = yyjson_get_uint(value);
        return number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())
                   ? fallback
                   : static_cast<std::int64_t>(number);
    }
    return yyjson_get_sint(value);
}

yyjson_val* nested_object(yyjson_val* object, const char* key) {
    yyjson_val* value = yyjson_obj_get(object, key);
    return value && yyjson_is_obj(value) ? value : nullptr;
}

bool read_frame(std::string& body) {
    std::string line;
    std::size_t content_length = 0;
    bool found_content_length = false;
    std::size_t header_bytes = 0;

    while (std::getline(std::cin, line)) {
        header_bytes += line.size() + 1;
        if (header_bytes > kMaxHeaderBytes) return false;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;

        constexpr std::string_view prefix = "Content-Length:";
        if (line.size() >= prefix.size()) {
            bool matches = true;
            for (std::size_t i = 0; i < prefix.size(); ++i) {
                if (std::tolower(static_cast<unsigned char>(line[i])) !=
                    std::tolower(static_cast<unsigned char>(prefix[i]))) {
                    matches = false;
                    break;
                }
            }
            if (matches) {
                std::string number = line.substr(prefix.size());
                std::size_t first = number.find_first_not_of(" \t");
                if (first == std::string::npos) return false;
                const std::string digits = number.substr(first);
                const char* begin = digits.data();
                const char* end = begin + digits.size();
                unsigned long long parsed = 0;
                const auto conversion = std::from_chars(begin, end, parsed);
                if (conversion.ec != std::errc{} || conversion.ptr != end) {
                    return false;
                }
                content_length = static_cast<std::size_t>(parsed);
                found_content_length = true;
            }
        }
    }

    if (std::cin.eof() && line.empty() && header_bytes == 0) return false;
    if (!found_content_length || content_length > kMaxMessageBytes) return false;
    body.assign(content_length, '\0');
    std::cin.read(body.data(), static_cast<std::streamsize>(content_length));
    return std::cin.gcount() == static_cast<std::streamsize>(content_length);
}

void write_frame(std::string_view payload) {
    std::cout << "Content-Length: " << payload.size() << "\r\n\r\n" << payload;
    std::cout.flush();
}

void write_response(const RequestId& id, std::string_view result) {
    std::string payload = "{\"jsonrpc\":\"2.0\",\"id\":" + id.raw +
                          ",\"result\":" + std::string(result) + "}";
    write_frame(payload);
}

void write_error(const RequestId& id, int code, std::string_view message) {
    std::string payload = "{\"jsonrpc\":\"2.0\",\"id\":" + id.raw +
                          ",\"error\":{\"code\":" + std::to_string(code) +
                          ",\"message\":" + json_string(message) + "}}";
    write_frame(payload);
}

void write_notification(std::string_view method, std::string_view params) {
    std::string payload = "{\"jsonrpc\":\"2.0\",\"method\":" + json_string(method) +
                          ",\"params\":" + std::string(params) + "}";
    write_frame(payload);
}

std::string position_json(std::size_t line, std::size_t character) {
    return "{\"line\":" + std::to_string(line) + ",\"character\":" +
           std::to_string(character) + "}";
}

std::string normalize_uri_path(std::string path) {
    std::vector<std::string> parts;
    std::size_t cursor = 0;
    while (cursor <= path.size()) {
        const std::size_t slash = path.find('/', cursor);
        const std::string part = path.substr(cursor, slash == std::string::npos
                                                       ? std::string::npos
                                                       : slash - cursor);
        if (part.empty() || part == ".") {
            // Keep the leading slash through the prefix below.
        } else if (part == "..") {
            if (!parts.empty()) parts.pop_back();
        } else {
            parts.push_back(part);
        }
        if (slash == std::string::npos) break;
        cursor = slash + 1;
    }
    std::string result = "/";
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) result += '/';
        result += parts[i];
    }
    return result;
}

std::string resolve_relative_uri(std::string_view document_uri, std::string_view module_path) {
    if (module_path.empty() || module_path.front() != '.' ||
        document_uri.rfind("file://", 0) != 0) {
        return {};
    }
    const std::size_t last_slash = document_uri.rfind('/');
    if (last_slash == std::string_view::npos) return {};
    std::string path(document_uri.substr(7, last_slash - 7));
    std::size_t depth = 0;
    for (std::size_t cursor = 0; cursor < path.size();) {
        const std::size_t slash = path.find('/', cursor);
        if (slash != cursor) ++depth;
        if (slash == std::string::npos) break;
        cursor = slash + 1;
    }
    for (std::size_t cursor = 0; cursor < module_path.size();) {
        const std::size_t slash = module_path.find('/', cursor);
        const std::string_view part = module_path.substr(
            cursor, slash == std::string_view::npos ? std::string_view::npos : slash - cursor);
        if (part == "..") {
            if (depth == 0) return {};
            --depth;
        } else if (!part.empty() && part != ".") {
            ++depth;
        }
        if (slash == std::string_view::npos) break;
        cursor = slash + 1;
    }
    path += '/';
    path += module_path;
    if (path.size() < 3 || path.substr(path.size() - 3) != ".vj") path += ".vj";
    return "file://" + normalize_uri_path(path);
}

std::string uri_to_source_path(std::string_view uri) {
    if (uri.rfind("file://", 0) == 0) return std::string(uri.substr(7));
    return std::string(uri);
}

Location find_binding_name_location(const std::string& text, std::string_view name,
                                    Location fallback) {
    if (name.empty() || fallback.line == 0) return fallback;
    std::size_t line_start = 0;
    for (std::size_t line = 1; line < fallback.line; ++line) {
        const std::size_t newline = text.find('\n', line_start);
        if (newline == std::string::npos) return fallback;
        line_start = newline + 1;
    }
    const std::size_t line_end = text.find('\n', line_start);
    const std::size_t end = line_end == std::string::npos ? text.size() : line_end;
    std::size_t cursor = std::min(line_start + (fallback.column > 0 ? fallback.column - 1 : 0), end);
    while (cursor < end) {
        const std::size_t found = text.find(name, cursor);
        if (found == std::string::npos || found >= end) break;
        const bool left_boundary = found == line_start ||
                                   (!std::isalnum(static_cast<unsigned char>(text[found - 1])) &&
                                    text[found - 1] != '_');
        const std::size_t after = found + name.size();
        const bool right_boundary = after >= end ||
                                    (!std::isalnum(static_cast<unsigned char>(text[after])) &&
                                     text[after] != '_');
        if (left_boundary && right_boundary) {
            return {fallback.line, found - line_start + 1, fallback.offset};
        }
        cursor = found + 1;
    }
    return fallback;
}

Location find_scope_member_location(const std::string& text, std::string_view name,
                                    Location fallback) {
    if (name.empty() || fallback.line == 0) return fallback;
    std::size_t line_start = 0;
    for (std::size_t line = 1; line < fallback.line; ++line) {
        const std::size_t newline = text.find('\n', line_start);
        if (newline == std::string::npos) return fallback;
        line_start = newline + 1;
    }
    const std::size_t line_end = text.find('\n', line_start);
    const std::size_t end = line_end == std::string::npos ? text.size() : line_end;
    std::size_t cursor = std::min(line_start + (fallback.column > 0 ? fallback.column - 1 : 0), end);
    while (cursor < end) {
        const std::size_t separator = text.find("::", cursor);
        if (separator == std::string::npos || separator >= end) break;
        const std::size_t member = separator + 2;
        if (member + name.size() <= end && text.compare(member, name.size(), name) == 0) {
            return {fallback.line, member - line_start + 1, fallback.offset};
        }
        cursor = member;
    }
    return fallback;
}

Location find_object_member_location(const std::string& text, std::string_view name,
                                     Location fallback) {
    if (name.empty() || fallback.line == 0) return fallback;
    std::size_t line_start = 0;
    for (std::size_t line = 1; line < fallback.line; ++line) {
        const std::size_t newline = text.find('\n', line_start);
        if (newline == std::string::npos) return fallback;
        line_start = newline + 1;
    }
    const std::size_t line_end = text.find('\n', line_start);
    const std::size_t end = line_end == std::string::npos ? text.size() : line_end;
    const std::size_t anchor = std::min(
        line_start + (fallback.column > 0 ? fallback.column - 1 : 0), end);
    std::size_t best_member = 0;
    std::size_t best_distance = std::numeric_limits<std::size_t>::max();
    std::size_t cursor = line_start;
    while (cursor < end) {
        const std::size_t separator = text.find('.', cursor);
        if (separator == std::string::npos || separator >= end) break;
        const std::size_t member = separator + 1;
        if (member + name.size() <= end && text.compare(member, name.size(), name) == 0) {
            const std::size_t distance = member > anchor ? member - anchor : anchor - member;
            if (distance < best_distance) {
                best_member = member;
                best_distance = distance;
            }
        }
        cursor = member;
    }
    if (best_distance != std::numeric_limits<std::size_t>::max()) {
        return {fallback.line, best_member - line_start + 1, fallback.offset};
    }
    return fallback;
}

struct FoldSpan {
    std::size_t start_line = 0;
    std::size_t end_line = 0;
    const char* kind = "region";

    bool operator<(const FoldSpan& other) const {
        if (start_line != other.start_line) return start_line < other.start_line;
        if (end_line != other.end_line) return end_line < other.end_line;
        return std::string_view(kind) < std::string_view(other.kind);
    }
};

void fold_add_span(std::set<FoldSpan>& folds, const Location& start, const Location& end,
                   const char* kind = "region") {
    if (start.line == 0 || end.line == 0 || end.line <= start.line) return;
    folds.insert({start.line - 1, end.line - 1, kind});
}

void fold_add_comment_span(std::set<FoldSpan>& folds, std::size_t start_line,
                           std::size_t end_line) {
    if (end_line <= start_line) return;
    folds.insert({start_line, end_line, "comment"});
}

std::size_t fold_offset_to_line(std::string_view text, std::size_t offset) {
    std::size_t line = 0;
    const std::size_t limit = std::min(offset, text.size());
    for (std::size_t i = 0; i < limit; ++i) {
        if (text[i] == '\n') ++line;
    }
    return line;
}

void fold_collect_comments(std::string_view text, std::set<FoldSpan>& folds) {
    // Block comments: /* ... */
    for (std::size_t i = 0; i + 1 < text.size(); ++i) {
        if (text[i] != '/' || text[i + 1] != '*') continue;
        const std::size_t start = i;
        i += 2;
        while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) ++i;
        if (i + 1 >= text.size()) break;
        const std::size_t end = i + 1;
        fold_add_comment_span(folds, fold_offset_to_line(text, start),
                              fold_offset_to_line(text, end));
        i = end;
    }

    // Consecutive // / /// line-comment runs.
    std::size_t line = 0;
    std::size_t run_start = static_cast<std::size_t>(-1);
    std::size_t index = 0;
    while (index <= text.size()) {
        const std::size_t line_end = text.find('\n', index);
        const std::size_t end = line_end == std::string_view::npos ? text.size() : line_end;
        std::string_view row = text.substr(index, end - index);
        std::size_t cursor = 0;
        while (cursor < row.size() &&
               (row[cursor] == ' ' || row[cursor] == '\t' || row[cursor] == '\r')) {
            ++cursor;
        }
        const bool is_line_comment =
            cursor + 1 < row.size() && row[cursor] == '/' && row[cursor + 1] == '/';
        if (is_line_comment) {
            if (run_start == static_cast<std::size_t>(-1)) run_start = line;
        } else if (run_start != static_cast<std::size_t>(-1)) {
            if (line > 0 && line - 1 > run_start) {
                fold_add_comment_span(folds, run_start, line - 1);
            }
            run_start = static_cast<std::size_t>(-1);
        }
        if (line_end == std::string_view::npos) break;
        index = line_end + 1;
        ++line;
    }
    if (run_start != static_cast<std::size_t>(-1) && line > 0 && line - 1 > run_start) {
        fold_add_comment_span(folds, run_start, line - 1);
    }
}

Location fold_stmt_end(const ASTStmt* statement) {
    if (!statement) return {};
    if (statement->end_location.line > 0) return statement->end_location;
    if (statement->type == STMT_BLOCK && statement->as.block.end_line > 0) {
        Location end = statement->location;
        end.line = static_cast<uint32_t>(statement->as.block.end_line);
        return end;
    }
    if (statement->type == STMT_IF) {
        Location end = fold_stmt_end(statement->as.if_stmt.else_branch);
        if (end.line == 0) end = fold_stmt_end(statement->as.if_stmt.then_branch);
        if (end.line > 0) return end;
    }
    if (statement->type == STMT_WHILE) {
        const Location end = fold_stmt_end(statement->as.while_stmt.body);
        if (end.line > 0) return end;
    }
    if (statement->type == STMT_FOR) {
        const Location end = fold_stmt_end(statement->as.for_stmt.body);
        if (end.line > 0) return end;
    }
    if (statement->type == STMT_FOR_IN) {
        const Location end = fold_stmt_end(statement->as.for_in.body);
        if (end.line > 0) return end;
    }
    if (statement->type == STMT_TRY) {
        Location end = fold_stmt_end(statement->as.try_catch.finally_body);
        if (end.line == 0) {
            for (std::size_t i = statement->as.try_catch.catch_count; i > 0; --i) {
                end = fold_stmt_end(statement->as.try_catch.catch_clauses[i - 1].body);
                if (end.line > 0) break;
            }
        }
        if (end.line == 0) end = fold_stmt_end(statement->as.try_catch.try_body);
        if (end.line > 0) return end;
    }
    return statement->location;
}

void fold_collect_expr(const ASTExpr* expression, std::set<FoldSpan>& folds);
void fold_collect_stmt(const ASTStmt* statement, std::set<FoldSpan>& folds);
void fold_collect_decl(const ASTDecl* declaration, std::set<FoldSpan>& folds);

void fold_collect_expr(const ASTExpr* expression, std::set<FoldSpan>& folds) {
    if (!expression) return;
    if (expression->type == EXPR_MATCH) {
        // Prefer the parser-retained closing-`}` span so match folds include
        // the terminator line (same contract as the TypeScript AST folder).
        Location end = expression->as.match.end_location;
        const bool have_closing_end = end.line > 0;
        fold_collect_expr(expression->as.match.subject, folds);
        for (std::size_t i = 0; i < expression->as.match.arm_count; ++i) {
            const ASTMatchArm& arm = expression->as.match.arms[i];
            if (arm.is_block) {
                if (!have_closing_end) {
                    const Location arm_end = fold_stmt_end(arm.body);
                    if (arm_end.line > end.line) end = arm_end;
                }
                fold_collect_stmt(arm.body, folds);
            } else {
                if (!have_closing_end && arm.value && arm.value->location.line > end.line) {
                    end = arm.value->location;
                }
                fold_collect_expr(arm.value, folds);
            }
        }
        if (end.line == 0) end = expression->location;
        fold_add_span(folds, expression->location, end);
        return;
    }
    if (expression->type == EXPR_LAMBDA) {
        if (expression->as.lambda.body_block) {
            fold_collect_stmt(expression->as.lambda.body_block, folds);
        } else {
            fold_collect_expr(expression->as.lambda.body_expr, folds);
        }
        return;
    }
}

void fold_collect_stmt(const ASTStmt* statement, std::set<FoldSpan>& folds) {
    if (!statement) return;
    switch (statement->type) {
        case STMT_BLOCK:
        case STMT_IF:
        case STMT_WHILE:
        case STMT_FOR:
        case STMT_FOR_IN:
        case STMT_TRY:
        case STMT_COMPTIME:
            fold_add_span(folds, statement->location, fold_stmt_end(statement));
            break;
        default:
            break;
    }
    switch (statement->type) {
        case STMT_BLOCK:
            for (std::size_t i = 0; i < statement->as.block.count; ++i) {
                fold_collect_stmt(statement->as.block.statements[i], folds);
            }
            break;
        case STMT_IF:
            fold_collect_expr(statement->as.if_stmt.condition, folds);
            fold_collect_stmt(statement->as.if_stmt.then_branch, folds);
            fold_collect_stmt(statement->as.if_stmt.else_branch, folds);
            break;
        case STMT_WHILE:
            fold_collect_expr(statement->as.while_stmt.condition, folds);
            fold_collect_stmt(statement->as.while_stmt.body, folds);
            break;
        case STMT_FOR:
            fold_collect_stmt(statement->as.for_stmt.init, folds);
            fold_collect_expr(statement->as.for_stmt.condition, folds);
            fold_collect_expr(statement->as.for_stmt.increment, folds);
            fold_collect_stmt(statement->as.for_stmt.body, folds);
            break;
        case STMT_FOR_IN:
            fold_collect_expr(statement->as.for_in.iterable, folds);
            fold_collect_expr(statement->as.for_in.range_end, folds);
            fold_collect_stmt(statement->as.for_in.body, folds);
            break;
        case STMT_TRY:
            fold_collect_stmt(statement->as.try_catch.try_body, folds);
            for (std::size_t i = 0; i < statement->as.try_catch.catch_count; ++i) {
                fold_collect_stmt(statement->as.try_catch.catch_clauses[i].body, folds);
            }
            fold_collect_stmt(statement->as.try_catch.finally_body, folds);
            break;
        case STMT_COMPTIME:
            fold_collect_stmt(statement->as.comptime.body, folds);
            break;
        case STMT_DEFER:
            fold_collect_stmt(statement->as.defer_stmt.stmt, folds);
            break;
        case STMT_EXPRESSION:
            fold_collect_expr(statement->as.expression.expr, folds);
            break;
        case STMT_DECL:
            fold_collect_decl(statement->as.decl_stmt.decl, folds);
            break;
        case STMT_RETURN:
            fold_collect_expr(statement->as.return_stmt.value, folds);
            break;
        case STMT_THROW:
            fold_collect_expr(statement->as.throw_stmt.value, folds);
            break;
        default:
            break;
    }
}

void fold_collect_decl(const ASTDecl* declaration, std::set<FoldSpan>& folds) {
    if (!declaration) return;
    switch (declaration->type) {
        case DECL_FUNCTION:
            fold_collect_stmt(declaration->as.func.body, folds);
            break;
        case DECL_MACRO:
            fold_collect_stmt(declaration->as.macro.body, folds);
            break;
        case DECL_STRUCT:
            for (std::size_t i = 0; i < declaration->as.struct_decl.method_count; ++i) {
                fold_collect_decl(declaration->as.struct_decl.methods[i], folds);
            }
            for (std::size_t i = 0; i < declaration->as.struct_decl.accessor_count; ++i) {
                fold_collect_stmt(declaration->as.struct_decl.accessors[i].body, folds);
            }
            break;
        case DECL_IMPL:
            for (std::size_t i = 0; i < declaration->as.impl.method_count; ++i) {
                fold_collect_decl(declaration->as.impl.methods[i], folds);
            }
            break;
        default:
            break;
    }
}

void fold_collect_program(const ASTProgram* program, std::set<FoldSpan>& folds) {
    if (!program) return;
    for (std::size_t i = 0; i < program->decl_count; ++i) {
        fold_collect_decl(program->declarations[i], folds);
    }
    for (std::size_t i = 0; i < program->stmt_count; ++i) {
        fold_collect_stmt(program->statements[i], folds);
    }
}

class VjLanguageServer {
public:
    int run() {
        std::deque<std::string> pending;
        std::mutex queue_mutex;
        std::condition_variable queue_ready;
        bool reader_done = false;
        std::thread worker([&] {
            while (true) {
                std::string body;
                {
                    std::unique_lock lock(queue_mutex);
                    queue_ready.wait(lock, [&] { return reader_done || !pending.empty(); });
                    if (pending.empty()) {
                        if (reader_done) return;
                        continue;
                    }
                    body = std::move(pending.front());
                    pending.pop_front();
                }
                handle(body);
                if (exit_requested_) return;
            }
        });

        std::string body;
        while (read_frame(body)) {
            const std::string method = message_method(body);
            if (method == "$/cancelRequest") {
                record_cancellation(body);
                continue;
            }
            {
                std::lock_guard lock(queue_mutex);
                pending.push_back(std::move(body));
            }
            queue_ready.notify_one();
            if (method == "exit") break;
        }
        {
            std::lock_guard lock(queue_mutex);
            reader_done = true;
        }
        queue_ready.notify_one();
        worker.join();
        return shutdown_received_ && !initialization_failed_ ? 0 : 1;
    }

private:
    std::map<std::string, Document> documents_;
    std::map<std::string, std::string> installed_stdlib_modules_;
    mutable std::mutex cancellation_mutex_;
    std::set<std::string> cancelled_requests_;
    std::string active_request_id_;
    std::string active_snapshot_uri_;
    std::uint64_t active_snapshot_generation_ = 0;
    std::uint64_t active_snapshot_fingerprint_ = 0;
    bool active_snapshot_tracked_ = false;
    bool shutdown_received_ = false;
    bool exit_requested_ = false;
    bool initialization_failed_ = false;

    static std::string message_method(std::string_view body) {
        yyjson_doc* doc = yyjson_read(body.data(), body.size(), 0);
        if (!doc) return {};
        yyjson_val* root = yyjson_doc_get_root(doc);
        const char* method = root && yyjson_is_obj(root) ? string_value(root, "method") : nullptr;
        const std::string result = method ? method : "";
        yyjson_doc_free(doc);
        return result;
    }

    void record_cancellation(std::string_view body) {
        yyjson_doc* doc = yyjson_read(body.data(), body.size(), 0);
        if (!doc) return;
        yyjson_val* root = yyjson_doc_get_root(doc);
        yyjson_val* params = root && yyjson_is_obj(root) ? yyjson_obj_get(root, "params") : nullptr;
        yyjson_val* value = params && yyjson_is_obj(params) ? yyjson_obj_get(params, "id") : nullptr;
        const RequestId id = request_id_value(value);
        if (id.present) {
            std::lock_guard lock(cancellation_mutex_);
            cancelled_requests_.insert(id.raw);
        }
        yyjson_doc_free(doc);
    }

    bool begin_request(const RequestId& id) {
        if (!id.present) return true;
        std::lock_guard lock(cancellation_mutex_);
        if (cancelled_requests_.erase(id.raw) != 0) {
            write_error(id, -32800, "Request cancelled");
            return false;
        }
        active_request_id_ = id.raw;
        return true;
    }

    static void fingerprint_add(std::uint64_t& hash, std::string_view value) {
        for (const unsigned char byte : value) {
            hash ^= byte;
            hash *= 1099511628211ull;
        }
    }

    std::uint64_t snapshot_fingerprint() const {
        std::uint64_t hash = 1469598103934665603ull;
        for (const auto& [uri, document] : documents_) {
            fingerprint_add(hash, uri);
            fingerprint_add(hash, std::to_string(document.generation));
            fingerprint_add(hash, std::to_string(document.version));
            fingerprint_add(hash, std::to_string(document.text.size()));
        }
        return hash;
    }

    void capture_request_snapshot(yyjson_val* params, const RequestId& id) {
        active_snapshot_uri_.clear();
        active_snapshot_generation_ = 0;
        active_snapshot_fingerprint_ = 0;
        active_snapshot_tracked_ = false;
        if (!id.present) return;
        active_snapshot_fingerprint_ = snapshot_fingerprint();
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return;
        active_snapshot_uri_ = uri;
        const auto it = documents_.find(active_snapshot_uri_);
        if (it != documents_.end()) {
            active_snapshot_generation_ = it->second.generation;
            active_snapshot_tracked_ = true;
        }
    }

    bool active_snapshot_changed() const {
        if (active_snapshot_uri_.empty()) {
            return active_snapshot_fingerprint_ != 0 &&
                   active_snapshot_fingerprint_ != snapshot_fingerprint();
        }
        if (!active_snapshot_tracked_) return false;
        const auto it = documents_.find(active_snapshot_uri_);
        return it == documents_.end() || it->second.generation != active_snapshot_generation_;
    }

    bool active_request_cancelled() const {
        std::lock_guard lock(cancellation_mutex_);
        return !active_request_id_.empty() && cancelled_requests_.contains(active_request_id_);
    }

    void finish_request() {
        std::lock_guard lock(cancellation_mutex_);
        active_request_id_.clear();
        active_snapshot_uri_.clear();
        active_snapshot_generation_ = 0;
        active_snapshot_fingerprint_ = 0;
        active_snapshot_tracked_ = false;
    }

    void respond_request(const RequestId& id, std::string_view result) {
        if (id.present && active_request_cancelled()) {
            write_error(id, -32800, "Request cancelled");
            std::lock_guard lock(cancellation_mutex_);
            cancelled_requests_.erase(id.raw);
            active_request_id_.clear();
            active_snapshot_uri_.clear();
            active_snapshot_generation_ = 0;
            active_snapshot_fingerprint_ = 0;
            active_snapshot_tracked_ = false;
            return;
        }
        if (id.present && active_snapshot_changed()) {
            write_error(id, -32802, "Request result superseded by a newer document snapshot");
            finish_request();
            return;
        }
        write_response(id, result);
        finish_request();
    }

    std::size_t workspace_text_bytes() const {
        std::size_t total = 0;
        for (const auto& entry : documents_) {
            if (entry.second.text.size() > kMaxWorkspaceBytes - total) {
                return kMaxWorkspaceBytes;
            }
            total += entry.second.text.size();
        }
        return total;
    }

    bool can_store_document(const std::string& uri, std::size_t text_size) const {
        const auto existing = documents_.find(uri);
        if (existing == documents_.end() && documents_.size() >= kMaxWorkspaceDocuments) {
            return false;
        }
        const std::size_t old_size = existing == documents_.end() ? 0 : existing->second.text.size();
        const std::size_t current = workspace_text_bytes();
        if (current < old_size) return false;
        return text_size <= kMaxWorkspaceBytes - (current - old_size);
    }

    void publish_resource_diagnostic(const std::string& uri, std::int64_t version) {
        write_notification("textDocument/publishDiagnostics",
                           "{\"uri\":" + json_string(uri) +
                           ",\"version\":" + std::to_string(version) +
                           ",\"diagnostics\":[{\"range\":{\"start\":{\"line\":0,\"character\":0},\"end\":{\"line\":0,\"character\":1}},\"severity\":1,\"source\":\"vjls/resource\",\"message\":\"Document or workspace size limit exceeded\"}]}" );
    }

    static bool disk_source_exceeds_limit(std::string_view uri) {
        const std::string path = uri_to_source_path(uri);
        if (path.empty()) return false;
        std::ifstream source(path, std::ios::binary);
        if (!source) return false;
        source.seekg(0, std::ios::end);
        const std::streamoff size = source.tellg();
        return size < 0 || static_cast<std::uintmax_t>(size) > kMaxDocumentBytes;
    }

    void handle(std::string_view body) {
        yyjson_doc* doc = yyjson_read(body.data(), body.size(), 0);
        if (!doc) {
            write_error(RequestId{}, -32700, "Parse error");
            return;
        }
        yyjson_val* root = yyjson_doc_get_root(doc);
        if (!root || !yyjson_is_obj(root)) {
            yyjson_doc_free(doc);
            write_error(RequestId{}, -32600, "Invalid Request");
            return;
        }

        RequestId id = request_id(root);
        const char* method = string_value(root, "method");
        if (!method) {
            yyjson_doc_free(doc);
            write_error(id, -32600, "Invalid Request");
            return;
        }
        yyjson_val* params = yyjson_obj_get(root, "params");
        dispatch(method, params, id);
        yyjson_doc_free(doc);
    }

    void load_installed_stdlib(const char* root) {
        if (!root || !std::filesystem::path(root).is_absolute()) return;
        std::error_code error;
        const auto directory = std::filesystem::path(root) / "std";
        for (std::filesystem::directory_iterator entry(directory, error), end;
             !error && entry != end; entry.increment(error)) {
            const auto& file = entry->path();
            if (file.extension() != ".vj" || !entry->is_regular_file(error)) continue;
            const std::string name = file.stem().string();
            const std::string uri = "file://" + file.generic_string();
            installed_stdlib_modules_.emplace(name, uri);
        }
    }

    std::string resolve_import_uri(std::string_view uri, std::string_view module) const {
        if (module.starts_with("std.") || module.starts_with("std/")) {
            const auto found = installed_stdlib_modules_.find(std::string(module.substr(4)));
            if (found != installed_stdlib_modules_.end()) return found->second;
        }
        return resolve_relative_uri(uri, module);
    }

    void dispatch(std::string_view method, yyjson_val* params, const RequestId& id) {
        if (!begin_request(id)) return;
        capture_request_snapshot(params, id);
        if (method == "initialize") {
            yyjson_val* options = nested_object(params, "initializationOptions");
            const char* requested_server = options ? string_value(options, "nativeServer") : nullptr;
            const char* requested_grammar = options ? string_value(options, "grammarVersion") : nullptr;
            const char* requested_language = options ? string_value(options, "languageVersion") : nullptr;
            const char* requested_parser = options ? string_value(options, "parserVersion") : nullptr;
            const std::int64_t requested_server_schema = options ?
                integer_value(options, "serverSchemaVersion", -1) : -1;
            const std::int64_t requested_ast_schema = options ?
                integer_value(options, "astSchemaVersion", -1) : -1;
            const std::int64_t requested_semantic_index = options ?
                integer_value(options, "semanticIndexVersion", -1) : -1;
            const std::int64_t requested_workflow_ir = options ?
                integer_value(options, "workflowIrVersion", -1) : -1;
            if ((requested_server && std::string_view(requested_server) != "vjls") ||
                (requested_grammar && std::string_view(requested_grammar) != kGrammarVersion) ||
                (requested_language && std::string_view(requested_language) != VJ_VERSION_STRING) ||
                (requested_parser && std::string_view(requested_parser) != kParserVersion) ||
                (requested_server_schema >= 0 && requested_server_schema != VJ_LSP_SERVER_SCHEMA_VERSION) ||
                (requested_ast_schema >= 0 && requested_ast_schema != VJ_AST_SCHEMA_VERSION) ||
                (requested_semantic_index >= 0 && requested_semantic_index != VJ_SEMANTIC_INDEX_VERSION) ||
                (requested_workflow_ir >= 0 && requested_workflow_ir != VJ_WORKFLOW_IR_ABI_VERSION)) {
                initialization_failed_ = true;
                write_error(id, -32001, "Incompatible VJ language-server contract");
                finish_request();
                return;
            }
            load_installed_stdlib(options ? string_value(options, "installedStdlibRoot") : nullptr);
            respond_request(id,
                           "{\"serverInfo\":{\"name\":\"vjls\",\"version\":\"" +
                               std::string(kServerVersion) + "\"," +
                               server_identity_json() + "},\"capabilities\":{"
                               "\"textDocumentSync\":1,\"documentSymbolProvider\":true,"
                               "\"completionProvider\":{\"resolveProvider\":true,\"triggerCharacters\":[\".\",\":\"]},"
                               "\"signatureHelpProvider\":{\"triggerCharacters\":[\"(\",\",\"]},"
                               "\"hoverProvider\":true,\"workspaceSymbolProvider\":true,"
                               "\"definitionProvider\":true,\"typeDefinitionProvider\":true,"
                               "\"implementationProvider\":true,\"referencesProvider\":true,"
                               "\"renameProvider\":{\"prepareProvider\":true},"
                               "\"documentHighlightProvider\":true,"
                               "\"documentLinkProvider\":{\"resolveProvider\":false},"
                               "\"linkedEditingRangeProvider\":true,"
                               "\"inlayHintProvider\":true,"
                               "\"typeHierarchyProvider\":true,"
                               "\"codeLensProvider\":{\"resolveProvider\":false},"
                               "\"callHierarchyProvider\":true,"
                               "\"selectionRangeProvider\":true,"
                               "\"codeActionProvider\":{\"codeActionKinds\":[\"quickfix\",\"refactor.extract\",\"source\",\"source.organizeImports\"]},"
                               "\"foldingRangeProvider\":true,"
                               "\"semanticTokensProvider\":{\"legend\":{\"tokenTypes\":[\"namespace\",\"type\",\"class\",\"enum\",\"interface\",\"struct\",\"typeParameter\",\"parameter\",\"variable\",\"property\",\"enumMember\",\"function\",\"method\",\"macro\",\"keyword\",\"modifier\",\"comment\",\"string\",\"number\",\"regexp\",\"operator\"],\"tokenModifiers\":[\"declaration\",\"definition\",\"readonly\",\"static\",\"deprecated\",\"abstract\",\"async\",\"modification\",\"documentation\",\"defaultLibrary\"]},\"full\":true},"
                               "\"documentFormattingProvider\":true}}" );
            return;
        }
        if (method == "initialized") return;
        if (method == "shutdown") {
            shutdown_received_ = true;
            respond_request(id, "null");
            return;
        }
        if (method == "exit") {
            exit_requested_ = true;
            return;
        }
        if (method == "textDocument/didOpen") {
            did_open(params);
            return;
        }
        if (method == "textDocument/didChange") {
            did_change(params);
            return;
        }
        if (method == "textDocument/didClose") {
            did_close(params);
            return;
        }
        if (method == "workspace/didChangeWatchedFiles") {
            did_change_watched_files(params);
            return;
        }
        if (method == "textDocument/documentSymbol") {
            respond_request(id, document_symbols(params));
            return;
        }
        if (method == "textDocument/completion") {
            respond_request(id, completion(params));
            return;
        }
        if (method == "completionItem/resolve") {
            respond_request(id, completion_resolve(params));
            return;
        }
        if (method == "textDocument/signatureHelp") {
            respond_request(id, signature_help(params));
            return;
        }
        if (method == "textDocument/hover") {
            respond_request(id, hover(params));
            return;
        }
        if (method == "textDocument/definition") {
            respond_request(id, definition(params));
            return;
        }
        if (method == "textDocument/typeDefinition") {
            respond_request(id, type_definition(params));
            return;
        }
        if (method == "textDocument/implementation") {
            respond_request(id, implementation(params));
            return;
        }
        if (method == "textDocument/references") {
            respond_request(id, references(params));
            return;
        }
        if (method == "textDocument/documentHighlight") {
            respond_request(id, document_highlights(params));
            return;
        }
        if (method == "textDocument/documentLink") {
            respond_request(id, document_links(params));
            return;
        }
        if (method == "textDocument/linkedEditingRange") {
            respond_request(id, linked_editing_ranges(params));
            return;
        }
        if (method == "textDocument/inlayHint") {
            respond_request(id, inlay_hints(params));
            return;
        }
        if (method == "textDocument/prepareTypeHierarchy") {
            respond_request(id, prepare_type_hierarchy(params));
            return;
        }
        if (method == "typeHierarchy/supertypes") {
            respond_request(id, type_hierarchy_supertypes(params));
            return;
        }
        if (method == "typeHierarchy/subtypes") {
            respond_request(id, type_hierarchy_subtypes(params));
            return;
        }
        if (method == "textDocument/codeLens") {
            respond_request(id, code_lenses(params));
            return;
        }
        if (method == "textDocument/prepareRename") {
            respond_request(id, prepare_rename(params));
            return;
        }
        if (method == "textDocument/rename") {
            respond_request(id, rename(params));
            return;
        }
        if (method == "textDocument/prepareCallHierarchy") {
            respond_request(id, prepare_call_hierarchy(params));
            return;
        }
        if (method == "callHierarchy/incomingCalls") {
            respond_request(id, incoming_call_hierarchy(params));
            return;
        }
        if (method == "callHierarchy/outgoingCalls") {
            respond_request(id, outgoing_call_hierarchy(params));
            return;
        }
        if (method == "textDocument/selectionRange") {
            respond_request(id, selection_ranges(params));
            return;
        }
        if (method == "textDocument/codeAction") {
            respond_request(id, code_actions(params));
            return;
        }
        if (method == "textDocument/foldingRange") {
            respond_request(id, folding_ranges(params));
            return;
        }
        if (method == "textDocument/semanticTokens/full") {
            respond_request(id, semantic_tokens(params));
            return;
        }
        if (method == "workspace/symbol") {
            respond_request(id, workspace_symbols(params));
            return;
        }
        if (method == "textDocument/formatting") {
            respond_request(id, format_document(params));
            return;
        }
        if (id.present) {
            write_error(id, -32601, "Method not found");
            finish_request();
        }
    }

    static std::string symbol_name(const char* name, std::size_t length) {
        return name && length ? std::string(name, length) : std::string();
    }

    static Location end_location(const Location& start, const Location& end) {
        return end.line == 0 ? start : end;
    }

    static int symbol_kind(ASTDeclType type) {
        switch (type) {
            case DECL_FUNCTION: return 12;    // Function
            case DECL_STRUCT: return 23;      // Struct
            case DECL_ENUM: return 10;        // Enum
            case DECL_INTERFACE: return 11;   // Interface
            case DECL_IMPL: return 23;        // Struct-like implementation scope
            case DECL_MACRO: return 12;        // Function-like macro
            case DECL_MODULE: return 2;        // Module
            case DECL_TYPE_ALIAS: return 5;    // Class/type container
            case DECL_VARIABLE: return 13;     // Variable
            case DECL_DESTRUCTURE: return 13;
            case DECL_IMPORT: return 2;
            case DECL_EXPORT: return 2;
        }
        return 13;
    }

    static std::string type_text(const ASTTypeExpr* type) {
        if (!type) return "any";
        switch (type->kind) {
            case AST_TYPE_PRIMITIVE:
            case AST_TYPE_NAMED:
            case AST_TYPE_GENERIC_PARAM:
                return source_name(type->as.named.name, type->as.named.length);
            case AST_TYPE_APPLIED: {
                std::string result = type_text(type->as.applied.base) + "<";
                for (std::size_t i = 0; i < type->as.applied.arg_count; ++i) {
                    if (i) result += ", ";
                    result += type_text(type->as.applied.type_args[i]);
                }
                return result + ">";
            }
            case AST_TYPE_ARRAY:
                return "[" + type_text(type->as.array.element_type) + "]";
            case AST_TYPE_FUNCTION: {
                std::string result = "(";
                for (std::size_t i = 0; i < type->as.function.param_count; ++i) {
                    if (i) result += ", ";
                    result += type_text(type->as.function.param_types[i]);
                }
                return result + ") -> " + type_text(type->as.function.return_type);
            }
            case AST_TYPE_NULLABLE:
                return type_text(type->as.nullable.inner) + "?";
            case AST_TYPE_UNION: {
                std::string result;
                for (std::size_t i = 0; i < type->as.union_type.member_count; ++i) {
                    if (i) result += " | ";
                    result += type_text(type->as.union_type.members[i]);
                }
                return result;
            }
            case AST_TYPE_POINTER:
                return "*" + type_text(type->as.pointer.pointee);
            case AST_TYPE_REFERENCE:
                return "&" + type_text(type->as.pointer.pointee);
        }
        return "any";
    }

    static std::string parameter_text(const ASTParam& parameter) {
        std::string result = source_name(parameter.name, parameter.name_length);
        if (parameter.type_name && parameter.type_name_length) {
            result += ": ";
            result += source_name(parameter.type_name, parameter.type_name_length);
        } else if (parameter.type_expr) {
            result += ": ";
            result += type_text(parameter.type_expr);
        }
        if (parameter.is_variadic) result = "..." + result;
        if (parameter.default_expr) result += " = …";
        return result;
    }

    static void collect_function_signatures(ASTDecl* declaration,
                                             std::vector<FunctionSignature>& output) {
        if (!declaration) return;
        if (declaration->type == DECL_FUNCTION) {
            FunctionSignature signature;
            signature.name = source_name(declaration->as.func.name,
                                         declaration->as.func.name_length);
            signature.location = declaration->location;
            signature.generic_parameters = generic_parameter_names(
                declaration->as.func.type_params, declaration->as.func.type_param_count);
            signature.generic_parameter_labels = generic_parameter_labels(
                declaration->as.func.type_params, declaration->as.func.type_param_count);
            signature.return_type = declaration->as.func.return_type_expr
                                        ? type_expression_name(declaration->as.func.return_type_expr)
                                        : source_name(declaration->as.func.return_type,
                                                      declaration->as.func.return_type_length);
            signature.min_arity = declaration->as.func.param_count;
            signature.max_arity = declaration->as.func.is_variadic
                                      ? std::numeric_limits<std::size_t>::max()
                                      : declaration->as.func.param_count;
            for (std::size_t i = 0; i < declaration->as.func.param_count; ++i) {
                if (declaration->as.func.params[i].default_expr &&
                    signature.min_arity == declaration->as.func.param_count) {
                    signature.min_arity = i;
                }
                signature.parameter_types.push_back(parameter_type_name(declaration->as.func.params[i]));
                signature.parameters.push_back(parameter_text(declaration->as.func.params[i]));
            }
            if (!signature.name.empty()) output.push_back(std::move(signature));
            return;
        }
        if (declaration->type == DECL_MACRO) {
            FunctionSignature signature;
            signature.name = source_name(declaration->as.macro.name,
                                         declaration->as.macro.name_length);
            signature.location = declaration->location;
            signature.return_type = "void";
            signature.min_arity = declaration->as.macro.param_count;
            signature.max_arity = declaration->as.macro.param_count > 0 &&
                                          declaration->as.macro.params[declaration->as.macro.param_count - 1].is_variadic
                                      ? std::numeric_limits<std::size_t>::max()
                                      : declaration->as.macro.param_count;
            for (std::size_t i = 0; i < declaration->as.macro.param_count; ++i) {
                if (declaration->as.macro.params[i].default_expr &&
                    signature.min_arity == declaration->as.macro.param_count) {
                    signature.min_arity = i;
                }
                signature.parameter_types.push_back(parameter_type_name(declaration->as.macro.params[i]));
                signature.parameters.push_back(parameter_text(declaration->as.macro.params[i]));
            }
            if (!signature.name.empty()) output.push_back(std::move(signature));
            return;
        }
        if (declaration->type == DECL_STRUCT) {
            for (std::size_t i = 0; i < declaration->as.struct_decl.method_count; ++i) {
                collect_function_signatures(declaration->as.struct_decl.methods[i], output);
            }
        } else if (declaration->type == DECL_IMPL) {
            for (std::size_t i = 0; i < declaration->as.impl.method_count; ++i) {
                collect_function_signatures(declaration->as.impl.methods[i], output);
            }
        } else if (declaration->type == DECL_MODULE) {
            for (std::size_t i = 0; i < declaration->as.module.decl_count; ++i) {
                collect_function_signatures(declaration->as.module.declarations[i], output);
            }
        } else if (declaration->type == DECL_EXPORT && declaration->as.export_decl &&
                   declaration->as.export_decl->kind == EXPORT_DECLARATION) {
            collect_function_signatures(declaration->as.export_decl->as.decl.declaration, output);
        }
    }

    static void collect_implementations(ASTDecl* declaration,
                                         std::vector<ImplementationBinding>& output) {
        if (!declaration) return;
        if (declaration->type == DECL_IMPL) {
            const std::string name = source_name(declaration->as.impl.type_name,
                                                 declaration->as.impl.type_name_length);
            const std::string interface_name = source_name(
                declaration->as.impl.interface_name, declaration->as.impl.interface_name_length);
            if (!name.empty()) {
                output.push_back({name, interface_name, {}, declaration->location});
                for (std::size_t i = 0; i < declaration->as.impl.method_count; ++i) {
                    ASTDecl* method = declaration->as.impl.methods[i];
                    if (!method || method->type != DECL_FUNCTION) continue;
                    output.push_back({name, interface_name,
                                      source_name(method->as.func.name,
                                                  method->as.func.name_length),
                                      method->location});
                }
            }
            return;
        }
        if (declaration->type == DECL_MODULE) {
            for (std::size_t i = 0; i < declaration->as.module.decl_count; ++i) {
                collect_implementations(declaration->as.module.declarations[i], output);
            }
        } else if (declaration->type == DECL_EXPORT && declaration->as.export_decl &&
                   declaration->as.export_decl->kind == EXPORT_DECLARATION) {
            collect_implementations(declaration->as.export_decl->as.decl.declaration, output);
        }
    }

    static void collect_declaration_symbols(ASTDecl* declaration,
                                            std::vector<DocumentSymbol>& output) {
        if (!declaration) return;
        DocumentSymbol symbol;
        symbol.kind = symbol_kind(declaration->type);
        symbol.start = declaration->location;
        symbol.end = end_location(declaration->location, declaration->end_location);

        switch (declaration->type) {
            case DECL_VARIABLE:
                symbol.name = symbol_name(declaration->as.var.name, declaration->as.var.name_length);
                break;
            case DECL_FUNCTION:
                symbol.name = symbol_name(declaration->as.func.name, declaration->as.func.name_length);
                break;
            case DECL_STRUCT:
                symbol.name = symbol_name(declaration->as.struct_decl.name,
                                          declaration->as.struct_decl.name_length);
                for (std::size_t i = 0; i < declaration->as.struct_decl.field_count; ++i) {
                    const ASTStructFieldDecl& field = declaration->as.struct_decl.fields[i];
                    DocumentSymbol child;
                    child.name = symbol_name(field.name, field.name_length);
                    child.kind = 8;  // Field
                    child.start = field.location;
                    child.end = field.location;
                    if (child.end.column > 0) child.end.column += child.name.size();
                    if (!child.name.empty()) symbol.children.push_back(std::move(child));
                }
                for (std::size_t i = 0; i < declaration->as.struct_decl.method_count; ++i) {
                    collect_declaration_symbols(declaration->as.struct_decl.methods[i], symbol.children);
                }
                break;
            case DECL_ENUM:
                symbol.name = symbol_name(declaration->as.enum_decl.name,
                                          declaration->as.enum_decl.name_length);
                break;
            case DECL_INTERFACE:
                symbol.name = symbol_name(declaration->as.interface_decl.name,
                                          declaration->as.interface_decl.name_length);
                for (std::size_t i = 0; i < declaration->as.interface_decl.method_count; ++i) {
                    const ASTInterfaceMethod& method = declaration->as.interface_decl.methods[i];
                    DocumentSymbol child;
                    child.name = symbol_name(method.name, method.name_length);
                    child.kind = 12;
                    child.start = method.location;
                    child.end = method.location;
                    if (child.end.column > 0) child.end.column += child.name.size();
                    if (!child.name.empty()) symbol.children.push_back(std::move(child));
                }
                break;
            case DECL_IMPL:
                symbol.name = symbol_name(declaration->as.impl.type_name,
                                          declaration->as.impl.type_name_length);
                for (std::size_t i = 0; i < declaration->as.impl.method_count; ++i) {
                    collect_declaration_symbols(declaration->as.impl.methods[i], symbol.children);
                }
                break;
            case DECL_MACRO:
                symbol.name = symbol_name(declaration->as.macro.name, declaration->as.macro.name_length);
                break;
            case DECL_MODULE:
                symbol.name = symbol_name(declaration->as.module.name,
                                          declaration->as.module.name_length);
                for (std::size_t i = 0; i < declaration->as.module.decl_count; ++i) {
                    collect_declaration_symbols(declaration->as.module.declarations[i], symbol.children);
                }
                break;
            case DECL_TYPE_ALIAS:
                symbol.name = symbol_name(declaration->as.type_alias.name,
                                          declaration->as.type_alias.name_length);
                break;
            case DECL_DESTRUCTURE:
                return;
            case DECL_IMPORT: {
                const VJImportDecl* import = declaration->as.import;
                if (!import) return;
                if (import->kind == IMPORT_NAMED) {
                    for (std::size_t i = 0; i < import->specifier_count; ++i) {
                        const VJImportSpecifier& specifier = import->specifiers[i];
                        DocumentSymbol imported;
                        imported.name = specifier.alias && specifier.alias_length > 0
                                             ? source_name(specifier.alias, specifier.alias_length)
                                             : source_name(specifier.name, specifier.name_length);
                        imported.kind = 9;  // Module/import binding
                        imported.start = declaration->location;
                        imported.end = declaration->location;
                        if (imported.end.column > 0) imported.end.column += imported.name.size();
                        if (!imported.name.empty()) output.push_back(std::move(imported));
                    }
                } else if (import->namespace_alias && import->namespace_alias_length > 0) {
                    DocumentSymbol imported;
                    imported.name = source_name(import->namespace_alias,
                                                import->namespace_alias_length);
                    imported.kind = 9;
                    imported.start = declaration->location;
                    imported.end = declaration->location;
                    imported.end.column += imported.name.size();
                    output.push_back(std::move(imported));
                }
                return;
            }
            case DECL_EXPORT:
                if (declaration->as.export_decl &&
                    declaration->as.export_decl->kind == EXPORT_DECLARATION &&
                    declaration->as.export_decl->as.decl.declaration) {
                    collect_declaration_symbols(declaration->as.export_decl->as.decl.declaration,
                                                output);
                }
                return;
        }
        if (!symbol.name.empty()) output.push_back(std::move(symbol));
    }

    static std::string symbol_json(const DocumentSymbol& symbol) {
        std::string result = "{\"name\":" + json_string(symbol.name) +
                             ",\"kind\":" + std::to_string(symbol.kind) +
                             ",\"range\":{\"start\":" +
                             position_json(symbol.start.line > 0 ? symbol.start.line - 1 : 0,
                                           symbol.start.column > 0 ? symbol.start.column - 1 : 0) +
                             ",\"end\":" +
                             position_json(symbol.end.line > 0 ? symbol.end.line - 1 : 0,
                                           symbol.end.column > 0 ? symbol.end.column - 1 : 0) +
                             "},\"selectionRange\":{\"start\":" +
                             position_json(symbol.start.line > 0 ? symbol.start.line - 1 : 0,
                                           symbol.start.column > 0 ? symbol.start.column - 1 : 0) +
                             ",\"end\":" +
                             position_json(symbol.end.line > 0 ? symbol.end.line - 1 : 0,
                                           symbol.end.column > 0 ? symbol.end.column - 1 : 0) + "}";
        if (!symbol.children.empty()) {
            result += ",\"children\":[";
            for (std::size_t i = 0; i < symbol.children.size(); ++i) {
                if (i) result += ',';
                result += symbol_json(symbol.children[i]);
            }
            result += ']';
        }
        return result + '}';
    }

    static std::string range_json(const Location& start, const Location& end) {
        return "{\"start\":" +
               position_json(start.line > 0 ? start.line - 1 : 0,
                             start.column > 0 ? start.column - 1 : 0) +
               ",\"end\":" +
               position_json(end.line > 0 ? end.line - 1 : 0,
                             end.column > 0 ? end.column - 1 : 0) + "}";
    }

    static std::string location_json(std::string_view uri, const Location& start,
                                     const Location& end) {
        return "{\"uri\":" + json_string(uri) + ",\"range\":" +
               range_json(start, end) + "}";
    }

    static std::string location_json(std::string_view uri, const Location& location) {
        return location_json(uri, location, location);
    }

    static std::string name_location_json(std::string_view uri, const Location& location,
                                          std::string_view name) {
        Location end = location;
        if (end.column > 0) end.column += name.size();
        return location_json(uri, location, end);
    }

    static void flatten_symbols(const std::vector<DocumentSymbol>& symbols,
                                std::vector<const DocumentSymbol*>& output) {
        for (const DocumentSymbol& symbol : symbols) {
            output.push_back(&symbol);
            flatten_symbols(symbol.children, output);
        }
    }

    static std::string lower_ascii(std::string value) {
        for (char& ch : value) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return value;
    }

    static const DocumentSymbol* find_symbol(const std::vector<DocumentSymbol>& symbols,
                                             std::string_view name) {
        for (const DocumentSymbol& symbol : symbols) {
            if (symbol.name == name) return &symbol;
            if (const DocumentSymbol* child = find_symbol(symbol.children, name)) return child;
        }
        return nullptr;
    }

    static std::string identifier_at(const std::string& text, std::size_t line,
                                     std::size_t character) {
        std::size_t offset = 0;
        for (std::size_t current = 0; current < line && offset < text.size(); ++current) {
            const std::size_t newline = text.find('\n', offset);
            if (newline == std::string::npos) return {};
            offset = newline + 1;
        }
        offset = std::min(offset + character, text.size());
        std::size_t start = offset;
        while (start > 0 && (std::isalnum(static_cast<unsigned char>(text[start - 1])) ||
                             text[start - 1] == '_')) {
            --start;
        }
        std::size_t end = offset;
        while (end < text.size() && (std::isalnum(static_cast<unsigned char>(text[end])) ||
                                     text[end] == '_')) {
            ++end;
        }
        return text.substr(start, end - start);
    }

    static bool location_contains(const Location& location, std::size_t line,
                                  std::size_t character, std::size_t length) {
        if (location.line == 0 || location.line - 1 != line || location.column == 0) return false;
        const std::size_t start = location.column - 1;
        return character >= start && character <= start + length;
    }

    static std::string symbol_id_at(const Document& document, std::string_view name,
                                    std::size_t line, std::size_t character) {
        std::string fallback;
        for (const SymbolOccurrence& occurrence : document.references) {
            if (occurrence.name == name && !occurrence.symbol_id.empty() &&
                location_contains(occurrence.location, line, character, occurrence.name.size())) {
                if (occurrence.symbol_id.find("#type=") != std::string::npos) {
                    return occurrence.symbol_id;
                }
                if (fallback.empty()) fallback = occurrence.symbol_id;
            }
        }
        if (!fallback.empty()) return fallback;
        for (const IndexedBinding& binding : document.bindings) {
            if (binding.name == name &&
                location_contains(binding.location, line, character, binding.name.size())) {
                return binding.symbol_id;
            }
        }
        for (const ImportBinding& import : document.imports) {
            if (import.local_name == name && !import.imported_name.empty()) {
                return import.target_uri + "#scope=0:" + import.imported_name;
            }
        }
        for (const IndexedBinding& binding : document.bindings) {
            if (binding.name == name && binding.symbol_id.find("#scope=0:") != std::string::npos) {
                return binding.symbol_id;
            }
        }
        return {};
    }

    static const IndexedBinding* find_binding_by_id(const Document& document,
                                                    std::string_view symbol_id) {
        for (const IndexedBinding& binding : document.bindings) {
            if (binding.symbol_id == symbol_id) return &binding;
        }
        return nullptr;
    }

    void collect_exported_type_metadata(
        std::string_view uri, std::string_view public_name,
        std::map<std::string, std::vector<FunctionBinding>>& functions,
        std::map<std::string, std::string>& members,
        std::vector<std::string>& parameters,
        std::set<std::string>& visited) const {
        const std::string visit_key = std::string(uri) + "#" + std::string(public_name);
        if (!visited.insert(visit_key).second) return;
        const auto document_it = documents_.find(std::string(uri));
        if (document_it == documents_.end()) return;
        const Document& document = document_it->second;
        const auto function_it = document.type_functions.find(std::string(public_name));
        if (function_it != document.type_functions.end()) {
            functions = function_it->second;
        }
        const auto member_it = document.type_member_types.find(std::string(public_name));
        if (member_it != document.type_member_types.end()) {
            members = member_it->second;
        }
        const auto parameter_it = document.type_generic_parameters.find(std::string(public_name));
        if (parameter_it != document.type_generic_parameters.end()) {
            parameters = parameter_it->second;
        }
        for (const ImportBinding& reexport : document.imports) {
            if (!reexport.is_reexport || reexport.target_uri.empty()) continue;
            // `export * as alias` is a module namespace, not a named flatten.
            if (!reexport.local_name.empty() && reexport.imported_name.empty()) continue;
            if (!reexport.local_name.empty() && reexport.local_name != public_name) continue;
            const std::string source_name = reexport.imported_name.empty()
                                                ? std::string(public_name)
                                                : reexport.imported_name;
            collect_exported_type_metadata(reexport.target_uri, source_name, functions, members,
                                           parameters, visited);
            if (!functions.empty() || !members.empty() || !parameters.empty()) return;
        }
    }

    static const char* symbol_kind_name(int kind) {
        switch (kind) {
            case 2: return "module";
            case 5: return "type";
            case 10: return "enum";
            case 11: return "interface";
            case 12: return "function";
            case 23: return "struct";
            default: return "value";
        }
    }

    std::vector<DocumentSymbol> parse_symbols(const Document& document) {
        if (document.indexed) return document.symbols;
        std::vector<DocumentSymbol> symbols;
        Arena* arena = arena_create(1024 * 1024);
        if (!arena) return symbols;
        vj::parser::ParserSession* parser =
            vj::parser::ParserSession::create(document.text.c_str(), arena);
        if (!parser) {
            arena_destroy(arena);
            return symbols;
        }
        parser->set_suppress_diagnostics(true);
        parser->set_editor_member_recovery(true);
        ASTProgram* program = parser->parse_program();
        // Index recovered declarations even when the snapshot still has syntax
        // errors (for example a trailing `receiver.` during completion).
        if (program) {
            for (std::size_t i = 0; i < program->decl_count; ++i) {
                collect_declaration_symbols(program->declarations[i], symbols);
            }
        }
        vj::parser::ParserSession::destroy(parser);
        arena_destroy(arena);
        return symbols;
    }

    void collect_exported_function_signatures(
        std::string_view uri, std::string_view public_name,
        std::vector<const FunctionSignature*>& output,
        std::set<std::string>& visited) const {
        const std::string visit_key = std::string(uri) + "#" + std::string(public_name);
        if (!visited.insert(visit_key).second) return;
        const auto document_it = documents_.find(std::string(uri));
        if (document_it == documents_.end()) return;
        const Document& document = document_it->second;
        for (const FunctionSignature& signature : document.signatures) {
            if (signature.name == public_name) output.push_back(&signature);
        }
        for (const ImportBinding& reexport : document.imports) {
            if (!reexport.is_reexport || reexport.target_uri.empty()) continue;
            // `export * as alias` is a module namespace, not a named flatten.
            if (!reexport.local_name.empty() && reexport.imported_name.empty()) continue;
            if (!reexport.local_name.empty() && reexport.local_name != public_name) continue;
            const std::string source_name = reexport.imported_name.empty()
                                                ? std::string(public_name)
                                                : reexport.imported_name;
            collect_exported_function_signatures(reexport.target_uri, source_name, output,
                                                 visited);
        }
    }

    // Resolve the origin module URI for a module-namespace import:
    // `import * as alias from "..."` / `import alias from "..."` (empty imported_name),
    // or `import { ns } from "./barrel"` where barrel has `export * as ns from "..."`.
    std::string resolve_module_namespace_uri(const ImportBinding& import) const {
        if (import.local_name.empty() || import.target_uri.empty() || import.is_reexport) {
            return {};
        }
        if (import.imported_name.empty()) return import.target_uri;
        const auto barrel = documents_.find(import.target_uri);
        if (barrel == documents_.end()) return {};
        for (const ImportBinding& reexport : barrel->second.imports) {
            if (!reexport.is_reexport) continue;
            if (reexport.local_name != import.imported_name) continue;
            if (!reexport.imported_name.empty()) continue;
            return reexport.target_uri;
        }
        return {};
    }

    std::vector<const FunctionSignature*> exported_function_signatures(
        std::string_view uri, std::string_view public_name) const {
        std::vector<const FunctionSignature*> result;
        std::set<std::string> visited;
        collect_exported_function_signatures(uri, public_name, result, visited);
        return result;
    }

    std::string workspace_type_function_symbol(
        std::string_view owner, std::string_view name, std::size_t argument_count,
        const std::vector<std::string>& argument_types,
        const std::vector<std::string>& explicit_type_arguments,
        std::string_view receiver_type = {},
        std::size_t inheritance_depth = 0) const {
        if (inheritance_depth > 32) return {};
        const FunctionBinding* best = nullptr;
        int best_score = -1;
        bool ambiguous = false;
        for (const auto& entry : documents_) {
            const Document& document = entry.second;
            if (document.ambiguous_type_functions.contains(std::string(owner) + ":" +
                                                           std::string(name))) {
                continue;
            }
            const auto owner_it = document.type_functions.find(std::string(owner));
            if (owner_it == document.type_functions.end()) continue;
            const auto method_it = owner_it->second.find(std::string(name));
            if (method_it == owner_it->second.end()) continue;
            for (const FunctionBinding& method : method_it->second) {
                if (argument_count < method.min_arity ||
                    (method.max_arity != std::numeric_limits<std::size_t>::max() &&
                     argument_count > method.max_arity)) {
                    continue;
                }
                const int score = function_binding_score(method, argument_types,
                                                         explicit_type_arguments, receiver_type);
                if (score > best_score) {
                    best = &method;
                    best_score = score;
                    ambiguous = false;
                } else if (score == best_score && best &&
                           best->symbol_id != method.symbol_id) {
                    ambiguous = true;
                }
            }
        }
        if (best && !ambiguous) return best->symbol_id;
        if (ambiguous) return {};

        const std::string owner_name(owner);
        for (const auto& [document_uri, document] : documents_) {
            const auto bases = document.interface_bases.find(owner_name);
            if (bases == document.interface_bases.end()) continue;
            for (const std::string& base_name : bases->second) {
                std::string resolved_owner = base_name;
                const std::string* target_uri = nullptr;
                for (const ImportBinding& import : document.imports) {
                    if (import.local_name == base_name && !import.imported_name.empty()) {
                        resolved_owner = import.imported_name;
                        target_uri = &import.target_uri;
                        break;
                    }
                }
                if (target_uri && documents_.find(*target_uri) == documents_.end()) continue;
                const std::string inherited = workspace_type_function_symbol(
                    resolved_owner, name, argument_count, argument_types,
                    explicit_type_arguments, receiver_type, inheritance_depth + 1);
                if (!inherited.empty()) return inherited;
            }
        }
        return {};
    }

    void load_analysis_documents(VJModuleLoader* loader, std::string_view uri,
                                 const std::string& source_path, const ASTProgram* program) {
        if (!loader || !program) return;
        for (const auto& [candidate_uri, candidate] : documents_) {
            if (candidate_uri == uri) continue;
            const bool is_installed_declaration = std::ranges::any_of(
                installed_stdlib_modules_, [&](const auto& entry) {
                    return entry.second == candidate_uri;
                });
            if (!candidate.open && !is_installed_declaration) continue;
            const std::string candidate_path = uri_to_source_path(candidate_uri);
            (void)module_loader_load_source(loader, candidate.text.c_str(),
                                            candidate.text.size(), candidate_path.c_str());
        }
        for (std::size_t i = 0; i < program->import_count; ++i) {
            const VJImportDecl* import = program->imports[i];
            if (!import || !import->module_path) continue;
            const std::string spelling(import->module_path, import->module_path_length);
            const std::string target = resolve_import_uri(uri, spelling);
            if (target.empty() || !documents_.contains(target)) continue;
            const std::string target_path = uri_to_source_path(target);
            (void)module_loader_bind_cached_import(loader, spelling.c_str(), source_path.c_str(),
                                                    target_path.c_str());
        }
    }

    void reindex_document(std::string_view uri, Document& document) {
        document.symbols.clear();
        document.bindings.clear();
        document.references.clear();
        document.inlay_hints.clear();
        document.imports.clear();
        document.signatures.clear();
        document.calls.clear();
        document.type_functions.clear();
        document.type_member_types.clear();
        document.type_generic_parameters.clear();
        document.interface_bases.clear();
        document.ambiguous_type_functions.clear();
        document.implementations.clear();
        document.has_rejected_import = false;
        document.rejected_import_location = {};
        document.has_resource_rejection = false;
        document.resource_rejection_location = {};
        document.indexed = false;

        Arena* arena = arena_create(1024 * 1024);
        if (!arena) return;
        vj::parser::ParserSession* parser =
            vj::parser::ParserSession::create(document.text.c_str(), arena);
        if (!parser) {
            arena_destroy(arena);
            return;
        }
        parser->set_suppress_diagnostics(true);
        parser->set_editor_member_recovery(true);
        ASTProgram* program = parser->parse_program();
        // Keep indexing a recovered AST when syntax errors remain. Editors
        // commonly request completion/hover on incomplete member access
        // (`leaf.`), and dropping the whole snapshot loses bindings/types.
        if (program) {
            // Populate production semantic types once per snapshot so
            // inferred member access uses the compiler's type owner rather
            // than a display-name heuristic.
            bool inferred_safe = true;
            for (std::size_t import_index = 0; import_index < program->import_count;
                 ++import_index) {
                const VJImportDecl* import = program->imports[import_index];
                if (!import || !import->module_path) continue;
                const std::string_view module(import->module_path, import->module_path_length);
                const std::string target_uri = resolve_import_uri(uri, module);
                if (!target_uri.empty() && (module.starts_with("std.") || module.starts_with("std/"))) {
                    // Index the installed declaration before resolving uses in the importing buffer.
                    (void)ensure_disk_document(target_uri);
                }
                if (!target_uri.empty() && disk_source_exceeds_limit(target_uri)) {
                    inferred_safe = false;
                    break;
                }
            }
            TypeContext inferred_context{};
            // The production semantic pass is required for inferred member
            // owners only. Avoid loading the full workspace for documents
            // that contain no member access; this keeps large plain-source
            // indexing bounded without weakening member identity semantics.
            if (inferred_safe && needs_inferred_semantics(program) &&
                type_context_init(&inferred_context, arena)) {
                SemanticConfig inferred_config = semantic_config_default();
                inferred_config.show_all_errors = false;
                SemanticAnalyzer* inferred_analyzer =
                    semantic_analyzer_create(&inferred_config, &inferred_context, arena);
                if (inferred_analyzer) {
                    (void)semantic_register_builtins(inferred_analyzer);
                    const std::string source_path = uri_to_source_path(uri);
                    inferred_analyzer->source_path = source_path.c_str();
                    VJModuleLoader* module_loader =
                        static_cast<VJModuleLoader*>(inferred_analyzer->module_loader);
                    load_analysis_documents(module_loader, uri, source_path, program);
                    (void)semantic_analyze(inferred_analyzer, program);
                    semantic_analyzer_destroy(inferred_analyzer);
                }
                type_context_destroy(&inferred_context);
            }
            for (std::size_t i = 0; i < program->decl_count; ++i) {
                collect_declaration_symbols(program->declarations[i], document.symbols);
                collect_function_signatures(program->declarations[i], document.signatures);
                collect_implementations(program->declarations[i], document.implementations);
            }
            for (std::size_t i = 0; i < program->import_count; ++i) {
                const VJImportDecl* import = program->imports[i];
                if (!import || !import->module_path) continue;
                const std::string target_uri = resolve_import_uri(
                    uri, std::string_view(import->module_path, import->module_path_length));
                if (target_uri.empty()) {
                    if (import->module_path[0] == '.') {
                        document.has_rejected_import = true;
                        document.rejected_import_location = import->location;
                    }
                    continue;
                }
                if (import->kind == IMPORT_NAMED) {
                    for (std::size_t j = 0; j < import->specifier_count; ++j) {
                        const VJImportSpecifier& specifier = import->specifiers[j];
                        const std::string imported = symbol_name(specifier.name, specifier.name_length);
                        const std::string local = specifier.alias && specifier.alias_length > 0
                                                       ? symbol_name(specifier.alias, specifier.alias_length)
                                                       : imported;
                        if (!local.empty() && !imported.empty()) {
                            document.imports.push_back({local, imported, target_uri, import->location});
                        }
                    }
                } else if (import->kind == IMPORT_NAMESPACE && import->namespace_alias) {
                    document.imports.push_back({
                        symbol_name(import->namespace_alias, import->namespace_alias_length),
                        {}, target_uri, import->location});
                } else if (import->kind == IMPORT_MODULE_ALIAS && import->specifier_count > 0) {
                    const VJImportSpecifier& specifier = import->specifiers[0];
                    const std::string local = symbol_name(specifier.alias, specifier.alias_length);
                    if (!local.empty()) document.imports.push_back({local, {}, target_uri, import->location});
                } else {
                    document.imports.push_back({{}, {}, target_uri, import->location});
                }
            }
            for (std::size_t i = 0; i < program->export_count; ++i) {
                const VJExportDecl* export_decl = program->exports[i];
                if (!export_decl) continue;
                const char* from_module = nullptr;
                std::size_t from_module_length = 0;
                if (export_decl->kind == EXPORT_NAMED && export_decl->as.named.from_module) {
                    from_module = export_decl->as.named.from_module;
                    from_module_length = export_decl->as.named.from_module_length;
                } else if ((export_decl->kind == EXPORT_ALL ||
                            export_decl->kind == EXPORT_ALL_AS) &&
                           export_decl->as.reexport.from_module) {
                    from_module = export_decl->as.reexport.from_module;
                    from_module_length = export_decl->as.reexport.from_module_length;
                } else {
                    continue;
                }
                const std::string target_uri =
                    resolve_relative_uri(uri, std::string_view(from_module, from_module_length));
                if (target_uri.empty()) continue;
                if (export_decl->kind == EXPORT_ALL) {
                    document.imports.push_back({{}, {}, target_uri, export_decl->location, true});
                    continue;
                }
                if (export_decl->kind == EXPORT_ALL_AS && export_decl->as.reexport.alias) {
                    // `export * as alias from "..."` binds a module namespace, not a flatten.
                    document.imports.push_back({
                        symbol_name(export_decl->as.reexport.alias,
                                    export_decl->as.reexport.alias_length),
                        {}, target_uri, export_decl->location, true});
                    continue;
                }
                for (std::size_t j = 0; j < export_decl->as.named.specifier_count; ++j) {
                    const VJExportSpecifier& specifier = export_decl->as.named.specifiers[j];
                    const std::string imported =
                        symbol_name(specifier.name, specifier.name_length);
                    const std::string public_name = specifier.alias && specifier.alias_length > 0
                                                        ? symbol_name(specifier.alias,
                                                                      specifier.alias_length)
                                                        : imported;
                    if (!public_name.empty() && !imported.empty()) {
                        document.imports.push_back({public_name, imported, target_uri,
                                                    export_decl->location, true});
                    }
                }
            }
            IdentityContext identity;
            identity.uri = std::string(uri);
            identity.text = document.text;
            identity.scopes.push_back({"0", {}, {}, {}});
            for (std::size_t i = 0; i < program->decl_count; ++i) {
                collect_type_members(program->declarations[i], identity);
                collect_type_functions(program->declarations[i], identity);
            }
            for (const ImportBinding& import : document.imports) {
                if (import.imported_name.empty()) continue;
                const auto imported_document = documents_.find(import.target_uri);
                if (imported_document == documents_.end()) continue;
                const std::string imported_id = import.target_uri + "#scope=0:" + import.imported_name;
                if (const IndexedBinding* binding = find_binding_by_id(imported_document->second, imported_id);
                    binding && !binding->type_name.empty()) {
                    identity.scopes.front().types[import.local_name] = binding->type_name;
                }
                std::map<std::string, std::vector<FunctionBinding>> exported_functions;
                std::map<std::string, std::string> exported_members;
                std::vector<std::string> exported_parameters;
                std::set<std::string> visited_exports;
                collect_exported_type_metadata(import.target_uri, import.imported_name,
                                               exported_functions, exported_members,
                                               exported_parameters, visited_exports);
                if (!exported_functions.empty()) {
                    identity.type_functions[import.imported_name] = std::move(exported_functions);
                }
                if (!exported_members.empty()) {
                    identity.type_member_types[import.imported_name] = std::move(exported_members);
                }
                if (!exported_parameters.empty()) {
                    identity.type_generic_parameters[import.imported_name] =
                        std::move(exported_parameters);
                }
                const auto signatures = exported_function_signatures(
                    import.target_uri, import.imported_name);
                for (const FunctionSignature* signature : signatures) {
                    if (signature && !signature->return_type.empty()) {
                        identity.imported_function_return_types[import.local_name] =
                            signature->return_type;
                        break;
                    }
                }
            }
            for (const ImportBinding& import : document.imports) {
                const std::string module_uri = resolve_module_namespace_uri(import);
                if (module_uri.empty()) continue;
                const auto module = documents_.find(module_uri);
                if (module == documents_.end()) continue;
                for (const FunctionSignature& signature : module->second.signatures) {
                    if (signature.name.empty() || signature.return_type.empty()) continue;
                    identity.imported_function_return_types[import.local_name + "." +
                                                            signature.name] =
                        signature.return_type;
                }
            }
            collect_interface_inherited_functions(program->declarations, program->decl_count,
                                                  identity);
            document.type_functions = identity.type_functions;
            document.type_member_types = identity.type_member_types;
            document.type_generic_parameters = identity.type_generic_parameters;
            document.interface_bases = identity.interface_bases;
            document.ambiguous_type_functions = identity.ambiguous_type_functions;
            ASTVisitor visitor;
            ast_visitor_init(&visitor);
            visitor.order = AST_VISIT_BOTH;
            visitor.visit_decl = identity_visit_decl;
            visitor.visit_decl_post = identity_visit_decl_post;
            visitor.visit_expr = identity_visit_expr;
            visitor.visit_expr_post = identity_visit_expr_post;
            visitor.visit_call = identity_visit_call;
            visitor.visit_stmt = identity_visit_stmt;
            visitor.visit_stmt_post = identity_visit_stmt_post;
            visitor.visit_identifier = identity_visit_identifier;
            visitor.visit_pattern = identity_visit_pattern;
            (void)ast_visitor_visit_program(&visitor, program, &identity);
            document.bindings = std::move(identity.bindings);
            document.references = std::move(identity.references);
            document.inlay_hints = std::move(identity.inlay_hints);
            document.calls = std::move(identity.calls);
            // Imported identifiers are outside the local identity scope. Resolve
            // those occurrences to the exported module symbol so workspace-wide
            // reference features (including code lenses) see the same graph as
            // definition/rename.
            for (SymbolOccurrence& occurrence : document.references) {
                if (!occurrence.symbol_id.empty()) continue;
                for (const ImportBinding& import : document.imports) {
                    if (import.local_name == occurrence.name &&
                        !import.imported_name.empty()) {
                        occurrence.symbol_id = import.target_uri + "#scope=0:" +
                                               import.imported_name;
                        break;
                    }
                }
            }
            for (IndexedBinding& binding : document.bindings) {
                binding.location = find_binding_name_location(document.text, binding.name,
                                                               binding.location);
            }
            for (InlayHint& hint : document.inlay_hints) {
                hint.location = find_binding_name_location(document.text, hint.name,
                                                            hint.location);
            }
            for (FunctionSignature& signature : document.signatures) {
                for (const IndexedBinding& binding : document.bindings) {
                    if (binding.name == signature.name &&
                        binding.location.line == signature.location.line) {
                        signature.symbol_id = binding.symbol_id;
                        break;
                    }
                }
            }
            for (CallBinding& call : document.calls) {
                if (!call.callee_symbol_id.empty()) continue;
                const std::size_t dot = call.callee_name.find('.');
                if (dot == std::string::npos) {
                    const FunctionSignature* best_signature = nullptr;
                    int best_score = -1;
                    for (const FunctionSignature& signature : document.signatures) {
                        if (signature.name == call.callee_name &&
                            call.argument_count >= signature.min_arity &&
                            (signature.max_arity == std::numeric_limits<std::size_t>::max() ||
                             call.argument_count <= signature.max_arity) &&
                            !signature.symbol_id.empty()) {
                            const int score = function_signature_score(
                                signature, call.argument_types, call.explicit_type_arguments);
                            if (score > best_score) {
                                best_signature = &signature;
                                best_score = score;
                            }
                        }
                    }
                    if (best_signature) call.callee_symbol_id = best_signature->symbol_id;
                    if (call.callee_symbol_id.empty()) {
                        for (const ImportBinding& import : document.imports) {
                            if (import.local_name == call.callee_name &&
                                !import.imported_name.empty()) {
                                const auto imported = documents_.find(import.target_uri);
                                if (imported == documents_.end()) continue;
                                const FunctionSignature* imported_best = nullptr;
                                int imported_score = -1;
                                const auto candidates = exported_function_signatures(
                                    import.target_uri, import.imported_name);
                                for (const FunctionSignature* signature : candidates) {
                                    if (signature && call.argument_count >= signature->min_arity &&
                                        (signature->max_arity == std::numeric_limits<std::size_t>::max() ||
                                         call.argument_count <= signature->max_arity) &&
                                        !signature->symbol_id.empty()) {
                                        const int score = function_signature_score(
                                            *signature, call.argument_types,
                                            call.explicit_type_arguments);
                                        if (score > imported_score) {
                                            imported_best = signature;
                                            imported_score = score;
                                        }
                                    }
                                }
                                if (imported_best) call.callee_symbol_id = imported_best->symbol_id;
                                if (call.callee_symbol_id.empty()) {
                                    call.callee_symbol_id = import.target_uri + "#scope=0:" +
                                                            import.imported_name;
                                }
                                break;
                            }
                        }
                    }
                } else {
                    const std::string alias = call.callee_name.substr(0, dot);
                    const std::string member = call.callee_name.substr(dot + 1);
                    for (const ImportBinding& import : document.imports) {
                        if (import.local_name != alias) continue;
                        const std::string module_uri = resolve_module_namespace_uri(import);
                        if (module_uri.empty()) continue;
                        const auto imported = documents_.find(module_uri);
                        if (imported == documents_.end()) continue;
                        const FunctionSignature* imported_best = nullptr;
                        int imported_score = -1;
                        const auto candidates = exported_function_signatures(module_uri, member);
                        for (const FunctionSignature* signature : candidates) {
                            if (signature && call.argument_count >= signature->min_arity &&
                                (signature->max_arity == std::numeric_limits<std::size_t>::max() ||
                                 call.argument_count <= signature->max_arity) &&
                                !signature->symbol_id.empty()) {
                                const int score = function_signature_score(
                                    *signature, call.argument_types,
                                    call.explicit_type_arguments);
                                if (score > imported_score) {
                                    imported_best = signature;
                                    imported_score = score;
                                }
                            }
                        }
                        if (imported_best) call.callee_symbol_id = imported_best->symbol_id;
                        if (!call.callee_symbol_id.empty()) break;
                    }
                }
            }
            for (CallBinding& call : document.calls) {
                if (!call.ambiguous && call.callee_symbol_id.empty() && !call.receiver_type.empty()) {
                    const std::size_t dot = call.callee_name.find_last_of('.');
                    if (dot != std::string::npos) {
                        call.callee_symbol_id = workspace_type_function_symbol(
                            call.receiver_type, call.callee_name.substr(dot + 1),
                            call.argument_count, call.argument_types,
                            call.explicit_type_arguments, call.receiver_type);
                    }
                }
            }
            for (const CallBinding& call : document.calls) {
                if (call.callee_symbol_id.empty() && !call.ambiguous) continue;
                const std::size_t separator = call.callee_name.find_last_of(".:");
                const std::string callee_name = separator == std::string::npos
                                                    ? call.callee_name
                                                    : call.callee_name.substr(separator + 1);
                bool indexed = false;
                for (SymbolOccurrence& occurrence : document.references) {
                    if (occurrence.name == callee_name &&
                        occurrence.location.line == call.location.line &&
                        occurrence.location.column == call.location.column) {
                        indexed = true;
                        const std::string receiver_owner = type_owner_name(call.receiver_type);
                        if (call.receiver_is_call && !receiver_owner.empty() &&
                            document.type_functions.contains(receiver_owner) &&
                            occurrence.symbol_id.find("#type=" + receiver_owner + ":") !=
                                std::string::npos) {
                            continue;
                        }
                        occurrence.symbol_id = call.callee_symbol_id;
                    }
                }
                // A qualified import may resolve without a receiver-type reference.
                if (!indexed && !call.ambiguous && separator != std::string::npos &&
                    !call.callee_symbol_id.starts_with(uri) &&
                    call.callee_symbol_id.find("#scope=") != std::string::npos) {
                    document.references.push_back({callee_name, call.location, call.callee_symbol_id});
                }
            }
            for (SymbolOccurrence& occurrence : document.references) {
                if (!occurrence.symbol_id.empty()) continue;
                for (const ImportBinding& binding : document.imports) {
                    if (binding.local_name == occurrence.name && !binding.imported_name.empty()) {
                        occurrence.symbol_id = binding.target_uri + "#scope=0:" +
                                               binding.imported_name;
                        break;
                    }
                }
            }
            document.indexed = true;
        }
        vj::parser::ParserSession::destroy(parser);
        arena_destroy(arena);
    }

    bool ensure_disk_document(const std::string& uri) {
        const auto existing = documents_.find(uri);
        if (existing != documents_.end()) {
            if (existing->second.open || existing->second.from_disk) return true;
        }
        const std::string path = uri_to_source_path(uri);
        if (path.empty()) return false;
        std::ifstream source(path, std::ios::binary);
        if (!source) return false;
        source.seekg(0, std::ios::end);
        const std::streamoff file_size = source.tellg();
        if (file_size < 0 || static_cast<std::uintmax_t>(file_size) > kMaxDocumentBytes) {
            publish_resource_diagnostic(uri, 0);
            return false;
        }
        source.seekg(0, std::ios::beg);
        std::ostringstream contents;
        contents << source.rdbuf();
        if (!source.good() && !source.eof()) return false;
        if (!can_store_document(uri, contents.str().size())) {
            publish_resource_diagnostic(uri, 0);
            return false;
        }

        Document& document = documents_[uri];
        const std::uint64_t next_generation = document.generation + 1;
        document.text = contents.str();
        document.version = 0;
        document.generation = next_generation == 0 ? 1 : next_generation;
        document.open = false;
        document.from_disk = true;
        reindex_document(uri, document);
        std::vector<std::pair<std::string, Location>> imports;
        for (const ImportBinding& binding : document.imports) {
            if (!binding.target_uri.empty()) imports.push_back({binding.target_uri, binding.location});
        }
        for (const auto& [target_uri, location] : imports) {
            if (!ensure_disk_document(target_uri) && disk_source_exceeds_limit(target_uri)) {
                document.has_resource_rejection = true;
                document.resource_rejection_location = location;
            }
        }
        return true;
    }

    void ensure_import_documents(const std::string& uri) {
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return;
        std::vector<std::pair<std::string, Location>> imports;
        for (const ImportBinding& binding : it->second.imports) {
            if (!binding.target_uri.empty()) imports.push_back({binding.target_uri, binding.location});
        }
        for (const auto& [target_uri, location] : imports) {
            if (!ensure_disk_document(target_uri) && disk_source_exceeds_limit(target_uri)) {
                it->second.has_resource_rejection = true;
                it->second.resource_rejection_location = location;
            }
        }
    }

    static std::string completion_item(std::string_view label, int kind,
                                       std::string_view detail = {},
                                       std::string_view insert_text = {}) {
        std::string item = "{\"label\":" + json_string(label) +
                           ",\"kind\":" + std::to_string(kind);
        if (!detail.empty()) {
            item += ",\"detail\":" + json_string(detail);
        }
        const std::string_view insert = insert_text.empty() ? label : insert_text;
        item += ",\"insertText\":" + json_string(insert);
        item += ",\"data\":{\"label\":" + json_string(label) + "}}";
        return item;
    }

    static std::string method_completion_detail(const FunctionBinding& binding,
                                                std::string_view method_name) {
        std::string detail = "fn ";
        detail += method_name;
        detail += '(';
        std::size_t first = 0;
        if (!binding.parameter_names.empty() &&
            (binding.parameter_names.front() == "self" ||
             binding.parameter_names.front() == "Self")) {
            first = 1;
        }
        for (std::size_t index = first; index < binding.parameter_types.size(); ++index) {
            if (index > first) detail += ", ";
            if (index < binding.parameter_names.size() &&
                !binding.parameter_names[index].empty()) {
                detail += binding.parameter_names[index];
                detail += ": ";
            }
            detail += binding.parameter_types[index];
        }
        detail += ')';
        if (!binding.return_type.empty()) {
            detail += " -> ";
            detail += binding.return_type;
        }
        return detail;
    }

    std::optional<std::string> complete_installed_stdlib_path(std::string_view line) {
        const auto quote = line.find_last_of("\"'");
        if (quote == std::string_view::npos) return std::nullopt;
        const auto partial = line.substr(quote + 1);
        if (partial != "std" && !partial.starts_with("std.") && !partial.starts_with("std/")) {
            return std::nullopt;
        }
        auto before = line.substr(0, quote);
        const auto token_end = before.find_last_not_of(" \t");
        if (token_end == std::string_view::npos || token_end + 1 == before.size()) return std::nullopt;
        before = before.substr(0, token_end + 1);
        const auto token_start = before.find_last_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
        const auto keyword = before.substr(token_start == std::string_view::npos ? 0 : token_start + 1);
        if (keyword != "import" && keyword != "from") return std::nullopt;

        const auto prefix = partial.size() > 3 ? partial.substr(4) : std::string_view{};
        const std::string separator = partial.starts_with("std/") ? "/" : ".";
        std::string result = "{\"isIncomplete\":false,\"items\":[";
        bool first = true;
        for (const auto& [name, uri] : installed_stdlib_modules_) {
            if (!name.starts_with(prefix)) continue;
            const std::string label = "std" + separator + name;
            if (!first) result += ',';
            first = false;
            result += completion_item(label, 17, "stdlib/std/" + name + ".vj",
                                      label.substr(partial.size()));
        }
        return result + "]}";
    }

    std::string completion(yyjson_val* params) {
        if (active_request_cancelled()) return "[]";
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "null";
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return "null";

        yyjson_val* position = nested_object(params, "position");
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        std::size_t line_start = 0;
        for (std::size_t current = 0; current < line && line_start < it->second.text.size(); ++current) {
            const std::size_t newline = it->second.text.find('\n', line_start);
            if (newline == std::string::npos) {
                line_start = it->second.text.size();
                break;
            }
            line_start = newline + 1;
        }
        const std::size_t cursor = std::min(line_start + character, it->second.text.size());
        if (!installed_stdlib_modules_.empty()) {
            const auto prefix = std::string_view(it->second.text).substr(line_start, cursor - line_start);
            if (auto modules = complete_installed_stdlib_path(prefix)) return *modules;
        }
        // Member completion must be resolved from the receiver owner before
        // global keywords/symbols are appended. The native identity index
        // already records both fields and methods as #type=Owner:name.
        if (cursor > 0 && it->second.text[cursor - 1] == '.') {
            std::size_t object_end = cursor - 1;
            while (object_end > 0 && std::isspace(
                       static_cast<unsigned char>(it->second.text[object_end - 1]))) {
                --object_end;
            }
            std::size_t object_start = object_end;
            while (object_start > 0 &&
                   (std::isalnum(static_cast<unsigned char>(it->second.text[object_start - 1])) ||
                    it->second.text[object_start - 1] == '_' ||
                    it->second.text[object_start - 1] == '.' ||
                    it->second.text[object_start - 1] == '(' ||
                    it->second.text[object_start - 1] == ')' ||
                    it->second.text[object_start - 1] == '[' ||
                    it->second.text[object_start - 1] == ']' ||
                    it->second.text[object_start - 1] == '?')) {
                --object_start;
            }
            std::string object = it->second.text.substr(object_start, object_end - object_start);
            // `receiver?.` leaves a trailing `?` on the scraped receiver text.
            if (!object.empty() && object.back() == '?') {
                object.pop_back();
            }
            auto root_binding_type = [&]() -> std::string {
                const std::size_t dot = object.find('.');
                std::string root = object.substr(0, dot);
                const std::size_t index = root.find('[');
                if (index != std::string::npos) root = root.substr(0, index);
                if (!root.empty() && root.back() == '?') root.pop_back();
                const std::size_t call_open = root.find('(');
                if (call_open != std::string::npos && root.size() > call_open + 1 &&
                    root.back() == ')') {
                    const std::string function_name = root.substr(0, call_open);
                    std::size_t argument_count = 0;
                    bool has_argument = false;
                    std::size_t depth = 0;
                    for (std::size_t index = call_open + 1; index + 1 < root.size(); ++index) {
                        const char current = root[index];
                        if (current == '(' || current == '[' || current == '{') ++depth;
                        if (current == ')' || current == ']' || current == '}') {
                            if (depth > 0) --depth;
                        }
                        if (depth == 0 && current == ',') ++argument_count;
                        if (!std::isspace(static_cast<unsigned char>(current))) has_argument = true;
                    }
                    if (has_argument) ++argument_count;
                    for (const FunctionSignature& signature : it->second.signatures) {
                        if (signature.name == function_name &&
                            argument_count >= signature.min_arity &&
                            (signature.max_arity == std::numeric_limits<std::size_t>::max() ||
                             argument_count <= signature.max_arity) &&
                            !signature.return_type.empty()) {
                                return signature.return_type;
                            }
                        }
                    for (const ImportBinding& import : it->second.imports) {
                        if (import.local_name != function_name || import.imported_name.empty()) {
                            continue;
                        }
                        const auto imported = documents_.find(import.target_uri);
                        if (imported == documents_.end()) continue;
                        const auto candidates = exported_function_signatures(
                            import.target_uri, import.imported_name);
                        const FunctionSignature* best = nullptr;
                        for (const FunctionSignature* candidate : candidates) {
                            if (!candidate || argument_count < candidate->min_arity ||
                                (candidate->max_arity != std::numeric_limits<std::size_t>::max() &&
                                 argument_count > candidate->max_arity)) {
                                continue;
                            }
                            if (!best || candidate->symbol_id < best->symbol_id) best = candidate;
                        }
                        if (best && !best->return_type.empty()) return best->return_type;
                    }
                }
                // Prefer the binding that owns the receiver occurrence at the
                // cursor so match-arm subject shadows do not leak across arms.
                std::size_t root_line = line;
                std::size_t root_character = character;
                if (object_start <= cursor) {
                    std::size_t scan = 0;
                    std::size_t at_line = 0;
                    std::size_t line_begin = 0;
                    while (scan < object_start && scan < it->second.text.size()) {
                        if (it->second.text[scan] == '\n') {
                            ++at_line;
                            line_begin = scan + 1;
                        }
                        ++scan;
                    }
                    root_line = at_line;
                    root_character = object_start > line_begin ? object_start - line_begin : 0;
                    if (!root.empty()) {
                        root_character += root.size() > 0 ? root.size() - 1 : 0;
                    }
                }
                const std::string root_symbol =
                    symbol_id_at(it->second, root, root_line, root_character);
                if (const IndexedBinding* binding =
                        find_binding_by_id(it->second, root_symbol)) {
                    if (!binding->type_name.empty()) return binding->type_name;
                }
                for (auto binding = it->second.bindings.rbegin();
                     binding != it->second.bindings.rend(); ++binding) {
                    if (binding->name == root && !binding->type_name.empty()) {
                        return binding->type_name;
                    }
                }
                return {};
            };
            auto member_type = [&](std::string type_name, std::string_view member) {
                if (type_name.size() >= 2 && type_name.front() == '[' && type_name.back() == ']') {
                    type_name = type_name.substr(1, type_name.size() - 2);
                }
                if (!type_name.empty() && type_name.back() == '?') type_name.pop_back();
                const std::string owner = type_owner_name(type_name);
                const std::vector<std::string> arguments = type_application_arguments(type_name);
                for (const auto& [candidate_uri, candidate] : documents_) {
                    const auto members = candidate.type_member_types.find(owner);
                    if (members == candidate.type_member_types.end()) continue;
                    const auto field = members->second.find(std::string(member));
                    if (field == members->second.end()) continue;
                    std::map<std::string, std::string> substitutions;
                    const auto parameters = candidate.type_generic_parameters.find(owner);
                    if (parameters != candidate.type_generic_parameters.end()) {
                        for (std::size_t index = 0;
                             index < arguments.size() && index < parameters->second.size(); ++index) {
                            substitutions[parameters->second[index]] = arguments[index];
                        }
                    }
                    return substitute_type_parameters(field->second, substitutions);
                }
                return std::string();
            };
            // Module-namespace imports (`import * as ns` / named import of `export * as ns`)
            // are not typed receivers — complete exported symbols from the origin module
            // before structural member resolution.
            if (object.find('.') == std::string::npos &&
                object.find('(') == std::string::npos && object.find('[') == std::string::npos) {
                for (const ImportBinding& import : it->second.imports) {
                    if (import.local_name != object) continue;
                    const std::string module_uri = resolve_module_namespace_uri(import);
                    if (module_uri.empty()) continue;
                    (void)ensure_disk_document(module_uri);
                    const auto module = documents_.find(module_uri);
                    if (module == documents_.end()) break;
                    std::string members = "{\"isIncomplete\":false,\"items\":[";
                    bool first_member = true;
                    std::set<std::string> seen;
                    for (const FunctionSignature& signature : module->second.signatures) {
                        if (signature.name.empty() || signature.name.front() == '_') continue;
                        if (!seen.insert(signature.name).second) continue;
                        if (!first_member) members += ',';
                        first_member = false;
                        members += completion_item(signature.name, 3);  // Function
                    }
                    const std::vector<DocumentSymbol> symbols = parse_symbols(module->second);
                    std::vector<const DocumentSymbol*> flat;
                    flatten_symbols(symbols, flat);
                    for (const DocumentSymbol* symbol : flat) {
                        if (!symbol || symbol->name.empty() || symbol->name.front() == '_') {
                            continue;
                        }
                        if (!seen.insert(symbol->name).second) continue;
                        if (!first_member) members += ',';
                        first_member = false;
                        members += completion_item(symbol->name, symbol->kind);
                    }
                    return members + "]}";
                }
            }
            std::string owner = root_binding_type();
            if (!owner.empty()) {
                std::size_t start = object.find('.');
                while (start != std::string::npos) {
                    const std::size_t end = object.find('.', start + 1);
                    const std::string member = object.substr(
                        start + 1, end == std::string::npos ? std::string::npos : end - start - 1);
                    owner = member_type(owner, member);
                    if (owner.empty()) break;
                    start = end;
                }
            }
            if (owner.empty()) {
                for (const CallBinding& call : it->second.calls) {
                    if (call.callee_name.rfind(object + ".", 0) == 0 && !call.receiver_type.empty()) {
                        owner = call.receiver_type;
                        break;
                    }
                }
            }
            if (owner.empty()) owner = object;
            if (owner.size() >= 2 && owner.front() == '[' && owner.back() == ']') {
                owner = owner.substr(1, owner.size() - 2);
            }
            // `receiver?.` / `T?` members complete through the non-null owner.
            while (!owner.empty() && owner.back() == '?') {
                owner.pop_back();
            }
            // Keep applied forms (`BoxT<int>`) for field-detail substitution while
            // intersecting member names on the erased owner (`BoxT`).
            std::vector<std::string> applied_owners = split_top_level_union(owner);
            if (applied_owners.empty()) applied_owners.push_back(owner);
            std::map<std::string, std::string> applied_by_owner;
            std::vector<std::string> owners;
            for (std::string candidate_owner : applied_owners) {
                while (!candidate_owner.empty() && candidate_owner.back() == '?') {
                    candidate_owner.pop_back();
                }
                if (candidate_owner.empty()) continue;
                const std::string owner_name = type_owner_name(candidate_owner);
                if (owner_name.empty()) continue;
                if (applied_by_owner.emplace(owner_name, candidate_owner).second) {
                    owners.push_back(owner_name);
                }
            }
            std::sort(owners.begin(), owners.end());
            std::set<std::string> common_names;
            std::set<std::string> common_method_names;
            bool first_owner = true;
            auto collect_type_members =
                [&](const std::string& candidate_uri, const Document& document,
                    const std::string& candidate_owner, std::set<std::string>& names,
                    std::set<std::string>& methods) {
                    const std::string prefix = candidate_uri + "#type=" + candidate_owner + ":";
                    for (const IndexedBinding& binding : document.bindings) {
                        if (binding.symbol_id.rfind(prefix, 0) == 0) {
                            names.insert(binding.name);
                        }
                    }
                    const auto type_methods = document.type_functions.find(candidate_owner);
                    if (type_methods != document.type_functions.end()) {
                        for (const auto& [name, overloads] : type_methods->second) {
                            if (!overloads.empty()) {
                                names.insert(name);
                                methods.insert(name);
                            }
                        }
                    }
                };
            auto document_declares_type = [&](const Document& document,
                                              const std::string& candidate_owner) {
                std::vector<const DocumentSymbol*> flat;
                flatten_symbols(document.symbols, flat);
                for (const DocumentSymbol* symbol : flat) {
                    if (!symbol || symbol->name != candidate_owner) continue;
                    // Struct/class/interface/enum/type-alias declarations.
                    if (symbol->kind == 5 || symbol->kind == 10 || symbol->kind == 11 ||
                        symbol->kind == 23) {
                        return true;
                    }
                }
                return false;
            };
            for (const std::string& candidate_owner : owners) {
                std::set<std::string> candidate_names;
                std::set<std::string> candidate_methods;
                // When the active buffer declares the type, use only that surface
                // so same-named structs in other open buffers cannot pollute
                // completion. Imported receivers still merge workspace metadata.
                if (document_declares_type(it->second, candidate_owner)) {
                    collect_type_members(uri, it->second, candidate_owner, candidate_names,
                                         candidate_methods);
                } else {
                    for (const auto& [candidate_uri, document] : documents_) {
                        collect_type_members(candidate_uri, document, candidate_owner,
                                             candidate_names, candidate_methods);
                    }
                }
                if (first_owner) {
                    common_names = std::move(candidate_names);
                    common_method_names = std::move(candidate_methods);
                    first_owner = false;
                } else {
                    for (auto name_it = common_names.begin(); name_it != common_names.end();) {
                        if (!candidate_names.contains(*name_it)) {
                            name_it = common_names.erase(name_it);
                        } else {
                            ++name_it;
                        }
                    }
                    for (auto method_it = common_method_names.begin();
                         method_it != common_method_names.end();) {
                        if (!candidate_methods.contains(*method_it)) {
                            method_it = common_method_names.erase(method_it);
                        } else {
                            ++method_it;
                        }
                    }
                }
            }
            std::string members = "{\"isIncomplete\":false,\"items\":[";
            bool first_member = true;
            std::set<std::string> seen;
            auto append_members_from =
                [&](const std::string& candidate_uri, const Document& document) {
                    for (const std::string& candidate_owner : owners) {
                        for (const IndexedBinding& binding : document.bindings) {
                            const std::string prefix =
                                candidate_uri + "#type=" + candidate_owner + ":";
                            if (binding.symbol_id.rfind(prefix, 0) != 0 ||
                                !common_names.contains(binding.name) ||
                                common_method_names.contains(binding.name) ||
                                !seen.insert(binding.name).second) {
                                continue;
                            }
                            std::string field_type;
                            const auto type_members =
                                document.type_member_types.find(candidate_owner);
                            if (type_members != document.type_member_types.end()) {
                                const auto field =
                                    type_members->second.find(binding.name);
                                if (field != type_members->second.end()) {
                                    field_type = field->second;
                                    const auto applied_it =
                                        applied_by_owner.find(candidate_owner);
                                    if (applied_it != applied_by_owner.end()) {
                                        std::map<std::string, std::string> substitutions;
                                        const auto parameters =
                                            document.type_generic_parameters.find(
                                                candidate_owner);
                                        const std::vector<std::string> arguments =
                                            type_application_arguments(applied_it->second);
                                        if (parameters !=
                                            document.type_generic_parameters.end()) {
                                            for (std::size_t index = 0;
                                                 index < arguments.size() &&
                                                 index < parameters->second.size();
                                                 ++index) {
                                                substitutions[parameters->second[index]] =
                                                    arguments[index];
                                            }
                                        }
                                        field_type = substitute_type_parameters(
                                            field_type, substitutions);
                                    }
                                }
                            }
                            const std::string detail =
                                field_type.empty()
                                    ? object + "." + binding.name
                                    : object + "." + binding.name + ": " + field_type;
                            if (!first_member) members += ',';
                            first_member = false;
                            members += completion_item(binding.name, 5, detail, binding.name);
                        }
                        const auto methods = document.type_functions.find(candidate_owner);
                        if (methods == document.type_functions.end()) continue;
                        for (const auto& [name, overloads] : methods->second) {
                            if (overloads.empty() || !common_method_names.contains(name) ||
                                !seen.insert(name).second) {
                                continue;
                            }
                            const std::string detail =
                                method_completion_detail(overloads.front(), name);
                            if (!first_member) members += ',';
                            first_member = false;
                            members += completion_item(name, 2, detail, name);
                        }
                    }
                };
            append_members_from(uri, it->second);
            for (const auto& [candidate_uri, document] : documents_) {
                if (candidate_uri == uri) continue;
                append_members_from(candidate_uri, document);
            }
            return members + "]}";
        }

        static constexpr const char* keywords[] = {
            "let", "mut", "const", "func", "struct", "enum", "interface", "type",
            "if", "else", "while", "for", "in", "return", "async", "await",
            "parallel", "join", "choose", "retry", "timeout", "map", "reduce",
        };
        std::string result = "{\"isIncomplete\":false,\"items\":[";
        bool first = true;
        for (const char* keyword : keywords) {
            if (!first) result += ',';
            first = false;
            result += completion_item(keyword, 14);  // Keyword
        }
        const std::vector<DocumentSymbol> symbols = parse_symbols(it->second);
        std::vector<const DocumentSymbol*> flat;
        flatten_symbols(symbols, flat);
        for (const DocumentSymbol* symbol : flat) {
            if (!first) result += ',';
            first = false;
            result += completion_item(symbol->name, symbol->kind);
        }
        for (const ImportBinding& binding : it->second.imports) {
            if (binding.local_name.empty()) continue;
            if (!first) result += ',';
            first = false;
            result += completion_item(binding.local_name, 9);  // Module/import binding
        }
        return result + "]}";
    }

    std::string completion_resolve(yyjson_val* params) {
        if (!params || !yyjson_is_obj(params)) return "null";
        // TypeScript resolves CompletionItems as an identity operation. Preserve
        // client fields such as data, textEdit, sortText, and documentation.
        return json_value(params);
    }

    static std::size_t line_offset(const std::string& text, std::size_t line) {
        std::size_t offset = 0;
        for (std::size_t current = 0; current < line && offset < text.size(); ++current) {
            const std::size_t newline = text.find('\n', offset);
            if (newline == std::string::npos) return text.size();
            offset = newline + 1;
        }
        return offset;
    }

    static bool call_context(const std::string& text, std::size_t line,
                             std::size_t character, std::string& name,
                             std::size_t& active_parameter) {
        const std::size_t cursor = std::min(line_offset(text, line) + character, text.size());
        if (cursor == 0) return false;
        std::size_t open = std::string::npos;
        int depth = 0;
        for (std::size_t index = cursor; index-- > 0;) {
            const char current = text[index];
            if (current == ')') {
                ++depth;
            } else if (current == '(') {
                if (depth == 0) {
                    open = index;
                    break;
                }
                --depth;
            }
        }
        if (open == std::string::npos) return false;
        std::size_t end = open;
        while (end > 0 && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
        if (end > 0 && text[end - 1] == '>') {
            int angle_depth = 0;
            std::size_t cursor = end;
            while (cursor > 0) {
                const char current = text[cursor - 1];
                if (current == '>') {
                    ++angle_depth;
                } else if (current == '<') {
                    --angle_depth;
                    if (angle_depth == 0) {
                        end = cursor - 1;
                        break;
                    }
                }
                --cursor;
            }
            while (end > 0 && std::isspace(static_cast<unsigned char>(text[end - 1]))) --end;
        }
        const std::size_t name_end = end;
        while (end > 0 && (std::isalnum(static_cast<unsigned char>(text[end - 1])) ||
                           text[end - 1] == '_')) {
            --end;
        }
        if (end == name_end) return false;
        name = text.substr(end, name_end - end);

        active_parameter = 0;
        int nested = 0;
        bool in_string = false;
        char quote = 0;
        for (std::size_t index = open + 1; index < cursor; ++index) {
            const char current = text[index];
            if (in_string) {
                if (current == quote && (index == 0 || text[index - 1] != '\\')) {
                    in_string = false;
                }
                continue;
            }
            if (current == '"' || current == '\'') {
                in_string = true;
                quote = current;
            } else if (current == '(' || current == '[' || current == '{') {
                ++nested;
            } else if (current == ')' || current == ']' || current == '}') {
                if (nested > 0) --nested;
            } else if (current == ',' && nested == 0) {
                ++active_parameter;
            }
        }
        return true;
    }

    static std::string signature_json(
        const FunctionSignature& signature,
        const std::map<std::string, std::string>& substitutions = {}) {
        std::size_t first_parameter = 0;
        if (!signature.parameters.empty() && signature.parameters.front().rfind("self", 0) == 0) {
            first_parameter = 1;
        }
        std::string label = "fn " + signature.name;
        if (!signature.generic_parameters.empty()) {
            label += "<";
            for (std::size_t index = 0; index < signature.generic_parameters.size(); ++index) {
                if (index > 0) label += ", ";
                label += signature.generic_parameter_labels.empty()
                             ? signature.generic_parameters[index]
                             : signature.generic_parameter_labels[index];
            }
            label += ">";
        }
        label += "(";
        for (std::size_t i = first_parameter; i < signature.parameters.size(); ++i) {
            if (i != first_parameter) label += ", ";
            label += substitute_type_parameters(signature.parameters[i], substitutions);
        }
        label += ")";
        if (!signature.return_type.empty()) {
            label += " -> " + substitute_type_parameters(signature.return_type, substitutions);
        }
        // Match the TypeScript compatibility server: signature labels carry the
        // callable shape; do not invent placeholder documentation strings.
        std::string result = "{\"label\":" + json_string(label) + ",\"parameters\":[";
        for (std::size_t i = first_parameter; i < signature.parameters.size(); ++i) {
            if (i != first_parameter) result += ',';
            result += "{\"label\":" + json_string(signature.parameters[i]) + "}";
        }
        return result + "]}";
    }

    std::string signature_help(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "null";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        std::string name;
        std::size_t active_parameter = 0;
        if (!call_context(current->second.text, line, character, name, active_parameter)) {
            return "null";
        }
        std::vector<const FunctionSignature*> matches;
        for (const auto& [candidate_uri, document] : documents_) {
            for (const FunctionSignature& signature : document.signatures) {
                if (signature.name == name) matches.push_back(&signature);
            }
        }
        if (matches.empty()) return "null";
        std::map<std::string, std::string> substitutions;
        std::string selected_method_symbol;
        const std::string call_suffix = "." + name;
        for (const CallBinding& call : current->second.calls) {
            if (call.location.line != line + 1 ||
                call.callee_name.size() < call_suffix.size() ||
                call.callee_name.compare(call.callee_name.size() - call_suffix.size(),
                                         call_suffix.size(), call_suffix) != 0 ||
                call.receiver_type.empty()) {
                continue;
            }
            const std::string owner = type_owner_name(call.receiver_type);
            const auto owner_it = current->second.type_functions.find(owner);
            if (owner_it == current->second.type_functions.end()) continue;
            const auto method_it = owner_it->second.find(name);
            if (method_it == owner_it->second.end() || method_it->second.empty()) continue;
            const FunctionBinding* method = &method_it->second.front();
            if (!call.callee_symbol_id.empty()) {
                const auto exact = std::find_if(
                    method_it->second.begin(), method_it->second.end(),
                    [&call](const FunctionBinding& candidate) {
                        return candidate.symbol_id == call.callee_symbol_id;
                    });
                if (exact != method_it->second.end()) method = &*exact;
            }
            // Prefer the receiver-resolved method even when the call binding
            // lacks a callee symbol id; otherwise same-named methods from other
            // open documents leak into signature help.
            selected_method_symbol = method->symbol_id;
            const std::vector<std::string> arguments = type_application_arguments(call.receiver_type);
            for (std::size_t index = 0;
                 index < arguments.size() && index < method->owner_generic_parameters.size();
                 ++index) {
                substitutions[method->owner_generic_parameters[index]] = arguments[index];
            }
            break;
        }
        if (!selected_method_symbol.empty()) {
            std::vector<const FunctionSignature*> selected;
            for (const FunctionSignature* signature : matches) {
                if (signature->symbol_id == selected_method_symbol) selected.push_back(signature);
            }
            if (!selected.empty()) matches = std::move(selected);
        }
        std::string result = "{\"signatures\":[";
        for (std::size_t i = 0; i < matches.size(); ++i) {
            if (i) result += ',';
            result += signature_json(*matches[i], substitutions);
        }
        return result + "],\"activeSignature\":0,\"activeParameter\":" +
               std::to_string(active_parameter) + "}";
    }

    std::string hover(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "null";
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(it->second.text, line, character);
        if (name.empty()) return "null";
        const std::vector<DocumentSymbol> symbols = parse_symbols(it->second);
        if (const DocumentSymbol* type_symbol = find_symbol(symbols, name)) {
            if (type_symbol->kind == 5 || type_symbol->kind == 10 ||
                type_symbol->kind == 11 || type_symbol->kind == 23) {
                return "{\"contents\":{\"kind\":\"markdown\",\"value\":" +
                       json_string("```vj\n" +
                                   std::string(symbol_kind_name(type_symbol->kind)) + " " +
                                   type_symbol->name + "\n```") + "}}";
            }
        }
        const std::string symbol_id = symbol_id_at(it->second, name, line, character);
        if (!symbol_id.empty()) {
            const std::size_t type_marker = symbol_id.find("#type=");
            if (type_marker != std::string::npos) {
                const std::size_t owner_start = type_marker + 6;
                const std::size_t owner_separator = symbol_id.find(':', owner_start);
                if (owner_separator != std::string::npos) {
                    const std::string owner = symbol_id.substr(
                        owner_start, owner_separator - owner_start);
                    const std::size_t method_start = owner_separator + 1;
                    const std::size_t method_end = symbol_id.find('#', method_start);
                    const std::string method = symbol_id.substr(
                        method_start, method_end == std::string::npos
                                         ? std::string::npos
                                         : method_end - method_start);
                    for (const auto& [candidate_uri, document] : documents_) {
                        const auto owner_it = document.type_functions.find(owner);
                        if (owner_it == document.type_functions.end()) continue;
                        const auto method_it = owner_it->second.find(method);
                        if (method_it == owner_it->second.end() || method_it->second.empty()) continue;
                        const FunctionBinding& binding = method_it->second.front();
                        std::map<std::string, std::string> substitutions;
                        const std::string call_suffix = "." + method;
                        for (const CallBinding& call : it->second.calls) {
                            if (call.location.line != line + 1 ||
                                call.callee_name.size() < call_suffix.size() ||
                                call.callee_name.compare(
                                    call.callee_name.size() - call_suffix.size(),
                                    call_suffix.size(), call_suffix) != 0 ||
                                call.receiver_type.empty()) {
                                continue;
                            }
                            const std::vector<std::string> arguments =
                                type_application_arguments(call.receiver_type);
                            for (std::size_t index = 0;
                                 index < arguments.size() &&
                                 index < binding.owner_generic_parameters.size();
                                 ++index) {
                                substitutions[binding.owner_generic_parameters[index]] =
                                    arguments[index];
                            }
                            break;
                        }
                        std::string label = "fn " + method;
                        if (!binding.generic_parameters.empty()) {
                            label += "<";
                            for (std::size_t index = 0;
                                 index < binding.generic_parameters.size(); ++index) {
                                if (index > 0) label += ", ";
                                label += binding.generic_parameter_labels.empty()
                                             ? binding.generic_parameters[index]
                                             : binding.generic_parameter_labels[index];
                            }
                            label += ">";
                        }
                        label += "(";
                        std::size_t first_parameter = 0;
                        if (!binding.parameter_names.empty() &&
                            (binding.parameter_names.front() == "self" ||
                             binding.parameter_names.front() == "Self")) {
                            first_parameter = 1;
                        }
                        for (std::size_t index = first_parameter;
                             index < binding.parameter_types.size(); ++index) {
                            if (index > first_parameter) label += ", ";
                            if (index < binding.parameter_names.size() &&
                                !binding.parameter_names[index].empty()) {
                                label += binding.parameter_names[index] + ": ";
                            }
                            label += substitute_type_parameters(binding.parameter_types[index],
                                                                 substitutions);
                        }
                        label += ")";
                        if (!binding.return_type.empty()) {
                            label += " -> " +
                                     substitute_type_parameters(binding.return_type, substitutions);
                        }
                        return "{\"contents\":{\"kind\":\"markdown\",\"value\":" +
                               json_string("```vj\n" + label + "\n```") + "}}";
                    }
                }
            }
            for (const auto& entry : documents_) {
                const Document& document = entry.second;
                if (const IndexedBinding* binding = find_binding_by_id(document, symbol_id)) {
                    const std::string value = binding->type_name.empty()
                                                  ? std::string("value ") + binding->name
                                                  : binding->name + ": " + binding->type_name;
                    return "{\"contents\":{\"kind\":\"markdown\",\"value\":" +
                           json_string("```vj\n" + value + "\n```") + "}}";
                }
            }
        }
        const DocumentSymbol* symbol = find_symbol(symbols, name);
        if (!symbol) return "null";
        return "{\"contents\":{\"kind\":\"markdown\",\"value\":" +
               json_string(std::string(symbol_kind_name(symbol->kind)) + " " + symbol->name) + "}}";
    }

    std::string definition(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "null";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(current->second.text, line, character);
        if (name.empty()) return "null";

        const std::string symbol_id = symbol_id_at(current->second, name, line, character);
        if (!symbol_id.empty()) {
            const std::size_t type_marker = symbol_id.find("#type=");
            if (type_marker != std::string::npos) {
                const std::size_t owner_start = type_marker + 6;
                const std::size_t owner_separator = symbol_id.find(':', owner_start);
                if (owner_separator != std::string::npos) {
                    const std::string owner = symbol_id.substr(
                        owner_start, owner_separator - owner_start);
                    const std::size_t method_start = owner_separator + 1;
                    const std::size_t method_end = symbol_id.find('#', method_start);
                    const std::string method = symbol_id.substr(
                        method_start, method_end == std::string::npos
                                         ? std::string::npos
                                         : method_end - method_start);
                    bool interface_owner = false;
                    for (const auto& [candidate_uri, document] : documents_) {
                        std::vector<const DocumentSymbol*> flat;
                        flatten_symbols(document.symbols, flat);
                        for (const DocumentSymbol* symbol : flat) {
                            if (symbol && symbol->kind == 11 && symbol->name == owner) {
                                interface_owner = true;
                                break;
                            }
                        }
                        if (interface_owner) break;
                    }
                    bool direct_interface_receiver = false;
                    if (interface_owner) {
                        for (const CallBinding& call : current->second.calls) {
                            if (call.location.line != line + 1 ||
                                character + 1 < call.location.column ||
                                character + 1 >= call.location.column + method.size() ||
                                !call.receiver_is_call ||
                                type_owner_name(call.receiver_type) != owner) {
                                continue;
                            }
                            const std::size_t separator = call.callee_name.find_last_of(".:");
                            const std::string call_method = separator == std::string::npos
                                                                ? call.callee_name
                                                                : call.callee_name.substr(separator + 1);
                            if (call_method == method) {
                                direct_interface_receiver = true;
                                break;
                            }
                        }
                    }
                    if (direct_interface_receiver) {
                        for (const auto& [candidate_uri, document] : documents_) {
                            for (const ImplementationBinding& implementation :
                                 document.implementations) {
                                if (implementation.interface_name == owner &&
                                    implementation.method_name == method) {
                                    return name_location_json(candidate_uri,
                                                              implementation.location, name);
                                }
                            }
                        }
                    }
                }
            }
            for (const auto& [candidate_uri, document] : documents_) {
                const IndexedBinding* binding = find_binding_by_id(document, symbol_id);
                if (binding) {
                    return name_location_json(candidate_uri, binding->location, binding->name);
                }
            }
        }
        return "null";
    }

    std::string type_definition(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "null";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(current->second.text, line, character);
        if (name.empty()) return "null";
        const std::string requested_symbol = symbol_id_at(current->second, name, line, character);
        std::string inferred_owner;
        if (!requested_symbol.empty()) {
            for (const IndexedBinding& binding : current->second.bindings) {
                if (binding.symbol_id != requested_symbol || binding.type_name.empty()) continue;
                inferred_owner = type_owner_name(binding.type_name);
                break;
            }
        }
        if (inferred_owner.empty()) {
            for (const InlayHint& hint : current->second.inlay_hints) {
                if (hint.location.line != line + 1 ||
                    hint.label.rfind(": ", 0) != 0) continue;
                inferred_owner = type_owner_name(hint.label.substr(2));
                break;
            }
        }
        if (!inferred_owner.empty()) {
            std::string resolved_uri;
            const DocumentSymbol* target = find_type_symbol_for_reference(
                uri, inferred_owner, resolved_uri);
            if (!target) {
                for (const auto& [candidate_uri, document] : documents_) {
                    std::vector<const DocumentSymbol*> symbols;
                    flatten_symbols(document.symbols, symbols);
                    for (const DocumentSymbol* candidate : symbols) {
                        if (!candidate || !is_type_symbol(*candidate) ||
                            candidate->name != inferred_owner) continue;
                        resolved_uri = candidate_uri;
                        target = candidate;
                        break;
                    }
                    if (target) break;
                }
            }
            if (target) {
                const auto target_document = documents_.find(resolved_uri);
                if (target_document != documents_.end()) {
                    const Location selection = find_binding_name_location(
                        target_document->second.text, target->name, target->start);
                    return name_location_json(resolved_uri, selection, target->name);
                }
            }
        }
        for (const auto& [candidate_uri, document] : documents_) {
            std::vector<const DocumentSymbol*> symbols;
            flatten_symbols(document.symbols, symbols);
            for (const DocumentSymbol* symbol : symbols) {
                if (!symbol || symbol->name != name) continue;
                if (symbol->kind == 5 || symbol->kind == 10 || symbol->kind == 11 ||
                    symbol->kind == 23) {
                    return location_json(candidate_uri, symbol->start, symbol->end);
                }
            }
        }
        return "null";
    }

    std::string implementation(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "[]";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "[]";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(current->second.text, line, character);
        if (name.empty()) return "[]";
        const std::string requested_symbol = symbol_id_at(current->second, name, line, character);
        const std::string type_marker = "#type=";
        const std::size_t type_start = requested_symbol.find(type_marker);
        const std::size_t type_separator = type_start == std::string::npos
                                                ? std::string::npos
                                                : requested_symbol.find(':', type_start + type_marker.size());
        std::string interface_owner;
        bool interface_method = false;
        if (type_start != std::string::npos && type_separator != std::string::npos) {
            interface_owner = requested_symbol.substr(
                type_start + type_marker.size(),
                type_separator - type_start - type_marker.size());
            std::vector<const DocumentSymbol*> symbols;
            flatten_symbols(current->second.symbols, symbols);
            for (const DocumentSymbol* symbol : symbols) {
                if (symbol && symbol->name == interface_owner && symbol->kind == 11) {
                    interface_method = true;
                    break;
                }
            }
        }
        // Cursor on an interface name (declaration or `impl I for …`) should
        // jump to concrete implementor type declarations — same contract as
        // TypeScript `implementationsFor` / `concreteImplementorsFor`.
        bool name_is_interface = false;
        for (const auto& [candidate_uri, document] : documents_) {
            std::vector<const DocumentSymbol*> symbols;
            flatten_symbols(document.symbols, symbols);
            for (const DocumentSymbol* symbol : symbols) {
                if (symbol && symbol->kind == 11 && symbol->name == name) {
                    name_is_interface = true;
                    break;
                }
            }
            if (name_is_interface) break;
        }

        std::string result = "[";
        bool first = true;
        std::set<std::string> seen;
        for (const auto& [candidate_uri, document] : documents_) {
            if (active_request_cancelled()) return "[]";
            for (const ImplementationBinding& binding : document.implementations) {
                if (interface_method) {
                    bool matches_interface = binding.interface_name == interface_owner;
                    if (!matches_interface && !binding.interface_name.empty()) {
                        const auto child = document.type_functions.find(binding.interface_name);
                        if (child != document.type_functions.end()) {
                            const auto methods = child->second.find(name);
                            if (methods != child->second.end()) {
                                const std::string inherited_marker =
                                    "#type=" + interface_owner + ":" + name;
                                for (const FunctionBinding& method : methods->second) {
                                    if (method.symbol_id.find(inherited_marker) !=
                                        std::string::npos) {
                                        matches_interface = true;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    if (!matches_interface || binding.method_name != name) {
                        continue;
                    }
                    if (!first) result += ',';
                    first = false;
                    result += location_json(candidate_uri, binding.location);
                    continue;
                }
                if (!binding.method_name.empty()) {
                    continue;
                }
                if (name_is_interface) {
                    if (binding.interface_name != name) continue;
                    const DocumentSymbol* concrete =
                        find_type_symbol(document, binding.type_name);
                    if (!concrete) continue;
                    const std::string key =
                        std::string(candidate_uri) + "#" + concrete->name;
                    if (!seen.insert(key).second) continue;
                    const Location selection = find_binding_name_location(
                        document.text, concrete->name, concrete->start);
                    if (!first) result += ',';
                    first = false;
                    result += name_location_json(candidate_uri, selection, concrete->name);
                    continue;
                }
                // Inherent `impl Type { … }` only (no interface).
                if (binding.type_name != name || !binding.interface_name.empty()) {
                    continue;
                }
                if (!first) result += ',';
                first = false;
                result += location_json(candidate_uri, binding.location);
            }
        }
        return result + "]";
    }

    std::string references(yyjson_val* params) {
        if (active_request_cancelled()) return "[]";
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "[]";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "[]";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(current->second.text, line, character);
        if (name.empty()) return "[]";
        const std::string target_symbol_id = symbol_id_at(current->second, name, line, character);

        bool include_declaration = false;
        yyjson_val* context = nested_object(params, "context");
        yyjson_val* include = context ? yyjson_obj_get(context, "includeDeclaration") : nullptr;
        if (include && yyjson_is_bool(include)) include_declaration = yyjson_get_bool(include);

        std::string result = "[";
        bool first = true;
        auto append_declarations = [&](std::string_view candidate_uri, const Document& document,
                                       std::string_view symbol_id) {
            if (!include_declaration) return;
            for (const IndexedBinding& binding : document.bindings) {
                if (binding.symbol_id != symbol_id) continue;
                if (!first) result += ',';
                first = false;
                result += name_location_json(candidate_uri, binding.location, binding.name);
            }
        };
        auto append_references = [&](std::string_view candidate_uri, const Document& document,
                                     std::string_view symbol_id) {
            for (const SymbolOccurrence& occurrence : document.references) {
                if (occurrence.symbol_id != symbol_id) continue;
                if (!first) result += ',';
                first = false;
                result += name_location_json(candidate_uri, occurrence.location, occurrence.name);
            }
        };
        auto append_import_bindings = [&](std::string_view candidate_uri,
                                          const Document& document,
                                          std::string_view symbol_id) {
            for (const ImportBinding& import : document.imports) {
                if (import.is_reexport || import.local_name.empty() || import.imported_name.empty() ||
                    import.target_uri + "#scope=0:" + import.imported_name != symbol_id) {
                    continue;
                }
                const Location location = find_binding_name_location(
                    document.text, import.local_name, import.location);
                if (!first) result += ',';
                first = false;
                result += name_location_json(candidate_uri, location, import.local_name);
            }
        };
        if (!target_symbol_id.empty()) {
            for (const auto& [candidate_uri, document] : documents_) {
                if (active_request_cancelled()) return "[]";
                append_declarations(candidate_uri, document, target_symbol_id);
                append_import_bindings(candidate_uri, document, target_symbol_id);
                append_references(candidate_uri, document, target_symbol_id);
            }
        }
        return result + ']';
    }

    static std::string highlight_json(const Location& location, std::size_t length,
                                      int kind) {
        const std::size_t line = location.line > 0 ? location.line - 1 : 0;
        const std::size_t character = location.column > 0 ? location.column - 1 : 0;
        return "{\"range\":{\"start\":" + position_json(line, character) +
               ",\"end\":" + position_json(line, character + length) +
               "},\"kind\":" + std::to_string(kind) + "}";
    }

    std::string document_highlights(yyjson_val* params) {
        if (active_request_cancelled()) return "[]";
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "[]";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "[]";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(current->second.text, line, character);
        if (name.empty() || is_editor_blocked_name(name)) return "null";
        const std::string target_symbol_id = symbol_id_at(current->second, name, line, character);
        if (target_symbol_id.empty()) return "null";

        std::string result = "[";
        bool first = true;
        for (const IndexedBinding& binding : current->second.bindings) {
            if (binding.symbol_id != target_symbol_id) continue;
            if (!first) result += ',';
            first = false;
            result += highlight_json(binding.location, binding.name.size(), 3);
        }
        for (const SymbolOccurrence& occurrence : current->second.references) {
            if (active_request_cancelled()) return "[]";
            if (occurrence.symbol_id != target_symbol_id) continue;
            if (!first) result += ',';
            first = false;
            result += highlight_json(occurrence.location, occurrence.name.size(), 2);
        }
        return first ? "null" : result + ']';
    }

    static std::string document_link_json(std::size_t line, std::size_t start,
                                          std::size_t end, std::string_view target) {
        return "{\"range\":{\"start\":" + position_json(line, start) +
               ",\"end\":" + position_json(line, end) +
               "},\"target\":" + json_string(target) + "}";
    }

    std::string document_links(yyjson_val* params) {
        if (active_request_cancelled()) return "[]";
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "[]";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "[]";

        std::string result = "[";
        bool first = true;
        std::size_t line = 0;
        std::size_t cursor = 0;
        while (cursor <= current->second.text.size()) {
            const std::size_t newline = current->second.text.find('\n', cursor);
            const std::size_t end = newline == std::string::npos
                                        ? current->second.text.size()
                                        : newline;
            const std::string_view source_line(current->second.text.data() + cursor, end - cursor);
            std::size_t first_non_space = 0;
            while (first_non_space < source_line.size() &&
                   std::isspace(static_cast<unsigned char>(source_line[first_non_space]))) {
                ++first_non_space;
            }
            if (source_line.substr(first_non_space, 6) == "import" &&
                (first_non_space + 6 == source_line.size() ||
                 std::isspace(static_cast<unsigned char>(source_line[first_non_space + 6])))) {
                const std::size_t double_quote = source_line.find('"', first_non_space + 6);
                const std::size_t single_quote = source_line.find('\'', first_non_space + 6);
                const std::size_t opening = double_quote == std::string::npos
                                                ? single_quote
                                                : single_quote == std::string::npos
                                                      ? double_quote
                                                      : std::min(double_quote, single_quote);
                if (opening != std::string::npos) {
                    const char quote_char = source_line[opening];
                    const std::size_t closing = source_line.find(quote_char, opening + 1);
                    if (closing != std::string::npos) {
                        const std::string_view path = source_line.substr(opening + 1,
                                                                          closing - opening - 1);
                        const std::string target = resolve_import_uri(uri, path);
                        bool target_exists = !target.empty() && documents_.contains(target);
                        if (!target_exists && !target.empty()) {
                            const std::string target_path = uri_to_source_path(target);
                            std::ifstream target_file(target_path, std::ios::binary);
                            target_exists = target_file.good();
                        }
                        if (target_exists) {
                            if (!first) result += ',';
                            first = false;
                            result += document_link_json(line, opening + 1, closing, target);
                        }
                    }
                }
            }
            if (newline == std::string::npos) break;
            cursor = newline + 1;
            ++line;
        }
        return result + ']';
    }

    std::string linked_editing_ranges(yyjson_val* params) {
        if (active_request_cancelled()) return "null";
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "null";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(current->second.text, line, character);
        if (name.empty() || is_editor_blocked_name(name)) return "null";
        bool has_local_definition = false;
        for (const IndexedBinding& binding : current->second.bindings) {
            if (binding.name == name) {
                has_local_definition = true;
                break;
            }
        }
        if (!has_local_definition) return "null";
        const std::string target_symbol_id = symbol_id_at(current->second, name, line, character);
        if (target_symbol_id.empty()) return "null";

        std::string result = "{\"ranges\":[";
        bool first = true;
        std::size_t count = 0;
        for (const IndexedBinding& binding : current->second.bindings) {
            if (binding.symbol_id != target_symbol_id) continue;
            if (!first) result += ',';
            first = false;
            result += "{\"start\":" + position_json(binding.location.line - 1,
                                                       binding.location.column - 1) +
                      ",\"end\":" + position_json(binding.location.line - 1,
                                                     binding.location.column - 1 + binding.name.size()) + "}";
            ++count;
        }
        for (const SymbolOccurrence& occurrence : current->second.references) {
            if (active_request_cancelled()) return "null";
            if (occurrence.symbol_id != target_symbol_id) continue;
            if (!first) result += ',';
            first = false;
            result += "{\"start\":" + position_json(occurrence.location.line - 1,
                                                       occurrence.location.column - 1) +
                      ",\"end\":" + position_json(occurrence.location.line - 1,
                                                     occurrence.location.column - 1 + occurrence.name.size()) + "}";
            ++count;
        }
        if (count < 2) return "null";
        return result + "],\"wordPattern\":\"[A-Za-z_][A-Za-z0-9_]*\"}";
    }

    std::string inlay_hints(yyjson_val* params) {
        if (active_request_cancelled()) return "[]";
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* range = nested_object(params, "range");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !range) return "[]";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "[]";
        yyjson_val* start = nested_object(range, "start");
        yyjson_val* end = nested_object(range, "end");
        const std::size_t start_line = start ? static_cast<std::size_t>(integer_value(start, "line", 0)) : 0;
        const std::size_t end_line = end ? static_cast<std::size_t>(integer_value(end, "line", start_line)) : start_line;
        std::string result = "[";
        bool first = true;
        for (const InlayHint& hint : current->second.inlay_hints) {
            if (active_request_cancelled()) return "[]";
            const std::size_t hint_line = hint.location.line > 0 ? hint.location.line - 1 : 0;
            if (hint_line < start_line || hint_line > end_line) continue;
            if (!first) result += ',';
            first = false;
            const std::size_t character = hint.location.column > 0
                                              ? hint.location.column - 1 + hint.name.size()
                                              : hint.name.size();
            result += "{\"position\":" + position_json(hint_line, character) +
                      ",\"label\":" + json_string(hint.label) +
                      ",\"kind\":1,\"paddingLeft\":true}";
        }
        return result + ']';
    }

    static bool is_type_symbol(const DocumentSymbol& symbol) {
        return symbol.kind == 5 || symbol.kind == 10 || symbol.kind == 11 ||
               symbol.kind == 23;
    }

    static const DocumentSymbol* find_type_symbol(const Document& document,
                                                  std::string_view name) {
        std::vector<const DocumentSymbol*> symbols;
        flatten_symbols(document.symbols, symbols);
        for (const DocumentSymbol* symbol : symbols) {
            if (symbol && is_type_symbol(*symbol) && symbol->name == name) return symbol;
        }
        return nullptr;
    }

    static std::string type_hierarchy_item_json(std::string_view uri,
                                                const Document& document,
                                                const DocumentSymbol& symbol,
                                                std::string_view detail = {}) {
        if (detail.empty()) {
            if (symbol.kind == 23) detail = "struct";
            else if (symbol.kind == 10) detail = "enum";
            else if (symbol.kind == 11) detail = "interface";
            else if (symbol.kind == 5) detail = "type";
        }
        const Location selection = find_binding_name_location(document.text, symbol.name,
                                                               symbol.start);
        const std::size_t start_line = selection.line > 0 ? selection.line - 1 : 0;
        const std::size_t start_character = selection.column > 0 ? selection.column - 1 : 0;
        const std::size_t end_line = symbol.end.line > 0 ? symbol.end.line - 1 : start_line;
        const std::size_t end_character = symbol.end.column > 0 ? symbol.end.column - 1
                                                                 : start_character + symbol.name.size();
        return "{\"name\":" + json_string(symbol.name) +
               ",\"kind\":" + std::to_string(symbol.kind) +
               (detail.empty() ? std::string() : ",\"detail\":" + json_string(detail)) +
               ",\"uri\":" + json_string(uri) +
               ",\"range\":{\"start\":" + position_json(start_line, start_character) +
               ",\"end\":" + position_json(end_line, end_character) +
               "},\"selectionRange\":{\"start\":" +
               position_json(start_line, start_character) +
               ",\"end\":" + position_json(start_line, start_character + symbol.name.size()) +
               "},\"data\":{\"name\":" + json_string(symbol.name) + "}}";
    }

    // Resolve a type spelling in the context of the document that contains it.
    // Type hierarchy edges are source-level names, so an imported alias such as
    // `Paint` in `impl Paint for Circle` must resolve to the exported `Drawable`
    // declaration rather than being searched as a workspace-global name.
    const DocumentSymbol* find_type_symbol_for_reference(std::string_view source_uri,
                                                         std::string_view spelling,
                                                         std::string& resolved_uri) const {
        const auto source = documents_.find(std::string(source_uri));
        if (source == documents_.end() || spelling.empty()) return nullptr;

        if (const DocumentSymbol* local = find_type_symbol(source->second, spelling)) {
            resolved_uri = source->first;
            return local;
        }

        const std::size_t dot = spelling.find('.');
        if (dot != std::string_view::npos && dot > 0 &&
            spelling.find('.', dot + 1) == std::string_view::npos) {
            const std::string alias(spelling.substr(0, dot));
            const std::string member(spelling.substr(dot + 1));
            for (const ImportBinding& import : source->second.imports) {
                if (import.local_name != alias) continue;
                const std::string module_uri = resolve_module_namespace_uri(import);
                if (module_uri.empty()) continue;
                const auto target = documents_.find(module_uri);
                if (target == documents_.end()) continue;
                if (const DocumentSymbol* symbol = find_type_symbol(target->second, member)) {
                    resolved_uri = target->first;
                    return symbol;
                }
            }
            return nullptr;
        }

        if (dot == std::string_view::npos) {
            for (const ImportBinding& import : source->second.imports) {
                if (import.local_name != spelling || import.imported_name.empty()) continue;
                const auto target = documents_.find(import.target_uri);
                if (target == documents_.end()) continue;
                if (const DocumentSymbol* symbol =
                        find_type_symbol(target->second, import.imported_name)) {
                    resolved_uri = target->first;
                    return symbol;
                }
            }
        }
        return nullptr;
    }

    static bool same_type_hierarchy_target(std::string_view uri, std::string_view name,
                                           std::string_view target_uri,
                                           const DocumentSymbol* symbol) {
        return symbol && uri == target_uri && symbol->name == name;
    }

    std::string prepare_type_hierarchy(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "null";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string name = identifier_at(current->second.text, line, character);
        if (name.empty()) return "null";
        const DocumentSymbol* symbol = find_type_symbol(current->second, name);
        if (!symbol) return "null";
        return "[" + type_hierarchy_item_json(uri, current->second, *symbol) + "]";
    }

    std::string type_hierarchy_supertypes(yyjson_val* params) {
        yyjson_val* item = nested_object(params, "item");
        if (!item) return "[]";
        const char* name_value = string_value(item, "name");
        const char* uri_value = string_value(item, "uri");
        if (!name_value || !uri_value) return "[]";
        const auto current = documents_.find(uri_value);
        if (current == documents_.end()) return "[]";
        std::set<std::string> seen;
        std::vector<std::string> items;
        const auto append_supertype = [&](std::string_view spelling) {
            std::string resolved_uri;
            const DocumentSymbol* symbol =
                find_type_symbol_for_reference(uri_value, spelling, resolved_uri);
            if (!symbol) {
                return;
            }
            const std::string key = resolved_uri + "#" + symbol->name;
            if (seen.insert(key).second) {
                const auto resolved = documents_.find(resolved_uri);
                if (resolved != documents_.end()) {
                    items.push_back(type_hierarchy_item_json(resolved_uri, resolved->second,
                                                             *symbol));
                }
            }
        };
        const auto bases = current->second.interface_bases.find(name_value);
        if (bases != current->second.interface_bases.end()) {
            for (const std::string& base : bases->second) append_supertype(base);
        }
        for (const ImplementationBinding& implementation : current->second.implementations) {
            if (implementation.type_name == name_value && !implementation.interface_name.empty()) {
                append_supertype(implementation.interface_name);
            }
        }
        std::string result = "[";
        for (std::size_t index = 0; index < items.size(); ++index) {
            if (index > 0) result += ',';
            result += items[index];
        }
        return result + ']';
    }

    std::string type_hierarchy_subtypes(yyjson_val* params) {
        yyjson_val* item = nested_object(params, "item");
        if (!item) return "[]";
        const char* name_value = string_value(item, "name");
        const char* uri_value = string_value(item, "uri");
        if (!name_value || !uri_value) return "[]";
        std::string result = "[";
        bool first = true;
        std::set<std::string> seen;
        for (const auto& [uri, document] : documents_) {
            for (const ImplementationBinding& implementation : document.implementations) {
                std::string interface_uri;
                const DocumentSymbol* interface_symbol = find_type_symbol_for_reference(
                    uri, implementation.interface_name, interface_uri);
                if (!same_type_hierarchy_target(uri_value, name_value, interface_uri,
                                                 interface_symbol)) {
                    continue;
                }
                if (!seen.insert(uri + "#" + implementation.type_name).second) continue;
                const DocumentSymbol* symbol = find_type_symbol(document, implementation.type_name);
                if (!symbol) continue;
                if (!first) result += ',';
                first = false;
                result += type_hierarchy_item_json(uri, document, *symbol);
            }
            for (const auto& [child, bases] : document.interface_bases) {
                bool inherits_target = false;
                for (const std::string& base : bases) {
                    std::string base_uri;
                    const DocumentSymbol* base_symbol =
                        find_type_symbol_for_reference(uri, base, base_uri);
                    if (same_type_hierarchy_target(uri_value, name_value, base_uri,
                                                    base_symbol)) {
                        inherits_target = true;
                        break;
                    }
                }
                if (!inherits_target) continue;
                if (!seen.insert(uri + "#" + child).second) continue;
                const DocumentSymbol* symbol = find_type_symbol(document, child);
                if (!symbol) continue;
                if (!first) result += ',';
                first = false;
                result += type_hierarchy_item_json(uri, document, *symbol);
            }
        }
        return result + ']';
    }

    std::string code_lenses(yyjson_val* params) {
        if (active_request_cancelled()) return "[]";
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "[]";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "[]";
        std::string result = "[";
        bool first = true;
        std::set<std::string> seen_names;
        std::vector<const DocumentSymbol*> code_lens_symbols;
        for (const DocumentSymbol& symbol : current->second.symbols) {
            code_lens_symbols.push_back(&symbol);
        }
        for (const DocumentSymbol& symbol : current->second.symbols) {
            if (symbol.kind == 11) {
                for (const DocumentSymbol& child : symbol.children) {
                    code_lens_symbols.push_back(&child);
                }
            }
        }
        for (const DocumentSymbol* symbol_ptr : code_lens_symbols) {
            const DocumentSymbol& symbol = *symbol_ptr;
            if (symbol.name.empty() ||
                !(symbol.kind == 12 || symbol.kind == 23 || symbol.kind == 10 ||
                  symbol.kind == 11 || symbol.kind == 5) ||
                !seen_names.insert(symbol.name).second) {
                continue;
            }
            const IndexedBinding* declaration = nullptr;
            for (const IndexedBinding& candidate : current->second.bindings) {
                if (candidate.name == symbol.name &&
                    candidate.symbol_id.find("#scope=0:") != std::string::npos) {
                    declaration = &candidate;
                    break;
                }
            }
            const bool synthetic_method = !declaration && symbol.kind == 12;
            if (!declaration && !synthetic_method) continue;
            if (declaration && declaration->symbol_id.empty()) continue;
            // Code lenses expose defs + uses (same contract as TypeScript
            // referenceCodeLens and native impl-method lenses).
            std::vector<std::string> locations;
            if (declaration) {
                for (const auto& [candidate_uri, document] : documents_) {
                    for (const SymbolOccurrence& occurrence : document.references) {
                        if (occurrence.symbol_id != declaration->symbol_id) continue;
                        locations.push_back(name_location_json(candidate_uri, occurrence.location,
                                                               occurrence.name));
                    }
                }
            }
            if (!first) result += ',';
            first = false;
            const Location anchor = declaration ? declaration->location : symbol.start;
            const std::size_t line = anchor.line > 0 ? anchor.line - 1 : 0;
            const std::size_t character = anchor.column > 0 ? anchor.column - 1 : 0;
            result += "{\"range\":{\"start\":" + position_json(line, character) +
                      ",\"end\":" + position_json(line, character + symbol.name.size()) +
                      "},\"command\":{\"title\":" +
                      json_string(std::to_string(locations.size()) +
                                  (locations.size() == 1 ? " reference" : " references")) +
                      ",\"command\":\"editor.action.showReferences\",\"arguments\":[" +
                      json_string(uri) + "," + position_json(line, character) + ",[";
            for (std::size_t index = 0; index < locations.size(); ++index) {
                if (index) result += ',';
                result += locations[index];
            }
            result += "]]}}";
        }
        std::set<std::string> seen_methods;
        for (const ImplementationBinding& implementation : current->second.implementations) {
            if (implementation.method_name.empty()) continue;
            const std::string method_key = implementation.type_name + ":" +
                                           implementation.method_name;
            if (!seen_methods.insert(method_key).second) continue;

            const IndexedBinding* declaration = nullptr;
            const std::string marker = "#type=" + implementation.type_name + ":" +
                                       implementation.method_name;
            for (const IndexedBinding& candidate : current->second.bindings) {
                if (candidate.name == implementation.method_name &&
                    candidate.symbol_id.find(marker) != std::string::npos &&
                    candidate.location.line == implementation.location.line) {
                    declaration = &candidate;
                    break;
                }
            }
            if (!declaration || declaration->symbol_id.empty()) continue;

            std::vector<std::string> locations;
            locations.push_back(name_location_json(uri, declaration->location,
                                                   declaration->name));
            for (const auto& [candidate_uri, document] : documents_) {
                for (const SymbolOccurrence& occurrence : document.references) {
                    if (occurrence.symbol_id != declaration->symbol_id) continue;
                    locations.push_back(name_location_json(candidate_uri, occurrence.location,
                                                           occurrence.name));
                }
            }

            const std::size_t line = declaration->location.line > 0
                                         ? declaration->location.line - 1
                                         : 0;
            const std::size_t character = declaration->location.column > 0
                                              ? declaration->location.column - 1
                                              : 0;
            if (!first) result += ',';
            first = false;
            result += "{\"range\":{\"start\":" + position_json(line, character) +
                      ",\"end\":" +
                      position_json(line, character + declaration->name.size()) +
                      "},\"command\":{\"title\":" +
                      json_string(std::to_string(locations.size()) +
                                  (locations.size() == 1 ? " reference" : " references")) +
                      ",\"command\":\"editor.action.showReferences\",\"arguments\":[" +
                      json_string(uri) + "," + position_json(line, character) + ",[";
            for (std::size_t index = 0; index < locations.size(); ++index) {
                if (index) result += ',';
                result += locations[index];
            }
            result += "]]}}";
        }
        return first ? "null" : result + ']';
    }

    static bool valid_identifier(std::string_view name) {
        if (name.empty()) return false;
        const auto first = static_cast<unsigned char>(name.front());
        if (!(std::isalpha(first) || first == '_')) return false;
        for (unsigned char character : name) {
            if (!(std::isalnum(character) || character == '_')) return false;
        }
        return true;
    }

    static bool rename_blocked_name(std::string_view name) {
        static constexpr const char* kBlocked[] = {
            "if", "else", "elif", "while", "for", "break", "continue", "return", "match",
            "defer", "async", "await", "try", "catch", "finally", "throw", "func", "struct",
            "enum", "interface", "type", "let", "const", "mut", "mod", "pub", "import",
            "export", "from", "as", "true", "false", "null", "undefined", "this", "super",
            "in", "int", "float", "string", "bool", "void", "any", "object", "unknown"};
        for (const char* blocked : kBlocked) {
            if (name == blocked) return true;
        }
        return false;
    }

    static bool identifier_span_at(const std::string& text, std::size_t line,
                                   std::size_t character, std::string& name,
                                   std::size_t& start_character) {
        std::size_t offset = 0;
        for (std::size_t current = 0; current < line && offset < text.size(); ++current) {
            const std::size_t newline = text.find('\n', offset);
            if (newline == std::string::npos) return false;
            offset = newline + 1;
        }
        const std::size_t line_start = offset;
        offset = std::min(offset + character, text.size());
        std::size_t start = offset;
        while (start > line_start &&
               (std::isalnum(static_cast<unsigned char>(text[start - 1])) ||
                text[start - 1] == '_')) {
            --start;
        }
        std::size_t end = offset;
        while (end < text.size() &&
               (std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '_')) {
            ++end;
        }
        if (start >= end) return false;
        name = text.substr(start, end - start);
        start_character = start - line_start;
        return true;
    }

    static std::string edit_json(const Location& location, std::size_t length,
                                 std::string_view new_name) {
        const std::size_t line = location.line > 0 ? location.line - 1 : 0;
        const std::size_t character = location.column > 0 ? location.column - 1 : 0;
        return "{\"range\":{\"start\":" + position_json(line, character) +
               ",\"end\":" + position_json(line, character + length) +
               "},\"newText\":" + json_string(new_name) + "}";
    }

    std::string prepare_rename(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "null";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        std::string name;
        std::size_t start_character = 0;
        if (!identifier_span_at(current->second.text, line, character, name, start_character) ||
            !valid_identifier(name) || rename_blocked_name(name)) {
            return "null";
        }
        // Align with rename: only prepare when the caret resolves to a tracked
        // symbol identity (definition, use, or import binding).
        if (symbol_id_at(current->second, name, line, character).empty()) {
            return "null";
        }
        return "{\"range\":{\"start\":" + position_json(line, start_character) +
               ",\"end\":" + position_json(line, start_character + name.size()) +
               "},\"placeholder\":" + json_string(name) + "}";
    }

    std::string rename(yyjson_val* params) {
        if (active_request_cancelled()) return "null";
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        const char* new_name = string_value(params, "newName");
        if (!uri || !position || !new_name || !valid_identifier(new_name)) return "null";
        const auto current = documents_.find(uri);
        if (current == documents_.end()) return "null";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const std::string old_name = identifier_at(current->second.text, line, character);
        if (old_name.empty()) return "null";
        const std::string target_symbol_id = symbol_id_at(current->second, old_name, line, character);
        if (target_symbol_id.empty()) return "null";

        std::string changes = "{\"changes\":{";
        bool first_uri = true;
        for (const auto& [candidate_uri, document] : documents_) {
            if (active_request_cancelled()) return "null";
            std::vector<std::string> edits;
            for (const IndexedBinding& binding : document.bindings) {
                if (binding.symbol_id == target_symbol_id) {
                    edits.push_back(edit_json(binding.location, binding.name.size(), new_name));
                }
            }
            for (const ImportBinding& import : document.imports) {
                if (import.imported_name.empty() || import.target_uri.empty()) continue;
                const std::string imported_symbol = import.target_uri + "#scope=0:" +
                                                    import.imported_name;
                if (imported_symbol != target_symbol_id || import.local_name.empty()) continue;
                const Location local_location = find_binding_name_location(
                    document.text, import.local_name, import.location);
                edits.push_back(edit_json(local_location, import.local_name.size(), new_name));
            }
            for (const SymbolOccurrence& occurrence : document.references) {
                if (occurrence.symbol_id == target_symbol_id) {
                    edits.push_back(edit_json(occurrence.location, occurrence.name.size(), new_name));
                }
            }
            if (edits.empty()) continue;
            if (!first_uri) changes += ',';
            first_uri = false;
            changes += json_string(candidate_uri) + ":[";
            for (std::size_t i = 0; i < edits.size(); ++i) {
                if (i) changes += ',';
                changes += edits[i];
            }
            changes += ']';
        }
        if (first_uri) return "null";
        return changes + "}}";
    }

    static bool position_in_document_symbol(const DocumentSymbol& symbol,
                                             std::size_t line, std::size_t character) {
        if (symbol.start.line == 0 || symbol.end.line == 0) return false;
        const std::size_t start_line = symbol.start.line - 1;
        const std::size_t end_line = symbol.end.line - 1;
        if (line < start_line || line > end_line) return false;
        if (line == start_line && symbol.start.column > 0 &&
            character < symbol.start.column - 1) return false;
        if (line == end_line && symbol.end.column > 0 &&
            character > symbol.end.column - 1) return false;
        return true;
    }

    static const FunctionSignature* signature_by_id(const Document& document,
                                                    std::string_view symbol_id) {
        for (const FunctionSignature& signature : document.signatures) {
            if (!symbol_id.empty() && signature.symbol_id == symbol_id) return &signature;
        }
        return nullptr;
    }

    static const FunctionSignature* signature_by_name(const Document& document,
                                                      std::string_view name) {
        for (const FunctionSignature& signature : document.signatures) {
            if (signature.name == name) return &signature;
        }
        return nullptr;
    }

    static const DocumentSymbol* callable_symbol(const Document& document,
                                                 const FunctionSignature& signature) {
        std::vector<const DocumentSymbol*> symbols;
        flatten_symbols(document.symbols, symbols);
        for (const DocumentSymbol* symbol : symbols) {
            if (symbol && symbol->name == signature.name &&
                symbol->start.line == signature.location.line) {
                return symbol;
            }
        }
        return nullptr;
    }

    static Location callable_selection(const Document& document,
                                       const FunctionSignature& signature) {
        for (const IndexedBinding& binding : document.bindings) {
            if (!signature.symbol_id.empty() && binding.symbol_id == signature.symbol_id) {
                return binding.location;
            }
        }
        return find_binding_name_location(document.text, signature.name, signature.location);
    }

    static Location callable_selection_end(const Document& document,
                                           const FunctionSignature& signature) {
        Location selection = callable_selection(document, signature);
        if (selection.column > 0) selection.column += signature.name.size();
        return selection;
    }

    static std::string callable_item_json(std::string_view uri, const Document& document,
                                          const FunctionSignature& signature) {
        const DocumentSymbol* symbol = callable_symbol(document, signature);
        const Location range_start = symbol ? symbol->start : signature.location;
        const Location range_end = symbol ? symbol->end : signature.location;
        const Location selection_start = callable_selection(document, signature);
        const Location selection_end = callable_selection_end(document, signature);
        return "{\"name\":" + json_string(signature.name) +
               ",\"kind\":12,\"uri\":" + json_string(uri) +
               ",\"range\":" + range_json(range_start, range_end) +
               ",\"selectionRange\":" + range_json(selection_start, selection_end) +
               ",\"data\":{\"symbolId\":" + json_string(signature.symbol_id) + "}}";
    }

    static std::string call_site_range_json(const CallBinding& call) {
        Location end = call.location;
        if (end.column > 0) end.column += call.callee_name.size();
        return range_json(call.location, end);
    }

    const FunctionSignature* signature_at(const Document& document, std::size_t line,
                                          std::size_t character) const {
        for (const FunctionSignature& signature : document.signatures) {
            const DocumentSymbol* symbol = callable_symbol(document, signature);
            if (symbol && position_in_document_symbol(*symbol, line, character)) return &signature;
            const Location selection = callable_selection(document, signature);
            if (selection.line > 0 && selection.line - 1 == line && selection.column > 0 &&
                character >= selection.column - 1 &&
                character <= selection.column - 1 + signature.name.size()) {
                return &signature;
            }
        }
        return nullptr;
    }

    const FunctionSignature* signature_for_item(yyjson_val* item) const {
        if (!item) return nullptr;
        const char* uri = string_value(item, "uri");
        if (!uri) return nullptr;
        const char* name = string_value(item, "name");
        yyjson_val* data = nested_object(item, "data");
        const char* symbol_id = data ? string_value(data, "symbolId") : nullptr;
        const auto document = documents_.find(uri);
        if (document == documents_.end()) return nullptr;
        if (symbol_id) {
            if (const FunctionSignature* signature = signature_by_id(document->second, symbol_id)) {
                return signature;
            }
        }
        return name ? signature_by_name(document->second, name) : nullptr;
    }

    std::string prepare_call_hierarchy(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* position = nested_object(params, "position");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !position) return "[]";
        const auto document = documents_.find(uri);
        if (document == documents_.end()) return "[]";
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        const FunctionSignature* signature = signature_at(document->second, line, character);
        if (!signature) return "[]";
        return "[" + callable_item_json(uri, document->second, *signature) + "]";
    }

    std::string incoming_call_hierarchy(yyjson_val* params) {
        yyjson_val* item = nested_object(params, "item");
        const FunctionSignature* target = signature_for_item(item);
        if (!item || !target) return "[]";
        const std::string target_id = target->symbol_id;
        std::map<std::string, std::vector<std::string>> ranges;
        for (const auto& [uri, document] : documents_) {
            if (active_request_cancelled()) return "[]";
            for (const CallBinding& call : document.calls) {
                if (call.callee_symbol_id != target_id) continue;
                ranges[call.caller_symbol_id].push_back(call_site_range_json(call));
            }
        }
        std::string result = "[";
        bool first = true;
        for (const auto& [caller_id, call_ranges] : ranges) {
            for (const auto& [uri, document] : documents_) {
                const FunctionSignature* caller = signature_by_id(document, caller_id);
                if (!caller) continue;
                if (!first) result += ',';
                first = false;
                result += "{\"from\":" + callable_item_json(uri, document, *caller) +
                          ",\"fromRanges\":[";
                for (std::size_t i = 0; i < call_ranges.size(); ++i) {
                    if (i) result += ',';
                    result += call_ranges[i];
                }
                result += "]}";
                break;
            }
        }
        return result + "]";
    }

    std::string outgoing_call_hierarchy(yyjson_val* params) {
        yyjson_val* item = nested_object(params, "item");
        const FunctionSignature* caller = signature_for_item(item);
        if (!item || !caller) return "[]";
        const std::string caller_id = caller->symbol_id;
        std::map<std::string, std::vector<std::string>> ranges;
        for (const auto& [uri, document] : documents_) {
            if (active_request_cancelled()) return "[]";
            for (const CallBinding& call : document.calls) {
                if (call.caller_symbol_id == caller_id && !call.callee_symbol_id.empty()) {
                    ranges[call.callee_symbol_id].push_back(call_site_range_json(call));
                }
            }
        }
        std::string result = "[";
        bool first = true;
        for (const auto& [callee_id, call_ranges] : ranges) {
            for (const auto& [uri, document] : documents_) {
                const FunctionSignature* callee = signature_by_id(document, callee_id);
                if (!callee) continue;
                if (!first) result += ',';
                first = false;
                result += "{\"to\":" + callable_item_json(uri, document, *callee) +
                          ",\"fromRanges\":[";
                for (std::size_t i = 0; i < call_ranges.size(); ++i) {
                    if (i) result += ',';
                    result += call_ranges[i];
                }
                result += "]}";
                break;
            }
        }
        return result + "]";
    }

    static Location location_at_offset(std::string_view text, std::size_t offset) {
        offset = std::min(offset, text.size());
        std::size_t line = 1;
        std::size_t line_start = 0;
        for (std::size_t index = 0; index < offset; ++index) {
            if (text[index] == '\n') {
                ++line;
                line_start = index + 1;
            }
        }
        return {line, offset - line_start + 1, offset};
    }

    static std::string offset_range_json(std::string_view text, std::size_t start,
                                         std::size_t end) {
        return range_json(location_at_offset(text, start), location_at_offset(text, end));
    }

    static bool is_identifier_start(char character) {
        return std::isalpha(static_cast<unsigned char>(character)) || character == '_';
    }

    static bool is_identifier_continue(char character) {
        return std::isalnum(static_cast<unsigned char>(character)) || character == '_';
    }

    static bool is_language_keyword(std::string_view name) {
        static const std::set<std::string_view> keywords = {
            "as", "async", "await", "break", "case", "catch", "const", "continue",
            "default", "defer", "else", "export", "false", "for", "from", "func",
            "if", "import", "in", "let", "match", "mut", "null", "return", "throw",
            "true", "try", "while", "yield",
        };
        return keywords.contains(name);
    }

    static bool is_editor_blocked_name(std::string_view name) {
        static const std::set<std::string_view> blocked_names = {
            "if", "else", "elif", "while", "for", "break", "continue", "return", "match",
            "defer", "async", "await", "try", "catch", "finally", "throw", "func", "struct",
            "enum", "interface", "type", "let", "const", "mut", "mod", "pub", "import",
            "export", "from", "as", "true", "false", "null", "undefined", "this", "super",
            "in", "int", "float", "string", "bool", "void", "any", "object", "unknown",
        };
        return blocked_names.contains(name);
    }

    static std::vector<std::string> expression_identifiers(std::string_view expression) {
        std::vector<std::string> identifiers;
        bool in_string = false;
        char quote = 0;
        bool in_line_comment = false;
        bool in_block_comment = false;
        for (std::size_t index = 0; index < expression.size();) {
            const char character = expression[index];
            if (in_line_comment) {
                if (character == '\n') in_line_comment = false;
                ++index;
                continue;
            }
            if (in_block_comment) {
                if (character == '*' && index + 1 < expression.size() &&
                    expression[index + 1] == '/') {
                    in_block_comment = false;
                    index += 2;
                } else {
                    ++index;
                }
                continue;
            }
            if (in_string) {
                if (character == '\\') {
                    index += std::min<std::size_t>(2, expression.size() - index);
                } else {
                    if (character == quote) in_string = false;
                    ++index;
                }
                continue;
            }
            if (character == '/' && index + 1 < expression.size() && expression[index + 1] == '/') {
                in_line_comment = true;
                index += 2;
                continue;
            }
            if (character == '/' && index + 1 < expression.size() && expression[index + 1] == '*') {
                in_block_comment = true;
                index += 2;
                continue;
            }
            if (character == '"' || character == '\'') {
                in_string = true;
                quote = character;
                ++index;
                continue;
            }
            if (!is_identifier_start(character)) {
                ++index;
                continue;
            }
            const std::size_t start = index++;
            while (index < expression.size() && is_identifier_continue(expression[index])) ++index;
            const std::string_view name = expression.substr(start, index - start);
            std::size_t previous = start;
            while (previous > 0 && std::isspace(static_cast<unsigned char>(expression[previous - 1]))) {
                --previous;
            }
            if (is_language_keyword(name) ||
                (previous > 0 && (expression[previous - 1] == '.' ||
                                  expression[previous - 1] == ':'))) {
                continue;
            }
            if (std::find(identifiers.begin(), identifiers.end(), name) == identifiers.end()) {
                identifiers.emplace_back(name);
            }
        }
        return identifiers;
    }

    static std::vector<std::string> captured_function_parameters(
        const Document& document, std::size_t selection_start, std::string_view expression) {
        std::vector<const DocumentSymbol*> symbols;
        flatten_symbols(document.symbols, symbols);
        const DocumentSymbol* enclosing = nullptr;
        for (const DocumentSymbol* symbol : symbols) {
            if (!symbol || symbol->kind != 12 || symbol->start.offset > selection_start ||
                symbol->end.offset < selection_start) {
                continue;
            }
            if (!enclosing || (symbol->end.offset - symbol->start.offset) <
                                  (enclosing->end.offset - enclosing->start.offset)) {
                enclosing = symbol;
            }
        }
        if (!enclosing) return {};

        const std::vector<std::string> identifiers = expression_identifiers(expression);
        std::set<std::string> in_scope;
        for (const IndexedBinding& binding : document.bindings) {
            if (binding.location.offset >= enclosing->start.offset &&
                binding.location.offset <= selection_start) {
                in_scope.insert(binding.name);
            }
        }
        std::vector<std::string> captured;
        for (const std::string& identifier : identifiers) {
            if (in_scope.contains(identifier)) captured.push_back(identifier);
        }
        return captured;
    }

    static const DocumentSymbol* enclosing_function_symbol(
        const Document& document, std::size_t selection_start) {
        std::vector<const DocumentSymbol*> symbols;
        flatten_symbols(document.symbols, symbols);
        const DocumentSymbol* enclosing = nullptr;
        for (const DocumentSymbol* symbol : symbols) {
            if (!symbol || symbol->kind != 12 || symbol->start.offset > selection_start ||
                symbol->end.offset < selection_start) {
                continue;
            }
            if (!enclosing || (symbol->end.offset - symbol->start.offset) <
                                  (enclosing->end.offset - enclosing->start.offset)) {
                enclosing = symbol;
            }
        }
        return enclosing;
    }

    static bool is_balanced_code(std::string_view code) {
        std::vector<char> stack;
        bool in_string = false;
        char quote = 0;
        for (std::size_t index = 0; index < code.size(); ++index) {
            const char character = code[index];
            if (in_string) {
                if (character == '\\') {
                    ++index;
                } else if (character == quote) {
                    in_string = false;
                }
                continue;
            }
            if (character == '"' || character == '\'') {
                in_string = true;
                quote = character;
                continue;
            }
            if (character == '(' || character == '[' || character == '{') {
                stack.push_back(character);
                continue;
            }
            if (character == ')' || character == ']' || character == '}') {
                if (stack.empty() ||
                    (character == ')' && stack.back() != '(') ||
                    (character == ']' && stack.back() != '[') ||
                    (character == '}' && stack.back() != '{')) {
                    return false;
                }
                stack.pop_back();
            }
        }
        return stack.empty() && !in_string;
    }

    static bool is_extractable_statement_block(std::string_view body) {
        const std::size_t first = body.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos) return false;
        const std::string_view trimmed = body.substr(first);
        const bool statement_like =
            trimmed.starts_with("let ") || trimmed.starts_with("const ") ||
            trimmed.starts_with("mut ") || trimmed.starts_with("return") ||
            trimmed.starts_with("if ") || trimmed.starts_with("for ") ||
            trimmed.starts_with("while ") || trimmed.starts_with("match ") ||
            trimmed.starts_with("try") || trimmed.starts_with("break") ||
            trimmed.starts_with("continue") || trimmed.find('\n') != std::string_view::npos ||
            trimmed.find(';') != std::string_view::npos;
        if (!statement_like || trimmed.find("func ") == 0 ||
            trimmed.find("\nfunc ") != std::string_view::npos) {
            return false;
        }
        return is_balanced_code(trimmed);
    }

    static bool is_extractable_expression(std::string_view expression) {
        const std::size_t first = expression.find_first_not_of(" \t\r\n");
        if (first == std::string_view::npos) return false;
        const std::string_view trimmed = expression.substr(first);
        static constexpr std::string_view blocked_keywords[] = {
            "let", "const", "mut", "func", "fn", "struct", "enum",
            "import", "export", "return", "if", "for", "while", "match",
            "try", "async",
        };
        for (const std::string_view keyword : blocked_keywords) {
            if (trimmed.starts_with(keyword) &&
                (trimmed.size() == keyword.size() ||
                 !is_identifier_continue(trimmed[keyword.size()]))) {
                return false;
            }
        }
        if (trimmed.find('\n') != std::string_view::npos) return false;
        return is_balanced_code(trimmed);
    }

    static std::set<std::string> declared_statement_names(std::string_view body) {
        std::set<std::string> names;
        std::size_t line_start = 0;
        while (line_start <= body.size()) {
            const std::size_t line_end = body.find('\n', line_start);
            const std::size_t end = line_end == std::string_view::npos ? body.size() : line_end;
            std::size_t cursor = line_start;
            while (cursor < end && (body[cursor] == ' ' || body[cursor] == '\t')) ++cursor;
            for (const std::string_view keyword : {"let ", "const ", "mut "}) {
                if (body.substr(cursor, keyword.size()) == keyword) {
                    cursor += keyword.size();
                    const std::size_t name_start = cursor;
                    if (cursor < end && is_identifier_start(body[cursor])) {
                        ++cursor;
                        while (cursor < end && is_identifier_continue(body[cursor])) ++cursor;
                        names.emplace(body.substr(name_start, cursor - name_start));
                    }
                    break;
                }
            }
            if (line_end == std::string_view::npos) break;
            line_start = line_end + 1;
        }
        return names;
    }

    static bool statement_block_ends_with_return(std::string_view body) {
        std::size_t end = body.size();
        while (end > 0 && std::isspace(static_cast<unsigned char>(body[end - 1]))) --end;
        const std::size_t line_start = body.rfind('\n', end == 0 ? 0 : end - 1);
        std::size_t first = line_start == std::string_view::npos ? 0 : line_start + 1;
        while (first < end && (body[first] == ' ' || body[first] == '\t')) ++first;
        return body.substr(first, end - first).starts_with("return");
    }

    struct OrganizedImportLine {
        std::string original;
        std::string path;
        int kind = 3;
        std::string formatted;
    };

    static std::string trim_ascii(std::string_view value) {
        std::size_t start = 0;
        while (start < value.size() && std::isspace(static_cast<unsigned char>(value[start]))) ++start;
        std::size_t end = value.size();
        while (end > start && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
        return std::string(value.substr(start, end - start));
    }

    static bool normalize_import_line(std::string_view line, OrganizedImportLine& output) {
        output.original = std::string(line);
        const std::string content = trim_ascii(line);
        if (content.rfind("import", 0) != 0 ||
            (content.size() > 6 && !std::isspace(static_cast<unsigned char>(content[6])) &&
             content[6] != '{')) {
            return false;
        }
        const std::size_t quote_start = content.find('"');
        if (quote_start == std::string::npos) return false;
        const std::size_t quote_end = content.find('"', quote_start + 1);
        if (quote_end == std::string::npos) return false;
        output.path = content.substr(quote_start + 1, quote_end - quote_start - 1);
        if (content.find("//", quote_end + 1) != std::string::npos) return false;

        const std::size_t brace_start = content.find('{');
        const std::size_t brace_end = content.find('}', brace_start == std::string::npos
                                                           ? 0
                                                           : brace_start + 1);
        if (brace_start != std::string::npos && brace_end != std::string::npos &&
            brace_start < quote_start) {
            std::vector<std::pair<std::string, std::string>> specifiers;
            std::size_t cursor = brace_start + 1;
            while (cursor < brace_end) {
                const std::size_t comma = content.find(',', cursor);
                const std::size_t end = comma == std::string::npos || comma > brace_end
                                            ? brace_end
                                            : comma;
                const std::string specifier = trim_ascii(content.substr(cursor, end - cursor));
                if (!specifier.empty()) {
                    const std::size_t alias = specifier.find(" as ");
                    if (alias == std::string::npos) {
                        specifiers.emplace_back(specifier, std::string());
                    } else {
                        specifiers.emplace_back(trim_ascii(specifier.substr(0, alias)),
                                                trim_ascii(specifier.substr(alias + 4)));
                    }
                }
                cursor = end + 1;
            }
            std::sort(specifiers.begin(), specifiers.end(),
                      [](const auto& left, const auto& right) {
                          if (left.first != right.first) return left.first < right.first;
                          return left.second < right.second;
                      });
            output.kind = 1;
            output.formatted = "import { ";
            for (std::size_t index = 0; index < specifiers.size(); ++index) {
                if (index) output.formatted += ", ";
                output.formatted += specifiers[index].first;
                if (!specifiers[index].second.empty()) {
                    output.formatted += " as " + specifiers[index].second;
                }
            }
            output.formatted += " } from \"" + output.path + "\"";
            return true;
        }

        const std::size_t from = content.find(" from ");
        if (from != std::string::npos && from < quote_start) {
            output.kind = 2;
            output.formatted = trim_ascii(content.substr(0, from)) +
                               " from \"" + output.path + "\"";
            return true;
        }
        if (quote_start == 7) {
            output.kind = 0;
            output.formatted = "import \"" + output.path + "\"";
            return true;
        }
        return false;
    }

    static bool identifier_appears_in(std::string_view text, std::string_view name) {
        std::size_t cursor = 0;
        while ((cursor = text.find(name, cursor)) != std::string_view::npos) {
            const bool left_boundary = cursor == 0 || !is_identifier_continue(text[cursor - 1]);
            const std::size_t after = cursor + name.size();
            const bool right_boundary = after >= text.size() || !is_identifier_continue(text[after]);
            if (left_boundary && right_boundary) return true;
            cursor = after;
        }
        return false;
    }

    static std::string next_unique_binding_name(std::string_view text, std::string_view base) {
        if (!identifier_appears_in(text, base)) return std::string(base);
        for (std::size_t suffix = 2;; ++suffix) {
            const std::string candidate = std::string(base) + std::to_string(suffix);
            if (!identifier_appears_in(text, candidate)) return candidate;
        }
    }

    static std::pair<std::size_t, std::size_t> line_delete_range(std::string_view text,
                                                                   std::size_t offset) {
        const std::size_t start = text.rfind('\n', offset == 0 ? 0 : offset - 1);
        const std::size_t line_start = start == std::string_view::npos ? 0 : start + 1;
        const std::size_t newline = text.find('\n', offset);
        return {line_start, newline == std::string_view::npos ? text.size() : newline + 1};
    }

    static std::pair<std::size_t, std::size_t> unused_import_delete_range(
        std::string_view text, std::size_t word_start, std::size_t word_end) {
        const std::size_t line_start = text.rfind('\n', word_start == 0 ? 0 : word_start - 1);
        const std::size_t start = line_start == std::string_view::npos ? 0 : line_start + 1;
        const std::size_t newline = text.find('\n', word_end);
        const std::size_t end = newline == std::string_view::npos ? text.size() : newline + 1;
        const std::size_t open = text.find('{', start);
        const std::size_t close = text.find('}', open == std::string_view::npos ? 0 : open + 1);
        if (open == std::string_view::npos || close == std::string_view::npos ||
            open > word_start || word_end > close) {
            return {start, end};
        }
        std::size_t removal_start = word_start;
        std::size_t removal_end = word_end;

        // Match the TypeScript provider's `orig as local` expansion so a
        // multi-specifier removal cannot leave an invalid `orig as` fragment.
        std::size_t alias_end = removal_start;
        while (alias_end > open + 1 &&
               (text[alias_end - 1] == ' ' || text[alias_end - 1] == '\t')) {
            --alias_end;
        }
        if (alias_end >= open + 3 && text.substr(alias_end - 2, 2) == "as" &&
            (alias_end - 2 == 0 || !is_identifier_continue(text[alias_end - 3]))) {
            std::size_t original_end = alias_end - 2;
            while (original_end > open + 1 &&
                   (text[original_end - 1] == ' ' || text[original_end - 1] == '\t')) {
                --original_end;
            }
            std::size_t original_start = original_end;
            while (original_start > open + 1 &&
                   is_identifier_continue(text[original_start - 1])) {
                --original_start;
            }
            if (original_start < original_end) removal_start = original_start;
        }

        std::size_t cursor = removal_end;
        while (cursor < text.size() && (text[cursor] == ' ' || text[cursor] == '\t')) ++cursor;
        if (cursor < text.size() && text[cursor] == ',') {
            ++cursor;
            while (cursor < text.size() && (text[cursor] == ' ' || text[cursor] == '\t')) ++cursor;
            if (cursor < text.size() && text[cursor] == '\r') ++cursor;
            if (cursor < text.size() && text[cursor] == '\n') ++cursor;
            removal_end = cursor;
        } else {
            std::size_t before = removal_start;
            while (before > open + 1 &&
                   (text[before - 1] == ' ' || text[before - 1] == '\t')) --before;
            if (before > open + 1 && text[before - 1] == ',') {
                removal_start = before - 1;
            } else {
                while (removal_end < close &&
                       (text[removal_end] == ' ' || text[removal_end] == '\t')) ++removal_end;
            }
        }

        std::string remaining;
        remaining.reserve((removal_start - (open + 1)) + (close - removal_end));
        remaining.append(text.substr(open + 1, removal_start - (open + 1)));
        remaining.append(text.substr(removal_end, close - removal_end));
        if (trim_ascii(remaining).empty()) return {start, end};
        return {removal_start, removal_end};
    }

    std::string selection_ranges(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* positions = params ? yyjson_obj_get(params, "positions") : nullptr;
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !positions || !yyjson_is_arr(positions)) return "[]";
        const auto document = documents_.find(uri);
        if (document == documents_.end()) return "[]";

        struct Delimiter {
            std::size_t start;
            std::size_t end;
        };
        std::vector<Delimiter> delimiters;
        std::vector<std::pair<char, std::size_t>> stack;
        auto matches = [](char open, char close) {
            return (open == '(' && close == ')') ||
                   (open == '{' && close == '}') ||
                   (open == '[' && close == ']');
        };
        bool in_string = false;
        char quote = 0;
        for (std::size_t index = 0; index < document->second.text.size(); ++index) {
            const char current = document->second.text[index];
            if (in_string) {
                if (current == '\\') {
                    ++index;
                } else if (current == quote) {
                    in_string = false;
                }
                continue;
            }
            if (current == '"' || current == '\'') {
                in_string = true;
                quote = current;
                continue;
            }
            if (current == '/' && index + 1 < document->second.text.size() &&
                document->second.text[index + 1] == '/') {
                const std::size_t newline = document->second.text.find('\n', index + 2);
                index = newline == std::string::npos ? document->second.text.size() : newline;
                continue;
            }
            if (current == '/' && index + 1 < document->second.text.size() &&
                document->second.text[index + 1] == '*') {
                const std::size_t end = document->second.text.find("*/", index + 2);
                index = end == std::string::npos ? document->second.text.size() : end + 1;
                continue;
            }
            if (current == '(' || current == '{' || current == '[') {
                stack.push_back({current, index});
            } else if (current == ')' || current == '}' || current == ']') {
                if (!stack.empty() && matches(stack.back().first, current)) {
                    delimiters.push_back({stack.back().second, index + 1});
                    stack.pop_back();
                }
            }
        }

        std::string result = "[";
        for (std::size_t position_index = 0;
             position_index < yyjson_arr_size(positions); ++position_index) {
            if (position_index) result += ',';
            yyjson_val* position = yyjson_arr_get(positions, position_index);
            const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
            const std::size_t character =
                static_cast<std::size_t>(integer_value(position, "character", 0));
            const std::size_t offset = std::min(line_offset(document->second.text, line) +
                                                     character,
                                                 document->second.text.size());
            std::vector<Delimiter> ranges;
            if (ranges.empty() && offset < document->second.text.size()) {
                std::size_t identifier_start = offset;
                while (identifier_start > 0 &&
                       (std::isalnum(static_cast<unsigned char>(document->second.text[identifier_start - 1])) ||
                        document->second.text[identifier_start - 1] == '_')) {
                    --identifier_start;
                }
                std::size_t identifier_end = offset;
                while (identifier_end < document->second.text.size() &&
                       (std::isalnum(static_cast<unsigned char>(document->second.text[identifier_end])) ||
                        document->second.text[identifier_end] == '_')) {
                    ++identifier_end;
                }
                if (identifier_start < identifier_end) {
                    ranges.push_back({identifier_start, identifier_end});
                }
            }
            std::sort(delimiters.begin(), delimiters.end(), [](const Delimiter& left,
                                                               const Delimiter& right) {
                const std::size_t left_size = left.end - left.start;
                const std::size_t right_size = right.end - right.start;
                return left_size < right_size;
            });
            for (const Delimiter& delimiter : delimiters) {
                if (offset >= delimiter.start && offset <= delimiter.end &&
                    (ranges.empty() || ranges.back().start != delimiter.start ||
                     ranges.back().end != delimiter.end)) {
                    ranges.push_back(delimiter);
                }
            }
            const std::size_t line_start = line_offset(document->second.text, line);
            std::size_t line_end = document->second.text.find('\n', line_start);
            if (line_end == std::string::npos) line_end = document->second.text.size();
            if (ranges.empty() || ranges.back().start != line_start ||
                ranges.back().end != line_end) {
                ranges.push_back({line_start, line_end});
            }
            const std::size_t outermost = ranges.size() - 1;
            std::string chain = "{\"range\":" +
                                offset_range_json(document->second.text, ranges[outermost].start,
                                                   ranges[outermost].end) + "}";
            for (std::size_t index = outermost; index-- > 0;) {
                chain = "{\"range\":" +
                        offset_range_json(document->second.text, ranges[index].start,
                                           ranges[index].end) +
                        ",\"parent\":" + chain + "}";
            }
            result += chain;
        }
        return result + "]";
    }

    std::string code_actions(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* context = nested_object(params, "context");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "[]";
        const auto document = documents_.find(uri);
        if (document == documents_.end()) return "[]";

        yyjson_val* only = context ? yyjson_obj_get(context, "only") : nullptr;
        const bool has_only = only && yyjson_is_arr(only);
        bool wants_organize_imports = !has_only;
        bool wants_quickfix = !has_only;
        bool wants_extract = !has_only;
        if (has_only) {
            wants_organize_imports = false;
            wants_quickfix = false;
            wants_extract = false;
            for (std::size_t index = 0; index < yyjson_arr_size(only); ++index) {
                yyjson_val* value = yyjson_arr_get(only, index);
                const char* kind = value && yyjson_is_str(value) ? yyjson_get_str(value) : nullptr;
                if (!kind) continue;
                const std::string_view code_action_kind(kind);
                if (code_action_kind == "source" ||
                    code_action_kind == "source.organizeImports") {
                    wants_organize_imports = true;
                }
                wants_quickfix = wants_quickfix || code_action_kind == "quickfix";
                wants_extract = wants_extract || code_action_kind == "refactor" ||
                                 code_action_kind == "refactor.extract";
            }
        }

        const std::string refactor_actions =
            (wants_quickfix || wants_extract) ? refactor_code_actions(params, document->second) : "[]";
        if (!wants_organize_imports) return refactor_actions;

        const std::string& source = document->second.text;
        std::vector<std::string> organize_edits;
        std::vector<OrganizedImportLine> import_lines;
        std::size_t first_start = std::string::npos;
        std::size_t block_end = std::string::npos;

        auto flush_import_block = [&]() {
            if (import_lines.size() < 2 || first_start == std::string::npos ||
                block_end == std::string::npos) {
                import_lines.clear();
                first_start = std::string::npos;
                block_end = std::string::npos;
                return;
            }
            std::vector<OrganizedImportLine> sorted = import_lines;
            std::sort(sorted.begin(), sorted.end(), [](const OrganizedImportLine& left,
                                                       const OrganizedImportLine& right) {
                if (left.path != right.path) return left.path < right.path;
                if (left.kind != right.kind) return left.kind < right.kind;
                return left.formatted < right.formatted;
            });
            bool already_sorted = sorted.size() == import_lines.size();
            for (std::size_t index = 0; already_sorted && index < sorted.size(); ++index) {
                already_sorted = sorted[index].formatted == import_lines[index].formatted;
            }
            if (!already_sorted) {
                std::string replacement;
                for (std::size_t index = 0; index < sorted.size(); ++index) {
                    if (index) replacement += '\n';
                    replacement += sorted[index].formatted;
                }
                if (block_end > first_start && source[block_end - 1] == '\n') replacement += '\n';
                organize_edits.push_back(
                    "{\"range\":" + range_json(location_at_offset(source, first_start),
                                                     location_at_offset(source, block_end)) +
                    ",\"newText\":" + json_string(replacement) + "}");
            }
            import_lines.clear();
            first_start = std::string::npos;
            block_end = std::string::npos;
        };

        std::size_t cursor = 0;
        while (cursor <= source.size()) {
            const std::size_t newline = source.find('\n', cursor);
            const std::size_t end = newline == std::string::npos ? source.size() : newline;
            std::size_t first = cursor;
            while (first < end && (source[first] == ' ' || source[first] == '\t')) ++first;
            const bool is_import = source.compare(first, 6, "import") == 0 &&
                                   (first + 6 == end || std::isspace(
                                       static_cast<unsigned char>(source[first + 6])) ||
                                    source[first + 6] == '{');
            if (is_import) {
                if (first_start == std::string::npos) first_start = cursor;
                OrganizedImportLine import_line;
                const std::string_view raw_line(source.data() + cursor, end - cursor);
                if (!normalize_import_line(raw_line, import_line)) {
                    import_line.original = std::string(raw_line);
                    import_line.formatted = import_line.original;
                    import_line.path = import_line.original;
                }
                import_lines.push_back(std::move(import_line));
                block_end = newline == std::string::npos ? end : newline + 1;
            } else if (first_start != std::string::npos && first != end) {
                flush_import_block();
            }
            if (newline == std::string::npos) break;
            cursor = newline + 1;
        }
        flush_import_block();
        if (organize_edits.empty()) return refactor_actions;
        std::string edit_list;
        for (std::size_t index = 0; index < organize_edits.size(); ++index) {
            if (index) edit_list += ',';
            edit_list += organize_edits[index];
        }
        const std::string organize_imports_action =
            "[{\"title\":\"Organize Imports\",\"kind\":\"source.organizeImports\",\"edit\":{\"changes\":{" +
            json_string(uri) + ":[" + edit_list + "]}}}]";
        if (refactor_actions.size() <= 2) return organize_imports_action;

        std::string merged = "[";
        merged += refactor_actions.substr(1, refactor_actions.size() - 2);
        merged += ',';
        merged += organize_imports_action.substr(1, organize_imports_action.size() - 2);
        merged += ']';
        return merged;
    }

    static std::size_t offset_from_position(const std::string& text, yyjson_val* position) {
        if (!position) return 0;
        const std::size_t line = static_cast<std::size_t>(integer_value(position, "line", 0));
        const std::size_t character = static_cast<std::size_t>(integer_value(position, "character", 0));
        return std::min(line_offset(text, line) + character, text.size());
    }

    static std::string action_edit(std::string_view range, std::string_view new_text) {
        return "{\"range\":" + std::string(range) +
               ",\"newText\":" + json_string(new_text) + "}";
    }

    static std::string code_action(std::string_view title, std::string_view kind,
                                   std::string_view uri, const std::string& edits,
                                   std::string_view diagnostics = {}) {
        return "{\"title\":" + json_string(title) +
               ",\"kind\":" + json_string(kind) +
               (diagnostics.empty() ? std::string() :
                ",\"diagnostics\":[" + std::string(diagnostics) + "]") +
               ",\"edit\":{\"changes\":{" + json_string(uri) + ":[" + edits + "]}}}";
    }

    std::string refactor_code_actions(yyjson_val* params, const Document& document) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        yyjson_val* context = nested_object(params, "context");
        yyjson_val* range = nested_object(params, "range");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri || !range) return "[]";
        yyjson_val* start = nested_object(range, "start");
        yyjson_val* end = nested_object(range, "end");
        const std::size_t selection_start = offset_from_position(document.text, start);
        const std::size_t selection_end = offset_from_position(document.text, end);
        yyjson_val* only = context ? yyjson_obj_get(context, "only") : nullptr;
        const bool has_only = only && yyjson_is_arr(only);
        bool wants_quickfix = !has_only;
        bool wants_extract = !has_only;
        if (has_only) {
            for (std::size_t index = 0; index < yyjson_arr_size(only); ++index) {
                yyjson_val* value = yyjson_arr_get(only, index);
                const char* kind = value && yyjson_is_str(value) ? yyjson_get_str(value) : nullptr;
                if (!kind) continue;
                wants_quickfix = wants_quickfix || std::string_view(kind) == "quickfix";
                wants_extract = wants_extract || std::string_view(kind) == "refactor" ||
                                 std::string_view(kind) == "refactor.extract";
            }
        }
        std::vector<std::string> actions;
        if (wants_quickfix && context) {
            yyjson_val* diagnostics = yyjson_obj_get(context, "diagnostics");
            if (diagnostics && yyjson_is_arr(diagnostics)) {
                for (std::size_t index = 0; index < yyjson_arr_size(diagnostics); ++index) {
                    yyjson_val* diagnostic = yyjson_arr_get(diagnostics, index);
                    const char* code = diagnostic ? string_value(diagnostic, "code") : nullptr;
                    yyjson_val* diagnostic_range = diagnostic
                                                       ? nested_object(diagnostic, "range")
                                                       : nullptr;
                    if (!code || !diagnostic_range) continue;
                    yyjson_val* diagnostic_start = nested_object(diagnostic_range, "start");
                    yyjson_val* diagnostic_end = nested_object(diagnostic_range, "end");
                    const std::size_t word_start = offset_from_position(document.text, diagnostic_start);
                    const std::size_t word_end = offset_from_position(document.text, diagnostic_end);
                    if (word_end <= word_start) continue;
                    const std::string word = document.text.substr(word_start, word_end - word_start);
                    std::size_t diagnostic_length = 0;
                    char* diagnostic_raw = yyjson_val_write(diagnostic, YYJSON_WRITE_NOFLAG,
                                                             &diagnostic_length);
                    const std::string diagnostic_json =
                        diagnostic_raw ? std::string(diagnostic_raw, diagnostic_length) : std::string();
                    std::free(diagnostic_raw);
                    if (std::string_view(code) == "undefined-variable") {
                        const std::size_t line_start = document.text.rfind('\n', word_start == 0 ? 0 : word_start - 1);
                        const std::size_t insert = line_start == std::string::npos ? 0 : line_start + 1;
                        const Location insert_location = location_at_offset(document.text, insert);
                        const std::string edit = action_edit(range_json(insert_location, insert_location),
                                                              "let " + word + " = undefined;\n");
                        actions.push_back(code_action("Declare variable '" + word + "'", "quickfix",
                                                      uri, edit, diagnostic_json));
                    } else if (std::string_view(code) == "missing-import") {
                        const std::string edit = action_edit(
                            offset_range_json(document.text, 0, 0),
                            "import { " + word + " } from \"module\";\n");
                        actions.push_back(code_action("Import '" + word + "'", "quickfix", uri, edit,
                                                      diagnostic_json));
                    } else if (std::string_view(code) == "unused-import") {
                        const auto [remove_start, remove_end] =
                            unused_import_delete_range(document.text, word_start, word_end);
                        const std::string edit = action_edit(
                            offset_range_json(document.text, remove_start, remove_end), "");
                        actions.push_back(code_action("Remove unused import '" + word + "'",
                                                      "quickfix", uri, edit, diagnostic_json));
                        const std::string prefix = action_edit(
                            offset_range_json(document.text, word_start, word_end), "_" + word);
                        actions.push_back(code_action("Prefix with underscore", "quickfix", uri, prefix,
                                                      diagnostic_json));
                    } else if (std::string_view(code) == "unused-variable" ||
                               std::string_view(code) == "unused-function" ||
                               std::string_view(code) == "unused-parameter" ||
                               std::string_view(code) == "unreachable-code") {
                        const auto [remove_start, remove_end] =
                            line_delete_range(document.text, word_start);
                        std::string label;
                        if (std::string_view(code) == "unreachable-code") {
                            label = "Remove unreachable code";
                        } else {
                            const char* kind = std::string_view(code) == "unused-function"
                                                   ? "function"
                                                   : std::string_view(code) == "unused-parameter"
                                                         ? "parameter"
                                                         : "variable";
                            label = "Remove unused " + std::string(kind) + " '" + word + "'";
                        }
                        const std::string edit = action_edit(
                            offset_range_json(document.text, remove_start, remove_end), "");
                        actions.push_back(code_action(label, "quickfix", uri, edit, diagnostic_json));
                        if (std::string_view(code) != "unreachable-code") {
                            const std::string prefix = action_edit(
                                offset_range_json(document.text, word_start, word_end), "_" + word);
                            actions.push_back(code_action("Prefix with underscore", "quickfix", uri, prefix,
                                                          diagnostic_json));
                        }
                    }
                }
            }
        }
        if (wants_extract && selection_end > selection_start) {
            const std::string raw = document.text.substr(selection_start, selection_end - selection_start);
            const std::size_t left = raw.find_first_not_of(" \t\r\n");
            const std::size_t right = raw.find_last_not_of(" \t\r\n");
            if (left != std::string::npos && right != std::string::npos) {
                const std::string expression = raw.substr(left, right - left + 1);
                bool bare_identifier = !expression.empty() &&
                                       (std::isalpha(static_cast<unsigned char>(expression.front())) ||
                                        expression.front() == '_');
                for (char character : expression) {
                    if (!(std::isalnum(static_cast<unsigned char>(character)) || character == '_')) {
                        bare_identifier = false;
                        break;
                    }
                }
                const std::size_t line_start = document.text.rfind('\n', selection_start == 0 ? 0 : selection_start - 1);
                const std::size_t insert = line_start == std::string::npos ? 0 : line_start + 1;
                std::size_t line_indent = insert;
                while (line_indent < document.text.size() &&
                       (document.text[line_indent] == ' ' || document.text[line_indent] == '\t')) ++line_indent;
                const std::string indent = document.text.substr(insert, line_indent - insert);
                if (!bare_identifier) {
                    const std::string function_name =
                        next_unique_binding_name(document.text, "extractedFn");
                    const bool statement_block = is_extractable_statement_block(expression);
                    const bool expression_value = is_extractable_expression(expression);
                    const std::set<std::string> declared = statement_block
                                                               ? declared_statement_names(expression)
                                                               : std::set<std::string>{};
                    const DocumentSymbol* scope_enclosing =
                        enclosing_function_symbol(document, selection_start);
                    bool statement_scope_valid = true;
                    if (statement_block && scope_enclosing) {
                        const std::size_t after_end = std::min(scope_enclosing->end.offset,
                                                               document.text.size());
                        const std::size_t after_start = std::min(selection_end, after_end);
                        const std::string_view after = std::string_view(document.text).substr(
                            after_start, after_end - after_start);
                        for (const std::string& name : declared) {
                            if (identifier_appears_in(after, name)) {
                                statement_scope_valid = false;
                                break;
                            }
                        }
                    }
                    const std::vector<std::string> all_captured =
                        captured_function_parameters(document, selection_start, expression);
                    std::vector<std::string> captured;
                    for (const std::string& name : all_captured) {
                        if (!declared.contains(name)) captured.push_back(name);
                    }
                    std::string parameter_list;
                    std::string argument_list;
                    for (std::size_t index = 0; index < captured.size(); ++index) {
                        if (index) {
                            parameter_list += ", ";
                            argument_list += ", ";
                        }
                        parameter_list += captured[index] + ": any";
                        argument_list += captured[index];
                    }
                    const std::string replace_range = offset_range_json(document.text, selection_start, selection_end);
                    const DocumentSymbol* enclosing =
                        enclosing_function_symbol(document, selection_start);
                    const std::size_t function_insert = enclosing
                                                             ? document.text.rfind('\n', enclosing->start.offset == 0
                                                                                              ? 0
                                                                                              : enclosing->start.offset - 1) + 1
                                                             : insert;
                    const std::string function_indent = enclosing
                                                             ? document.text.substr(function_insert,
                                                                                     [&]() {
                                                                                         std::size_t end = function_insert;
                                                                                         while (end < document.text.size() &&
                                                                                                (document.text[end] == ' ' ||
                                                                                                 document.text[end] == '\t')) ++end;
                                                                                         return end - function_insert;
                                                                                     }())
                                                             : indent;
                    std::string function_body;
                    if (statement_block) {
                        std::size_t body_start = 0;
                        while (body_start <= expression.size()) {
                            const std::size_t body_end = expression.find('\n', body_start);
                            const std::size_t end = body_end == std::string::npos
                                                        ? expression.size()
                                                        : body_end;
                            std::size_t first_non_space = body_start;
                            while (first_non_space < end &&
                                   (expression[first_non_space] == ' ' ||
                                    expression[first_non_space] == '\t')) ++first_non_space;
                            if (first_non_space < end) {
                                function_body += function_indent + "    " +
                                                 expression.substr(first_non_space, end - first_non_space);
                            }
                            function_body += '\n';
                            if (body_end == std::string::npos) break;
                            body_start = body_end + 1;
                        }
                    } else {
                        function_body = function_indent + "    return " + expression + "\n";
                    }
                    const std::string function_text = function_indent + "func " + function_name + "(" +
                                                      parameter_list + ") {\n" + function_body +
                                                      function_indent + "}\n\n";
                    const std::string replacement =
                        (statement_block && statement_block_ends_with_return(expression)
                             ? "return " : "") +
                        function_name + "(" + argument_list + ")";
                    if (statement_scope_valid && (statement_block || expression_value)) {
                        const std::string function_edit =
                            action_edit(offset_range_json(document.text, function_insert, function_insert),
                                        function_text) + "," + action_edit(replace_range, replacement);
                        actions.push_back(code_action("Extract function '" + function_name + "'",
                                                      "refactor.extract", uri, function_edit));
                    }
                    if (!statement_block && expression_value && statement_scope_valid) {
                        const std::string name =
                            next_unique_binding_name(document.text, "extracted");
                        const std::string insert_range = offset_range_json(document.text, insert, insert);
                        const std::string variable_edit = action_edit(insert_range,
                            indent + "let " + name + " = " + expression + "\n") + "," +
                            action_edit(replace_range, name);
                        actions.insert(actions.end() - 1,
                                       code_action("Extract variable '" + name + "'",
                                                   "refactor.extract", uri, variable_edit));
                    }
                }
            }
        }
        std::string result = "[";
        for (std::size_t index = 0; index < actions.size(); ++index) {
            if (index) result += ',';
            result += actions[index];
        }
        return result + ']';
    }

    std::string folding_ranges(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "[]";
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return "[]";
        std::set<FoldSpan> folds;
        std::vector<const DocumentSymbol*> flat;
        flatten_symbols(it->second.symbols, flat);
        for (const DocumentSymbol* symbol : flat) {
            if (!symbol || symbol->end.line <= symbol->start.line) continue;
            fold_add_span(folds, symbol->start, symbol->end);
        }
        // Control-flow / block folds match the TypeScript AST walker
        // (if/while/for/try/match), not only declaration symbols.
        Arena* arena = arena_create(1024 * 1024);
        if (arena) {
            vj::parser::ParserSession* parser =
                vj::parser::ParserSession::create(it->second.text.c_str(), arena);
            if (parser) {
                parser->set_suppress_diagnostics(true);
                ASTProgram* program = parser->parse_program();
                // Keep recovered AST folds even when syntax errors remain.
                if (program) fold_collect_program(program, folds);
                vj::parser::ParserSession::destroy(parser);
            }
            arena_destroy(arena);
        }
        fold_collect_comments(it->second.text, folds);
        std::string result = "[";
        bool first = true;
        for (const FoldSpan& fold : folds) {
            if (!first) result += ',';
            first = false;
            result += "{\"startLine\":" + std::to_string(fold.start_line) +
                      ",\"endLine\":" + std::to_string(fold.end_line) +
                      ",\"kind\":" + json_string(fold.kind) + "}";
        }
        return result + ']';
    }

    static int semantic_token_type(int symbol_kind) {
        switch (symbol_kind) {
            case 2:
            case 3: return 0;   // namespace/module
            case 5: return 2;    // class
            case 6: return 12;   // method
            case 7:
            case 8: return 9;    // property/field
            case 10: return 3;   // enum
            case 11: return 4;   // interface
            case 12: return 11;  // function
            case 22: return 10;  // enum member
            case 23: return 5;   // struct
            case 26: return 6;   // type parameter
            case 13:
            case 14:
            default: return 8;   // variable/constant
        }
    }

    std::string semantic_tokens(yyjson_val* params) {
        if (active_request_cancelled()) return "{\"data\":[]}";
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "{\"data\":[]}";
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return "{\"data\":[]}";

        struct Token {
            std::size_t line;
            std::size_t character;
            std::size_t length;
            int type;
            int modifiers;
        };
        std::vector<Token> tokens;
        for (const SymbolOccurrence& occurrence : it->second.references) {
            if (occurrence.name.empty()) continue;
            tokens.push_back({occurrence.location.line > 0 ? occurrence.location.line - 1 : 0,
                              occurrence.location.column > 0 ? occurrence.location.column - 1 : 0,
                              occurrence.name.size(), 8, 0});
        }
        std::vector<const DocumentSymbol*> flat;
        flatten_symbols(it->second.symbols, flat);
        for (const DocumentSymbol* symbol : flat) {
            if (!symbol || symbol->name.empty()) continue;
            tokens.push_back({symbol->start.line > 0 ? symbol->start.line - 1 : 0,
                              symbol->start.column > 0 ? symbol->start.column - 1 : 0,
                              symbol->name.size(), semantic_token_type(symbol->kind), 3});
        }
        std::sort(tokens.begin(), tokens.end(), [](const Token& left, const Token& right) {
            if (left.line != right.line) return left.line < right.line;
            if (left.character != right.character) return left.character < right.character;
            if (left.length != right.length) return left.length < right.length;
            return left.type < right.type;
        });
        tokens.erase(std::unique(tokens.begin(), tokens.end(), [](const Token& left, const Token& right) {
            return left.line == right.line && left.character == right.character &&
                   left.length == right.length && left.type == right.type &&
                   left.modifiers == right.modifiers;
        }), tokens.end());

        std::string result = "{\"data\":[";
        std::size_t previous_line = 0;
        std::size_t previous_character = 0;
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            const Token& token = tokens[i];
            if (i) result += ',';
            const std::size_t delta_line = token.line - previous_line;
            const std::size_t delta_character = delta_line == 0
                                                     ? token.character - previous_character
                                                     : token.character;
            result += std::to_string(delta_line) + "," + std::to_string(delta_character) + "," +
                      std::to_string(token.length) + "," + std::to_string(token.type) + "," +
                      std::to_string(token.modifiers);
            previous_line = token.line;
            previous_character = token.character;
        }
        return result + "]}";
    }

    std::string workspace_symbols(yyjson_val* params) {
        const char* query_value = string_value(params, "query");
        const std::string query = lower_ascii(query_value ? query_value : "");
        std::string result = "[";
        bool first = true;
        for (const auto& [uri, document] : documents_) {
            if (active_request_cancelled()) return "[]";
            const std::vector<DocumentSymbol> symbols = parse_symbols(document);
            std::vector<const DocumentSymbol*> flat;
            flatten_symbols(symbols, flat);
            std::set<std::string> emitted_bindings;
            std::set<std::string> declared_type_names;
            for (const DocumentSymbol* symbol : flat) {
                if (symbol->name.empty() || symbol->kind == 9) continue;
                const bool zero_range = symbol->start.line == symbol->end.line &&
                                        symbol->start.column == symbol->end.column;
                if (zero_range && is_type_symbol(*symbol)) continue;
                if (is_type_symbol(*symbol) && declared_type_names.contains(symbol->name)) continue;
                if (is_type_symbol(*symbol)) declared_type_names.insert(symbol->name);
                if (!query.empty() && lower_ascii(symbol->name).find(query) == std::string::npos) continue;
                const Location selection = find_binding_name_location(document.text, symbol->name,
                                                                       symbol->start);
                Location range_end = symbol->end;
                if (zero_range) {
                    range_end = selection;
                    if (range_end.column > 0) range_end.column += symbol->name.size();
                }
                if (!first) result += ',';
                first = false;
                emitted_bindings.insert(symbol->name + "@" + std::to_string(selection.line) +
                                        ":" + std::to_string(selection.column));
                result += "{\"name\":" + json_string(symbol->name) +
                          ",\"kind\":" + std::to_string(symbol->kind) +
                          ",\"location\":{\"uri\":" + json_string(uri) +
                          ",\"range\":{\"start\":" +
                          position_json(selection.line > 0 ? selection.line - 1 : 0,
                                        selection.column > 0 ? selection.column - 1 : 0) +
                          ",\"end\":" +
                          position_json(range_end.line > 0 ? range_end.line - 1 : 0,
                                        range_end.column > 0 ? range_end.column - 1 : 0) + "}}}";
            }
            for (const IndexedBinding& binding : document.bindings) {
                if (binding.name.empty() ||
                    declared_type_names.contains(binding.name) ||
                    binding.symbol_id.find("#type=") != std::string::npos ||
                    (!query.empty() && lower_ascii(binding.name).find(query) == std::string::npos)) {
                    continue;
                }
                const Location selection = find_binding_name_location(document.text, binding.name,
                                                                       binding.location);
                const std::string key = binding.name + "@" + std::to_string(selection.line) +
                                        ":" + std::to_string(selection.column);
                if (!emitted_bindings.insert(key).second) continue;
                Location range_end = selection;
                if (range_end.column > 0) range_end.column += binding.name.size();
                if (!first) result += ',';
                first = false;
                result += "{\"name\":" + json_string(binding.name) +
                          ",\"kind\":13,\"location\":{\"uri\":" + json_string(uri) +
                          ",\"range\":{\"start\":" +
                          position_json(selection.line > 0 ? selection.line - 1 : 0,
                                        selection.column > 0 ? selection.column - 1 : 0) +
                          ",\"end\":" +
                          position_json(range_end.line > 0 ? range_end.line - 1 : 0,
                                        range_end.column > 0 ? range_end.column - 1 : 0) + "}}}";
            }
        }
        return result + ']';
    }

    std::string format_document(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "[]";
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return "[]";

        Arena* arena = arena_create(1024 * 1024);
        if (!arena) return "[]";
        vj::parser::ParserSession* parser =
            vj::parser::ParserSession::create(it->second.text.c_str(), arena);
        if (!parser) {
            arena_destroy(arena);
            return "[]";
        }
        parser->set_suppress_diagnostics(true);
        ASTProgram* program = parser->parse_program();
        if (!program || parser->has_errors()) {
            vj::parser::ParserSession::destroy(parser);
            arena_destroy(arena);
            return "[]";
        }
        VjFormatter* formatter = vj_formatter_create(arena);
        const char* formatted = formatter ?
            vj_formatter_format_ast_program(formatter, program, it->second.text.c_str()) : nullptr;
        if (!formatted || std::string_view(formatted) == it->second.text) {
            vj::parser::ParserSession::destroy(parser);
            arena_destroy(arena);
            return "[]";
        }
        const std::size_t end_line = static_cast<std::size_t>(
            std::count(it->second.text.begin(), it->second.text.end(), '\n'));
        const std::size_t last_newline = it->second.text.rfind('\n');
        const std::size_t end_character = last_newline == std::string::npos
                                              ? it->second.text.size()
                                              : it->second.text.size() - last_newline - 1;
        const std::string result = "[{\"range\":{\"start\":{\"line\":0,\"character\":0},"
                                   "\"end\":{\"line\":" + std::to_string(end_line) +
                                   ",\"character\":" + std::to_string(end_character) +
                                   "}},\"newText\":" + json_string(formatted) + "}]";
        vj::parser::ParserSession::destroy(parser);
        arena_destroy(arena);
        return result;
    }

    std::string document_symbols(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return "[]";
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return "[]";

        const std::vector<DocumentSymbol> symbols = parse_symbols(it->second);
        std::string result = "[";
        for (std::size_t i = 0; i < symbols.size(); ++i) {
            if (i) result += ',';
            result += symbol_json(symbols[i]);
        }
        result += ']';
        return result;
    }

    void did_open(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        const char* text = text_document ? string_value(text_document, "text") : nullptr;
        if (!uri || !text) return;
        const std::int64_t version = integer_value(text_document, "version", 0);
        if (std::strlen(text) > kMaxDocumentBytes ||
            !can_store_document(uri, std::strlen(text))) {
            publish_resource_diagnostic(uri, version);
            return;
        }
        Document& document = documents_[uri];
        const std::uint64_t next_generation = document.generation + 1;
        document.text = text;
        document.version = version;
        document.generation = next_generation == 0 ? 1 : next_generation;
        document.open = true;
        document.from_disk = false;
        reindex_document(uri, document);
        ensure_import_documents(uri);
        publish_diagnostics(uri);
    }

    void did_change(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        yyjson_val* changes = params ? yyjson_obj_get(params, "contentChanges") : nullptr;
        if (!uri || !changes || !yyjson_is_arr(changes) || yyjson_arr_size(changes) == 0) return;
        yyjson_val* first = yyjson_arr_get_first(changes);
        const char* text = first ? string_value(first, "text") : nullptr;
        if (!text) return;
        const std::int64_t incoming_version = integer_value(text_document, "version", 0);
        const auto existing = documents_.find(uri);
        if (existing != documents_.end() && existing->second.open &&
            incoming_version <= existing->second.version) return;
        if (std::strlen(text) > kMaxDocumentBytes ||
            !can_store_document(uri, std::strlen(text))) {
            publish_resource_diagnostic(uri, incoming_version);
            return;
        }
        Document& document = documents_[uri];
        const std::uint64_t next_generation = document.generation + 1;
        document.text = text;
        document.version = incoming_version;
        document.generation = next_generation == 0 ? 1 : next_generation;
        document.open = true;
        document.from_disk = false;
        reindex_document(uri, document);
        ensure_import_documents(uri);
        publish_diagnostics(uri);
    }

    void did_close(yyjson_val* params) {
        yyjson_val* text_document = nested_object(params, "textDocument");
        const char* uri = text_document ? string_value(text_document, "uri") : nullptr;
        if (!uri) return;
        documents_.erase(uri);
        (void)ensure_disk_document(uri);
        write_notification("textDocument/publishDiagnostics",
                           "{\"uri\":" + json_string(uri) + ",\"diagnostics\":[]}");
    }

    void did_change_watched_files(yyjson_val* params) {
        yyjson_val* changes = params ? yyjson_obj_get(params, "changes") : nullptr;
        if (!changes || !yyjson_is_arr(changes)) return;
        std::vector<std::pair<std::string, std::int64_t>> changed;
        const std::size_t count = yyjson_arr_size(changes);
        for (std::size_t i = 0; i < count; ++i) {
            yyjson_val* change = yyjson_arr_get(changes, i);
            const char* uri = change ? string_value(change, "uri") : nullptr;
            if (!uri) continue;
            changed.push_back({uri, integer_value(change, "type", 2)});
        }
        for (const auto& [uri, type] : changed) {
            const auto existing = documents_.find(uri);
            if (existing != documents_.end() && existing->second.open) continue;
            documents_.erase(uri);
            if (type != 3) (void)ensure_disk_document(uri);
        }
        for (const auto& [dependent_uri, document] : documents_) {
            bool affected = false;
            for (const ImportBinding& import : document.imports) {
                for (const auto& [uri, type] : changed) {
                    if (type != 3 && import.target_uri == uri) affected = true;
                }
            }
            if (!affected) continue;
            auto dependent = documents_.find(dependent_uri);
            if (dependent == documents_.end()) continue;
            reindex_document(dependent_uri, dependent->second);
            if (dependent->second.open) publish_diagnostics(dependent_uri);
        }
    }

    // Mirror module_build_symbol_table + module_resolve_reexports collision rules so
    // LSP surfaces the same Conflicting* finalize errors the module loader owns.
    bool detect_reexport_collision(std::string_view uri, const ASTProgram* program,
                                   std::string& message, Location& location) const {
        if (!program) return false;
        std::set<std::string> claimed;

        auto claim_local = [&](const std::string& name) {
            if (!name.empty()) claimed.insert(name);
        };
        auto claim_reexport = [&](const std::string& name, const Location& at,
                                  const char* conflict_message) -> bool {
            if (name.empty()) return true;
            if (!claimed.insert(name).second) {
                message = conflict_message;
                location = at;
                return false;
            }
            return true;
        };

        auto local_declaration_name = [&](const ASTDecl* decl) -> std::string {
            if (!decl) return {};
            switch (decl->type) {
                case DECL_FUNCTION:
                    return symbol_name(decl->as.func.name, decl->as.func.name_length);
                case DECL_VARIABLE:
                    return symbol_name(decl->as.var.name, decl->as.var.name_length);
                case DECL_STRUCT:
                    return symbol_name(decl->as.struct_decl.name,
                                       decl->as.struct_decl.name_length);
                case DECL_ENUM:
                    return symbol_name(decl->as.enum_decl.name,
                                       decl->as.enum_decl.name_length);
                case DECL_TYPE_ALIAS:
                    return symbol_name(decl->as.type_alias.name,
                                       decl->as.type_alias.name_length);
                case DECL_INTERFACE:
                    return symbol_name(decl->as.interface_decl.name,
                                       decl->as.interface_decl.name_length);
                default:
                    return {};
            }
        };

        for (std::size_t i = 0; i < program->decl_count; ++i) {
            const ASTDecl* decl = program->declarations[i];
            if (!decl) continue;
            if (decl->type == DECL_FUNCTION && decl->as.func.is_exported) {
                claim_local(local_declaration_name(decl));
            } else if (decl->type == DECL_EXPORT && decl->as.export_decl &&
                       decl->as.export_decl->kind == EXPORT_DECLARATION) {
                claim_local(local_declaration_name(
                    decl->as.export_decl->as.decl.declaration));
            }
        }
        for (std::size_t i = 0; i < program->export_count; ++i) {
            const VJExportDecl* export_decl = program->exports[i];
            if (!export_decl) continue;
            if (export_decl->kind == EXPORT_DECLARATION &&
                export_decl->as.decl.declaration) {
                claim_local(local_declaration_name(export_decl->as.decl.declaration));
                continue;
            }
            if (export_decl->kind == EXPORT_NAMED && !export_decl->as.named.from_module) {
                for (std::size_t j = 0; j < export_decl->as.named.specifier_count; ++j) {
                    const VJExportSpecifier& specifier = export_decl->as.named.specifiers[j];
                    const std::string public_name =
                        specifier.alias && specifier.alias_length > 0
                            ? symbol_name(specifier.alias, specifier.alias_length)
                            : symbol_name(specifier.name, specifier.name_length);
                    claim_local(public_name);
                }
            }
        }

        for (std::size_t i = 0; i < program->export_count; ++i) {
            const VJExportDecl* export_decl = program->exports[i];
            if (!export_decl) continue;
            if (export_decl->kind == EXPORT_NAMED && export_decl->as.named.from_module) {
                for (std::size_t j = 0; j < export_decl->as.named.specifier_count; ++j) {
                    const VJExportSpecifier& specifier = export_decl->as.named.specifiers[j];
                    const std::string public_name =
                        specifier.alias && specifier.alias_length > 0
                            ? symbol_name(specifier.alias, specifier.alias_length)
                            : symbol_name(specifier.name, specifier.name_length);
                    if (!claim_reexport(public_name, export_decl->location,
                                        "Conflicting named re-export")) {
                        return true;
                    }
                }
            } else if (export_decl->kind == EXPORT_ALL &&
                       export_decl->as.reexport.from_module) {
                const std::string target_uri = resolve_relative_uri(
                    uri, std::string_view(export_decl->as.reexport.from_module,
                                          export_decl->as.reexport.from_module_length));
                if (target_uri.empty()) continue;
                const auto target = documents_.find(target_uri);
                if (target == documents_.end()) continue;
                std::set<std::string> exported_names;
                for (const DocumentSymbol& symbol : target->second.symbols) {
                    if (!symbol.name.empty() && symbol.name != "default") {
                        exported_names.insert(symbol.name);
                    }
                }
                for (const FunctionSignature& signature : target->second.signatures) {
                    if (!signature.name.empty() && signature.name != "default") {
                        exported_names.insert(signature.name);
                    }
                }
                for (const std::string& name : exported_names) {
                    if (!claim_reexport(name, export_decl->location,
                                        "Conflicting export-all symbol")) {
                        return true;
                    }
                }
            } else if (export_decl->kind == EXPORT_ALL_AS &&
                       export_decl->as.reexport.alias) {
                const std::string alias = symbol_name(export_decl->as.reexport.alias,
                                                      export_decl->as.reexport.alias_length);
                if (!claim_reexport(alias, export_decl->location,
                                    "Conflicting namespace re-export")) {
                    return true;
                }
            }
        }
        return false;
    }

    void publish_diagnostics(const std::string& uri) {
        const auto it = documents_.find(uri);
        if (it == documents_.end()) return;
        const Document& document = it->second;
        Arena* arena = arena_create(1024 * 1024);
        if (!arena) return;
        vj::parser::ParserSession* parser =
            vj::parser::ParserSession::create(document.text.c_str(), arena);
        if (!parser) {
            arena_destroy(arena);
            return;
        }
        parser->set_suppress_diagnostics(true);
        ASTProgram* program = parser->parse_program();

        std::string diagnostics = "[]";
        if (parser->has_errors()) {
            const char* message = parser->error_message();
            const char* lexeme = parser->error_lexeme();
            const std::size_t lexeme_length = parser->error_lexeme_length();
            const vj::parser::ParserTokenLocation location = parser->error_location();
            std::size_t line = location.line > 0 ? location.line - 1 : 0;
            std::size_t character = location.column > 0 ? location.column - 1 : 0;
            std::size_t end_character = character + (lexeme ? lexeme_length : 1);
            diagnostics = "[{\"range\":{\"start\":" + position_json(line, character) +
                          ",\"end\":" + position_json(line, end_character) +
                          "},\"severity\":1,\"source\":\"vjls/llstar\",\"message\":" +
                          json_string(message ? message : "VJ syntax error") + "}]";
        } else if (document.has_rejected_import) {
            const std::size_t line = document.rejected_import_location.line > 0
                                         ? document.rejected_import_location.line - 1
                                         : 0;
            const std::size_t character = document.rejected_import_location.column > 0
                                              ? document.rejected_import_location.column - 1
                                              : 0;
            diagnostics = "[{\"range\":{\"start\":" + position_json(line, character) +
                          ",\"end\":" + position_json(line, character + 1) +
                          "},\"severity\":1,\"source\":\"vjls/security\",\"message\":\"Rejected relative import path\"}]";
        } else if (document.has_resource_rejection) {
            const std::size_t line = document.resource_rejection_location.line > 0
                                         ? document.resource_rejection_location.line - 1
                                         : 0;
            const std::size_t character = document.resource_rejection_location.column > 0
                                              ? document.resource_rejection_location.column - 1
                                              : 0;
            diagnostics = "[{\"range\":{\"start\":" + position_json(line, character) +
                          ",\"end\":" + position_json(line, character + 1) +
                          "},\"severity\":1,\"source\":\"vjls/resource\",\"message\":\"Imported document exceeds native language-server size limit\"}]";
        } else {
            TypeContext type_context{};
            if (type_context_init(&type_context, arena)) {
                SemanticConfig config = semantic_config_default();
                config.show_all_errors = true;
                SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, &type_context, arena);
                if (analyzer) {
                    (void)semantic_register_builtins(analyzer);
                    const std::string source_path = uri_to_source_path(uri);
                    analyzer->source_path = source_path.c_str();
                    VJModuleLoader* module_loader =
                        static_cast<VJModuleLoader*>(analyzer->module_loader);
                    load_analysis_documents(module_loader, uri, source_path, program);
                    if (program) {
                        (void)semantic_analyze(analyzer, program);
                    }
                    const SemanticError* error = program ? semantic_first_error(analyzer) : nullptr;
                    if (error) {
                        const char* diagnostic_code = "semantic-error";
                        switch (error->code) {
                            case SEMANTIC_ERR_UNDEFINED_SYMBOL:
                                diagnostic_code = "undefined-variable";
                                break;
                            case SEMANTIC_ERR_UNDEFINED_TYPE:
                                diagnostic_code = "undefined-type";
                                break;
                            case SEMANTIC_ERR_TYPE_MISMATCH:
                                diagnostic_code = "type-mismatch";
                                break;
                            case SEMANTIC_ERR_DUPLICATE_DECLARATION:
                                diagnostic_code = "duplicate-declaration";
                                break;
                            default:
                                break;
                        }
                        const std::size_t line = error->line > 0 ? error->line - 1 : 0;
                        const std::size_t character = error->column > 0 ? error->column - 1 : 0;
                        diagnostics = "[{\"range\":{\"start\":" + position_json(line, character) +
                                      ",\"end\":" + position_json(line, character + 1) +
                                      "},\"severity\":1,\"source\":\"vjls/semantic\",\"code\":" +
                                      json_string(diagnostic_code) + ",\"message\":" +
                                      json_string(error->message ? error->message : "VJ semantic error") + "}]";
                    } else {
                        const ASTFuncDecl* workflow_entry = nullptr;
                        for (std::size_t declaration_index = 0;
                             declaration_index < program->decl_count; ++declaration_index) {
                            const ASTDecl* declaration = program->declarations[declaration_index];
                            if (declaration != nullptr && declaration->type == DECL_FUNCTION &&
                                declaration->as.func.name != nullptr &&
                                declaration->as.func.name_length == 7 &&
                                std::memcmp(declaration->as.func.name, "release", 7) == 0) {
                                workflow_entry = &declaration->as.func;
                                break;
                            }
                        }
                        if (workflow_entry != nullptr && workflow_entry->body != nullptr) {
                            const VjWorkflowCompileContext workflow_context{
                                module_loader, source_path.c_str()};
                            VjWorkflowCompileResult workflow_result{};
                            VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
                                program, "release", 7, &workflow_context, &workflow_result);
                            if (workflow == nullptr ||
                                workflow_result.error != VJ_WORKFLOW_COMPILE_OK) {
                                if (workflow != nullptr) vj_workflow_ir_destroy(workflow);
                                const std::size_t line = workflow_entry->body->location.line > 0
                                                             ? workflow_entry->body->location.line - 1
                                                             : 0;
                                const std::size_t character = workflow_entry->body->location.column > 0
                                                                  ? workflow_entry->body->location.column - 1
                                                                  : 0;
                                diagnostics = "[{\"range\":{\"start\":" +
                                              position_json(line, character) +
                                              ",\"end\":" + position_json(line, character + 1) +
                                              "},\"severity\":1,\"source\":\"vjls/semantic\",\"code\":\"workflow-lowering\",\"message\":\"Workflow entry cannot be lowered for the native workflow contract\"}]";
                            } else {
                                vj_workflow_ir_destroy(workflow);
                            }
                        }
                        std::string collision_message;
                        Location collision_location{};
                        if (detect_reexport_collision(uri, program, collision_message,
                                                      collision_location)) {
                            const std::size_t line = collision_location.line > 0
                                                         ? collision_location.line - 1
                                                         : 0;
                            const std::size_t character = collision_location.column > 0
                                                              ? collision_location.column - 1
                                                              : 0;
                            diagnostics =
                                "[{\"range\":{\"start\":" + position_json(line, character) +
                                ",\"end\":" + position_json(line, character + 1) +
                                "},\"severity\":1,\"source\":\"vjls/module\",\"code\":" +
                                json_string("reexport-collision") + ",\"message\":" +
                                json_string(collision_message) + "}]";
                        }
                    }
                    semantic_analyzer_destroy(analyzer);
                }
                type_context_destroy(&type_context);
            }
        }

        std::string params = "{\"uri\":" + json_string(uri) + ",\"version\":" +
                             std::to_string(document.version) + ",\"diagnostics\":" +
                             diagnostics + "}";
        write_notification("textDocument/publishDiagnostics", params);
        vj::parser::ParserSession::destroy(parser);
        arena_destroy(arena);
    }
};

void print_usage() {
    std::cerr << "Usage: vjls --stdio | --version | --self-check\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        print_usage();
        return 2;
    }
    const std::string_view command(argv[1]);
    if (command == "--version") {
        std::cout << "vjls " << kServerVersion <<
                     " language=" << VJ_VERSION_STRING <<
                     " parser=" << kParserVersion <<
                     " grammar=" << kGrammarVersion <<
                     " ast=" << VJ_AST_SCHEMA_VERSION <<
                     " semantic=" << VJ_SEMANTIC_INDEX_VERSION <<
                     " workflow-ir=" << VJ_WORKFLOW_IR_ABI_VERSION <<
                     " target=" << kTargetPlatform <<
                     " revision=" << kBuildRevision << "\n";
        return 0;
    }
    if (command == "--self-check") {
        std::cout << "vjls self-check: LL(*) parser bridge available; " <<
                     "language=" << VJ_VERSION_STRING <<
                     " parser=" << kParserVersion <<
                     " grammar=" << kGrammarVersion <<
                     " ast=" << VJ_AST_SCHEMA_VERSION <<
                     " semantic=" << VJ_SEMANTIC_INDEX_VERSION <<
                     " workflow-ir=" << VJ_WORKFLOW_IR_ABI_VERSION <<
                     " target=" << kTargetPlatform <<
                     " revision=" << kBuildRevision << "\n";
        return 0;
    }
    if (command == "--stdio") return VjLanguageServer{}.run();
    print_usage();
    return 2;
}
