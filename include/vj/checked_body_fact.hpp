#pragma once

#include "vj/ast.hpp"
#include "vj/checked_call_instantiation.hpp"
#include <cstdint>
#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <memory>
#include <span>

struct Type;
struct Symbol;

// Structural statement facts captured after semantic validation. Pointers are
// borrowed only by the source-generation owner; execution products must copy
// the authenticated structure into their immutable typed-body representation.
struct CheckedStatementFact final {
    const ASTStmt* statement = nullptr;
    const ASTStmt* parent = nullptr;
    ASTStmtType kind = ASTStmtType::STMT_EMPTY;
    std::uint32_t ordinal = 0;
};

struct CheckedConversionRecord final {
    ASTCheckedConversionKind kind = ASTCheckedConversionKind::Contextual;
    const Type* source_type = nullptr;
    const Type* target_type = nullptr;
    const Symbol* storage_binding = nullptr;
};

struct CheckedCaptureRecord final {
    const Symbol* binding = nullptr;
    bool is_mutable = false;
};

struct CheckedLambdaFormal final {
    const Symbol* binding = nullptr;
    const Type* type = nullptr;
    const Symbol* alias = nullptr;
};

struct CheckedStructDefaultField final {
    std::string name;
    const ASTExpr* value = nullptr;
};

// Published once at named-function semantic completion. Lowering consumes the
// copied formal list and sealed root index, never ASTFuncDecl execution fields.
struct CheckedFunctionEntry final {
    const Type* signature = nullptr;
    const ASTFuncDecl* owner = nullptr;
    const ASTStmt* root = nullptr;
    std::uint32_t root_statement_index = UINT32_MAX;
    std::vector<CheckedLambdaFormal> formals;
    bool is_async = false;
    bool is_variadic = false;
    bool is_activity = false;
    bool published = false;
};

// Statement topology captured while semantic checking visits the statement.
// Source pointers remain provenance during migration; child order and the
// selected expression/declaration fields are sealed into the body product.
struct CheckedStatementStructure final {
    struct CatchClause final {
        const Symbol* binding = nullptr;
        const Type* type = nullptr;
        std::string native_type;
    };
    const ASTStmt* statement = nullptr;
    ASTStmtType kind = ASTStmtType::STMT_EMPTY;
    const ASTExpr* primary_expression = nullptr;
    const ASTExpr* secondary_expression = nullptr;
    const ASTExpr* tertiary_expression = nullptr;
    std::uint32_t primary_expression_index = UINT32_MAX;
    std::uint32_t secondary_expression_index = UINT32_MAX;
    std::uint32_t tertiary_expression_index = UINT32_MAX;
    const ASTDecl* declaration = nullptr;
    ASTDeclType declaration_kind = ASTDeclType::DECL_VARIABLE;
    const Symbol* declaration_binding = nullptr;
    const Type* declaration_type = nullptr;
    const ASTExpr* declaration_initializer = nullptr;
    std::uint32_t declaration_initializer_expression_index = UINT32_MAX;
    bool declaration_is_mutable = false;
    bool declaration_is_workflow_input = false;
    const ASTPattern* pattern = nullptr;
    std::uint32_t pattern_index = UINT32_MAX;
    const Symbol* conditional_binding = nullptr;
    bool conditional_has_binding = false;
    bool range_inclusive = false;
    bool range_is_explicit = false;
    const ASTExpr* range_start = nullptr;
    const ASTExpr* range_end = nullptr;
    std::uint32_t range_start_expression_index = UINT32_MAX;
    std::uint32_t range_end_expression_index = UINT32_MAX;
    bool return_is_workflow_output = false;
    bool return_is_workflow_publish = false;
    bool return_is_workflow_artifact = false;
    const Type* failure_diagnostic_type = nullptr;
    std::vector<CatchClause> catch_clauses;
    bool has_finally = false;
    std::vector<const ASTStmt*> children;
    std::vector<std::uint32_t> child_statement_indices;
};

// Source-owned expression topology captured while semantic checking visits the
// node. The pointers are provenance for the migration phase; the stable
// vector position and operand order are the contract used by the future
// AST-free body lowerer.
struct CheckedExpressionStructure final {
    const ASTExpr* expression = nullptr;
    ASTExprType kind = ASTExprType::EXPR_INTEGER;
    bool null_literal_is_undefined = false;
    // Canonical checked result type copied from the expression fact at seal
    // time, so lowering does not re-query the source-node type map.
    const Type* checked_type = nullptr;
    std::size_t source_offset = 0;
    ASTTokenKind operation = static_cast<ASTTokenKind>(-1);
    const Symbol* operator_target = nullptr;
    const Type* operator_signature = nullptr;
    ASTMemberOperation member_operation = ASTMemberOperation::None;
    const Symbol* binding = nullptr;
    // Destructuring assignment consumes a separately sealed pattern graph.
    // This source pointer is used only while sealing to resolve its stable ID.
    const ASTPattern* assignment_pattern = nullptr;
    std::uint32_t assignment_pattern_index = UINT32_MAX;
    const ASTDecl* reference_declaration = nullptr;
    const Type* reference_signature = nullptr;
    std::uint32_t reference_identity = UINT32_MAX;
    bool has_reference = false;
    const Symbol* call_target = nullptr;
    const Symbol* call_variant = nullptr;
    const Type* call_signature = nullptr;
    CheckedCallInstantiation call_instantiation;
    std::uint32_t call_receiver_parameter_count = 0;
    std::uint32_t call_argument_count = 0;
    std::uint32_t call_checked_argument_count = 0;
    bool call_has_type_arguments = false;
    bool call_has_workflow_input = false;
    // Whether lowering must consume operand zero as the receiver/callable.
    // This is published by semantic checking so typed bodies do not
    // reconstruct callee topology from the source AST.
    bool call_has_callee_operand = false;
    bool unary_prefix = false;
    std::uint32_t lambda_parameter_count = 0;
    // Stable identity for the closure table. The sealed lowerer uses this
    // pointer only as an authenticated program identity, never as a source
    // union to rediscover lambda fields.
    const ASTLambdaExpr* lambda_identity = nullptr;
    bool conversion_chain_complete = true;
    bool storage_conversion_chain_complete = true;
    std::vector<CheckedConversionRecord> conversions;
    std::vector<CheckedConversionRecord> storage_conversions;
    std::vector<CheckedCaptureRecord> captures;
    std::vector<CheckedLambdaFormal> lambda_formals;
    const ASTExpr* lambda_body_expression = nullptr;
    const ASTStmt* lambda_body_block = nullptr;
    std::uint32_t lambda_body_expression_index = UINT32_MAX;
    std::uint32_t lambda_body_statement_index = UINT32_MAX;
    bool lambda_is_expression = false;
    bool lambda_asynchronous = false;
    std::vector<const ASTExpr*> operands;
    std::vector<std::uint32_t> operand_expression_indices;
    std::vector<std::string> template_parts;
    std::vector<bool> template_part_is_expression;
    bool template_is_backtick = false;
    // Receiver-normalized call arguments. These are copied during sealing so
    // lowering does not consult ASTCallExpr::checked_arguments.
    std::vector<const ASTExpr*> checked_arguments;
    std::vector<std::uint32_t> checked_argument_expression_indices;
    struct MatchArm final {
        const ASTPattern* pattern = nullptr;
        const ASTExpr* value = nullptr;
        const ASTStmt* body = nullptr;
        bool is_block = false;
        std::uint32_t pattern_index = UINT32_MAX;
        std::uint32_t value_index = UINT32_MAX;
        std::uint32_t body_index = UINT32_MAX;
    };
    std::vector<MatchArm> match_arms;
    std::vector<std::string> field_names;
    std::vector<bool> field_is_spread;
    // Array operands retain their checked spread marker so body lowering does
    // not consult the mutable source AST to recover construction semantics.
    std::vector<bool> operand_is_spread;
    // Authenticated during semantic checking; typed lowering must not
    // re-derive borrow propagation from the mutable source tree.
    bool borrowable_access_chain = false;
    bool borrowable_access_chain_complete = false;
    long long integer_value = 0;
    double float_value = 0.0;
    bool bool_value = false;
    std::string string_value;
    std::string member_name;
    bool has_literal_value = false;

    [[nodiscard]] bool valid_call_instantiation() const {
        if (!call_instantiation.valid()) return false;
        return call_has_callee_operand
            ? (!operands.empty() && call_instantiation.callee == operands.front())
            : call_instantiation.callee == nullptr;
    }
};

// Capture pattern topology during semantic checking, before lowering seals it.
struct CheckedPatternFact final {
    ASTPatternKind pattern_kind = ASTPatternKind::PATTERN_WILDCARD;
    const ASTExpr* pattern_literal_expression = nullptr;
    const ASTExpr* pattern_range_start = nullptr;
    const ASTExpr* pattern_range_end = nullptr;
    bool pattern_range_inclusive = false;
    const ASTExpr* pattern_guard_condition = nullptr;
    std::vector<const ASTPattern*> pattern_alternatives;
    const Symbol* pattern_variant = nullptr;
    bool pattern_variant_is_type_pattern = false;
    const ASTPattern* pattern_variant_inner = nullptr;
    ASTPatternKind pattern_variant_inner_kind = ASTPatternKind::PATTERN_WILDCARD;
    bool pattern_variant_inner_has_rest = false;
    std::vector<const ASTPattern*> pattern_variant_elements;
    std::vector<const ASTPattern*> pattern_variant_field_patterns;
    std::vector<std::string> pattern_variant_field_names;
};

// Borrowed semantic facts published while a body is checked. The AST remains
// the source of truth; this index records nodes already authenticated so
// lowering does not need to walk the body again.
struct CheckedBodyFact final {
    enum class Kind : unsigned char { Expression, Declaration, Pattern };
    Kind kind = Kind::Expression;
    const ASTFuncDecl* owner = nullptr;
    const ASTExpr* expression = nullptr;
    const ASTDecl* declaration = nullptr;
    const ASTPattern* pattern = nullptr;
    // Semantic facts are copied at publication time so execution consumers do
    // not need to rediscover the checked binding/type/call relation from the
    // source node. The source pointers remain provenance only during the
    // migration; a durable typed-body encoder will replace them with IDs.
    ASTExprType expression_kind = ASTExprType::EXPR_INTEGER;
    const Type* checked_type = nullptr;
    const Symbol* binding = nullptr;
    const Symbol* call_target = nullptr;
    const Type* call_signature = nullptr;
    std::shared_ptr<const CheckedPatternFact> pattern_topology;
};

struct CheckedBodyFactKey final {
    CheckedBodyFact::Kind kind = CheckedBodyFact::Kind::Expression;
    const ASTFuncDecl* owner = nullptr;
    const ASTExpr* expression = nullptr;
    const ASTDecl* declaration = nullptr;
    const ASTPattern* pattern = nullptr;
    bool operator==(const CheckedBodyFactKey& other) const noexcept {
        return kind == other.kind && owner == other.owner && expression == other.expression &&
            declaration == other.declaration && pattern == other.pattern;
    }
};

struct CheckedBodyFactKeyHash final {
    std::size_t operator()(const CheckedBodyFactKey& key) const noexcept {
        std::size_t value = std::hash<const void*>{}(key.owner);
        value ^= std::hash<const void*>{}(key.expression) + (value << 6) + (value >> 2);
        value ^= std::hash<const void*>{}(key.declaration) + (value << 6) + (value >> 2);
        value ^= std::hash<const void*>{}(key.pattern) + (value << 6) + (value >> 2);
        value ^= std::hash<unsigned>{}(static_cast<unsigned>(key.kind)) + (value << 6) + (value >> 2);
        return value;
    }
};

// One semantic body owns this storage. Execution snapshots retain the same
// completed records while keeping their own instance-local callable metadata.
struct CheckedBodyFactStorage final {
    using PublicationIndex = std::unordered_map<CheckedBodyFactKey, std::size_t, CheckedBodyFactKeyHash>;
    std::vector<CheckedBodyFact> records;
    PublicationIndex index;
    bool non_expression_index_ready = false;

    PublicationIndex& publication_index() {
        if (index.empty() && !records.empty() && !non_expression_index_ready) {
            PublicationIndex rebuilt;
            for (std::size_t i = 0; i < records.size(); ++i) {
                const auto& fact = records[i];
                if (fact.kind == CheckedBodyFact::Kind::Expression) continue;
                rebuilt.emplace(CheckedBodyFactKey{
                    fact.kind, fact.owner, fact.expression, fact.declaration, fact.pattern}, i);
            }
            index.swap(rebuilt);
        }
        non_expression_index_ready = true;
        return index;
    }
};

// Lowering-ready metadata accumulated while one function body is checked.
// The semantic pass already visits every expression, so the runtime-facing
// owner can consume these unique roots and lambdas without interpreting each
// expression fact again.
struct CheckedBodySummary final {
    CheckedFunctionEntry function_entry;
    // Publication mutates this storage only before semantic admission completes.
    // Summary copies share facts; rechecking replaces the source owner's storage.
    std::shared_ptr<CheckedBodyFactStorage> fact_storage;
    CheckedBodyFactStorage& mutable_facts() {
        if (!fact_storage) fact_storage = std::make_shared<CheckedBodyFactStorage>();
        return *fact_storage;
    }
    void release_fact_publication_index() {
        if (!fact_storage) return;
        CheckedBodyFactStorage::PublicationIndex{}.swap(fact_storage->index);
        fact_storage->non_expression_index_ready = false;
    }
    [[nodiscard]] std::span<const CheckedBodyFact> facts() const noexcept {
        return fact_storage ? std::span<const CheckedBodyFact>(fact_storage->records)
                            : std::span<const CheckedBodyFact>{};
    }
    // Set only by the semantic owner after the complete body publication has
    // finished.  This is an in-process authenticity certificate: consumers
    // may skip revalidating the same immutable statement topology during
    // admission, while persisted/external owners remain uncertified.
    bool execution_structure_validated = false;
    std::vector<const Type*> roots;
    std::unordered_set<const Type*> root_keys;
    std::vector<const ASTLambdaExpr*> lambda_bodies;
    std::unordered_set<const ASTLambdaExpr*> lambda_keys;
    // Function-valued expressions which are not calls still need an
    // instance-local callable/reference publication during lowering. Keeping
    // these authenticated AST identities avoids a second body traversal.
    std::vector<const ASTExpr*> callable_uses;
    std::unordered_set<const ASTExpr*> callable_use_keys;
    std::unordered_map<unsigned, const Type*> host_signatures;
    // Statements in source order, captured while semantic checking has
    // already authenticated the body. This is the first control-flow input
    // for the typed-body publisher; execution lowering must not rediscover
    // statement order by walking the AST again.
    std::vector<const ASTStmt*> statements;
    // Canonical statement identity and dense ordinal are published together
    // during semantic checking. Typed-body sealing reuses this exact map
    // instead of allocating a second pointer-to-index table.
    std::unordered_map<const ASTStmt*, std::uint32_t> statement_ids;
    std::vector<CheckedStatementFact> control_flow;
    std::vector<CheckedStatementStructure> statement_structures;
    // Expressions are published in the semantic visit order. This order is
    // part of the immutable body product; consumers must not rediscover it by
    // walking the source AST after validation.
    std::vector<const ASTExpr*> expression_order;
    std::vector<CheckedExpressionStructure> expression_structures;
    // Positions remain stable when the structure vector reallocates.
    struct ExpressionPosition {
        std::size_t structure;
        std::size_t fact = SIZE_MAX;
    };
    std::unordered_map<const ASTExpr*, ExpressionPosition> expression_structure_index;
    // Struct defaults are checked at each construction site using a private
    // AST clone. Keep those expressions on the construction's immutable
    // lowering record instead of mutating the declaration-owned AST.
    std::unordered_map<const ASTExpr*, std::vector<CheckedStructDefaultField>>
        struct_default_fields;
    // Allocate identity before recursive checking without copying provisional
    // semantic payloads. Completion fills this same structure position.
    ExpressionPosition& register_expression(const ASTExpr* expression) {
        const auto [position, inserted] = expression_structure_index.emplace(
            expression, ExpressionPosition{expression_structures.size()});
        if (!inserted) return position->second;
        expression_order.push_back(expression);
        CheckedExpressionStructure pending{};
        pending.expression = expression;
        expression_structures.push_back(std::move(pending));
        return position->second;
    }
    // A global initializer has one semantic root expression.  Publish its
    // stable expression ID so CFG lowering does not rediscover the entry
    // point by reopening ASTDecl::initializer.
    const ASTDecl* initializer_owner = nullptr;
    const ASTExpr* root_expression = nullptr;
    std::uint32_t root_expression_index = UINT32_MAX;
};
