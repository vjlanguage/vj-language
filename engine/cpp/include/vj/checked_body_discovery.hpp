#ifndef VJ_CHECKED_BODY_DISCOVERY_HPP
#define VJ_CHECKED_BODY_DISCOVERY_HPP

#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_body_fact.hpp"
#include "vj/checked_instance_type_view.hpp"
#include <algorithm>
#include <chrono>
#include <type_traits>
#include <unordered_set>

namespace vj::engine::cpp {

// Shared direct-CFG metadata discovery. Source pointers are borrowed only while
// the enclosing checked source owner remains alive; no IDs are assigned here.
struct CheckedBodyDiscovery final {
    std::vector<const Type*> roots;
    std::vector<const ASTLambdaExpr*> lambda_bodies;
    std::vector<const Symbol*> bindings;
    std::unordered_map<uint32_t, const Type*> host_signatures;
    double summary_scan_elapsed_ms = 0.0;
    template <typename ExtraVisitor>
    bool scan_summary(const CheckedBodySummary& summary, std::string& error,
                      CheckedInstanceTypeView& types, ExtraVisitor&& extra) {
        const auto started = std::chrono::steady_clock::now();
        error.clear();
        // A source-owned summary is the sealed semantic boundary.  Do not
        // accept a partial statement index and silently fall back to an AST
        // walk: that would reintroduce the duplicate lowering/discovery path
        // this owner is meant to eliminate.
        if (!summary.execution_structure_validated) {
            if (summary.statements.size() != summary.control_flow.size() ||
                summary.statement_keys.size() != summary.statements.size()) {
                error = "direct source summary has an incomplete statement/control-flow index";
                return false;
            }
            std::unordered_set<const ASTStmt*> seen_statements;
            std::unordered_map<const ASTStmt*, std::uint32_t> next_child_ordinal;
            seen_statements.reserve(summary.statements.size());
            next_child_ordinal.reserve(summary.statements.size());
            for (const auto& fact : summary.control_flow) {
                if (!fact.statement || !summary.statement_keys.contains(fact.statement) ||
                    !seen_statements.emplace(fact.statement).second ||
                    (fact.parent && !summary.statement_keys.contains(fact.parent))) {
                    error = "direct source summary contains an invalid statement/control-flow fact";
                    return false;
                }
                auto& expected = next_child_ordinal[fact.parent];
                if (fact.ordinal != expected++) {
                    error = "direct source summary contains a non-contiguous statement ordinal";
                    return false;
                }
            }
            if (seen_statements.size() != summary.statements.size()) {
                error = "direct source summary statement identities are not unique";
                return false;
            }
        }
        std::unordered_set<const Type*> seen_roots;
        seen_roots.reserve(summary.roots.size() + summary.host_signatures.size());
        const bool identity_view = types.identity_view();
        const auto root = [&](const Type* source) {
            const auto* concrete = types.resolve(source);
            if (!concrete) { error = "direct source summary type resolution failed"; return false; }
            if (concrete->kind != TypeKind::TYPE_UNKNOWN && concrete->kind != TypeKind::TYPE_ERROR) {
                if (identity_view || seen_roots.emplace(concrete).second) roots.push_back(concrete);
            }
            return true;
        };
        for (const auto* type : summary.roots)
            if (!root(type)) return false;
        for (const auto& [identity, signature] : summary.host_signatures) {
            const auto* contract = vj_compiler_host_contract(
                static_cast<VJCompilerHostIdentity>(identity));
            if (!contract || !signature || signature->kind != TypeKind::TYPE_FUNCTION) {
                error = "direct source summary host signature has no compiler contract";
                return false;
            }
            const auto [found, inserted] = host_signatures.emplace(identity, signature);
            if (!inserted && !type_equal(found->second, signature)) {
                error = "direct source summary host identity has conflicting checked signatures";
                return false;
            }
            if (!root(signature)) return false;
        }
        std::unordered_set<const ASTLambdaExpr*> known_lambdas;
        known_lambdas.reserve(lambda_bodies.size() + summary.lambda_bodies.size());
        for (const auto* lambda : lambda_bodies)
            if (lambda) known_lambdas.insert(lambda);
        for (const auto* lambda : summary.lambda_bodies) {
            if (!lambda) continue;
            if (known_lambdas.insert(lambda).second) lambda_bodies.push_back(lambda);
        }
        std::unordered_map<const ASTExpr*, const Symbol*> callable_targets;
        callable_targets.reserve(summary.expression_structures.size());
        for (const auto& structure : summary.expression_structures) {
            if (structure.expression && structure.binding)
                callable_targets.emplace(structure.expression, structure.binding);
        }
        for (const auto* use : summary.callable_uses) {
            if (!use) continue;
            const auto target = callable_targets.find(use);
            if (target == callable_targets.end() || !target->second) {
                error = "direct source summary callable use lacks an authenticated binding";
                return false;
            }
            if constexpr (std::is_invocable_v<ExtraVisitor, ASTExpr*, const Symbol*>) {
                if (!extra(const_cast<ASTExpr*>(use), target->second)) return false;
            } else if (!extra(const_cast<ASTExpr*>(use))) return false;
        }
        summary_scan_elapsed_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        return error.empty() && !types.failed();
    }
    bool scan_summary(const CheckedBodySummary& summary, std::string& error,
                      CheckedInstanceTypeView& types) {
        return scan_summary(summary, error, types,
            [](ASTExpr*) { return true; });
    }
};

} // namespace vj::engine::cpp
#endif
