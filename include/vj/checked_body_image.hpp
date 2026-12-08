#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <tuple>
#include <vector>

namespace vj::semantic::body_image {

// A body has no authority to invent its external reference universe. Package
// admission must authenticate the universe and resolve its rows before use.
enum class ReferenceKind { Type, Symbol, Declaration, Expression, Statement, Pattern };
template <ReferenceKind Kind, std::uint32_t Null>
struct Reference final {
    static constexpr auto reference_kind = Kind;
    static constexpr auto null_value = Null;
    std::uint32_t value = Null;
    [[nodiscard]] bool empty() const noexcept { return value == Null; }
    bool operator==(const Reference&) const = default;
};
using TypeRef = Reference<ReferenceKind::Type, 0>;
using SymbolRef = Reference<ReferenceKind::Symbol, 0>;
using DeclarationRef = Reference<ReferenceKind::Declaration, 0>;
using ExpressionRef = Reference<ReferenceKind::Expression, UINT32_MAX>;
using StatementRef = Reference<ReferenceKind::Statement, UINT32_MAX>;
using PatternRef = Reference<ReferenceKind::Pattern, UINT32_MAX>;
using Identity = std::array<std::uint8_t, 32>;

// The field lists define storage, traversal, equality and wire order together.
// Adding a field cannot silently omit it from encoding or decoding.
#define VJ_BODY_DECLARE(Type, Name) Type Name{};
#define VJ_BODY_TIE(Type, Name) std::tie(Name),
#define VJ_BODY_RECORD(Name, Fields) \
    struct Name final { \
        Fields(VJ_BODY_DECLARE) \
        auto fields() { return std::tuple_cat(Fields(VJ_BODY_TIE) std::tuple<>{}); } \
        auto fields() const { return std::tuple_cat(Fields(VJ_BODY_TIE) std::tuple<>{}); } \
        bool operator==(const Name&) const = default; \
    };

#define VJ_BODY_UNIVERSE(X) \
    X(Identity, identity) X(std::uint32_t, types) X(std::uint32_t, symbols) X(std::uint32_t, declarations)
VJ_BODY_RECORD(Universe, VJ_BODY_UNIVERSE)
#define VJ_BODY_FORMAL(X) X(SymbolRef, binding) X(TypeRef, type) X(SymbolRef, alias)
VJ_BODY_RECORD(Formal, VJ_BODY_FORMAL)
#define VJ_BODY_CAPTURE(X) X(SymbolRef, binding) X(bool, mutable_binding)
VJ_BODY_RECORD(Capture, VJ_BODY_CAPTURE)
#define VJ_BODY_CONVERSION(X) \
    X(std::uint32_t, kind) X(TypeRef, source) X(TypeRef, target) X(SymbolRef, storage)
VJ_BODY_RECORD(Conversion, VJ_BODY_CONVERSION)
#define VJ_BODY_RECEIVER(X) X(TypeRef, parameter) X(TypeRef, value)
VJ_BODY_RECORD(Receiver, VJ_BODY_RECEIVER)
#define VJ_BODY_INSTANTIATION(X) \
    X(std::vector<TypeRef>, arguments) X(std::vector<Receiver>, receivers) X(bool, published)
VJ_BODY_RECORD(Instantiation, VJ_BODY_INSTANTIATION)
#define VJ_BODY_ENTRY(X) \
    X(std::uint32_t, kind) X(DeclarationRef, owner) X(DeclarationRef, enclosing) \
    X(TypeRef, signature) X(StatementRef, statement) X(ExpressionRef, expression) \
    X(std::uint32_t, own_parameter_count) X(std::vector<TypeRef>, parameters) \
    X(std::vector<Formal>, formals) X(bool, asynchronous) X(bool, variadic) X(bool, activity) X(bool, published)
VJ_BODY_RECORD(Entry, VJ_BODY_ENTRY)

#define VJ_BODY_EXPRESSION(X) \
    X(std::uint32_t, kind) X(TypeRef, type) X(SymbolRef, fact_binding) \
    X(SymbolRef, fact_call_target) X(TypeRef, fact_call_signature) \
    X(std::uint64_t, source_offset) X(std::uint32_t, operation) X(std::uint32_t, member_operation) \
    X(SymbolRef, binding) X(DeclarationRef, reference_declaration) X(TypeRef, reference_signature) \
    X(std::uint32_t, reference_identity) X(bool, has_reference) \
    X(SymbolRef, call_target) X(SymbolRef, call_variant) X(TypeRef, call_signature) \
    X(Instantiation, instantiation) X(std::uint32_t, receiver_parameter_count) \
    X(std::uint32_t, argument_count) X(std::uint32_t, checked_argument_count) \
    X(bool, has_type_arguments) X(bool, has_workflow_input) X(bool, has_callee_operand) X(bool, unary_prefix) \
    X(std::uint32_t, lambda_parameter_count) X(bool, conversions_complete) X(bool, storage_conversions_complete) \
    X(std::vector<Conversion>, conversions) X(std::vector<Conversion>, storage_conversions) \
    X(std::vector<Capture>, captures) X(std::vector<Formal>, lambda_formals) \
    X(ExpressionRef, lambda_expression) X(StatementRef, lambda_statement) X(bool, lambda_is_expression) X(bool, lambda_asynchronous) \
    X(std::vector<ExpressionRef>, operands) X(std::vector<ExpressionRef>, checked_arguments) \
    X(std::vector<PatternRef>, match_patterns) X(std::vector<ExpressionRef>, match_values) \
    X(std::vector<StatementRef>, match_bodies) X(std::vector<bool>, match_is_block) \
    X(std::vector<std::string>, field_names) X(std::vector<bool>, field_is_spread) X(std::vector<bool>, operand_is_spread) \
    X(bool, borrowable_access_chain) X(bool, borrowable_access_chain_complete) \
    X(std::int64_t, integer_value) X(std::uint64_t, float_bits) X(bool, bool_value) \
    X(std::string, string_value) X(std::string, member_name) X(bool, has_literal_value) \
    X(std::vector<std::string>, template_parts) X(std::vector<bool>, template_part_is_expression) X(bool, template_is_backtick) \
    X(PatternRef, assignment_pattern)
VJ_BODY_RECORD(Expression, VJ_BODY_EXPRESSION)

#define VJ_BODY_STATEMENT(X) \
    X(std::uint32_t, kind) X(StatementRef, parent) X(std::uint32_t, ordinal) \
    X(ExpressionRef, primary) X(ExpressionRef, secondary) X(ExpressionRef, tertiary) \
    X(DeclarationRef, declaration) X(std::uint32_t, declaration_kind) \
    X(SymbolRef, declaration_binding) X(TypeRef, declaration_type) X(ExpressionRef, initializer) \
    X(bool, mutable_declaration) X(bool, workflow_input) X(PatternRef, pattern) \
    X(SymbolRef, conditional_binding) X(bool, has_conditional_binding) \
    X(bool, range_inclusive) X(bool, explicit_range) X(ExpressionRef, range_start) X(ExpressionRef, range_end) \
    X(bool, workflow_output) X(bool, workflow_publish) X(bool, workflow_artifact) X(std::vector<StatementRef>, children)
VJ_BODY_RECORD(Statement, VJ_BODY_STATEMENT)
#define VJ_BODY_CLEANUP_REGION(X) \
    X(StatementRef, statement) X(StatementRef, body) X(StatementRef, parent)
VJ_BODY_RECORD(CleanupRegion, VJ_BODY_CLEANUP_REGION)
#define VJ_BODY_PATTERN(X) \
    X(std::uint32_t, kind) X(TypeRef, type) X(SymbolRef, binding) X(SymbolRef, variant) \
    X(bool, variant_is_type) X(PatternRef, inner) X(std::uint32_t, inner_kind) X(bool, inner_has_rest) \
    X(std::vector<PatternRef>, elements) X(std::vector<PatternRef>, field_patterns) X(std::vector<std::string>, field_names)
VJ_BODY_RECORD(Pattern, VJ_BODY_PATTERN)
#define VJ_BODY_HOST(X) X(std::uint32_t, identity) X(TypeRef, signature)
VJ_BODY_RECORD(Host, VJ_BODY_HOST)
#define VJ_BODY_LAMBDA(X) X(ExpressionRef, expression) X(std::uint64_t, source_offset)
VJ_BODY_RECORD(Lambda, VJ_BODY_LAMBDA)
#define VJ_BODY_CATCH(X) X(SymbolRef, binding) X(TypeRef, type) X(std::string, native_type)
VJ_BODY_RECORD(Catch, VJ_BODY_CATCH)
#define VJ_BODY_TRY(X) \
    X(StatementRef, statement) X(TypeRef, diagnostic_type) X(bool, has_finally) X(std::vector<Catch>, clauses)
VJ_BODY_RECORD(Try, VJ_BODY_TRY)
#define VJ_BODY_IMAGE(X) \
    X(Universe, universe) X(Entry, entry) X(std::vector<Expression>, expressions) \
    X(std::vector<Statement>, statements) X(std::vector<Pattern>, patterns) \
    X(std::vector<CleanupRegion>, cleanup_regions) \
    X(std::vector<ExpressionRef>, expression_order) X(std::vector<TypeRef>, discovery_roots) \
    X(std::vector<SymbolRef>, discovery_bindings) X(std::vector<Host>, hosts) \
    X(std::vector<ExpressionRef>, callable_uses) X(std::vector<Lambda>, lambdas) \
    X(std::vector<Try>, try_regions)
VJ_BODY_RECORD(Image, VJ_BODY_IMAGE)

#undef VJ_BODY_IMAGE
#undef VJ_BODY_TRY
#undef VJ_BODY_CATCH
#undef VJ_BODY_LAMBDA
#undef VJ_BODY_HOST
#undef VJ_BODY_PATTERN
#undef VJ_BODY_STATEMENT
#undef VJ_BODY_CLEANUP_REGION
#undef VJ_BODY_EXPRESSION
#undef VJ_BODY_ENTRY
#undef VJ_BODY_INSTANTIATION
#undef VJ_BODY_RECEIVER
#undef VJ_BODY_CONVERSION
#undef VJ_BODY_CAPTURE
#undef VJ_BODY_FORMAL
#undef VJ_BODY_UNIVERSE
#undef VJ_BODY_RECORD
#undef VJ_BODY_TIE
#undef VJ_BODY_DECLARE

// Kind domains are supplied by the checked frontend, not by untrusted bytes.
struct Schema final {
    std::uint32_t expression_max, statement_max, pattern_max, declaration_max;
    std::uint32_t member_max, conversion_max, lambda_kind, call_kind;
};
inline constexpr std::uint32_t named_function = 1, global_initializer = 2;
inline constexpr std::uint32_t max_items = 1U << 20;
inline constexpr std::size_t max_bytes = 64U << 20;
inline constexpr std::size_t max_allocation = 128U << 20;

static_assert(sizeof(ExpressionRef) == 4 && sizeof(TypeRef) == 4);
} // namespace vj::semantic::body_image
