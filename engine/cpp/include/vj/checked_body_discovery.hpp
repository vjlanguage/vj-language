#ifndef VJ_CHECKED_BODY_DISCOVERY_HPP
#define VJ_CHECKED_BODY_DISCOVERY_HPP

#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_body_fact.hpp"
#include "vj/checked_instance_type_view.hpp"
#include <algorithm>
#include <chrono>
#include <unordered_set>

namespace vj::engine::cpp {

// Discovery and CFG lowering consume the same immutable checked body. Source
// identities remain generation provenance and are never dereferenced here.
struct CheckedBodyDiscovery final {
    std::vector<const Type*> roots;
    struct Lambda final { CheckedLambdaIdentity body; std::size_t source_offset; };
    std::vector<Lambda> lambda_bodies;
    std::vector<const Symbol*> bindings;
    std::unordered_map<uint32_t, const Type*> host_signatures;
    double summary_scan_elapsed_ms = 0.0;
    template <typename ExtraVisitor>
    bool scan_body(const CheckedTypedBody& body, std::string& error,
                      CheckedInstanceTypeView& types, ExtraVisitor&& extra) {
        const auto started = std::chrono::steady_clock::now();
        error.clear();
        std::unordered_set<const Type*> seen_roots;
        seen_roots.reserve(body.discovery_roots.size() + body.host_signatures.size());
        const bool identity_view = types.identity_view();
        const auto root = [&](const Type* source) {
            const auto* concrete = types.resolve(source);
            if (!concrete) { error = "direct source summary type resolution failed"; return false; }
            if (concrete->kind != TypeKind::TYPE_UNKNOWN && concrete->kind != TypeKind::TYPE_ERROR) {
                if (identity_view || seen_roots.emplace(concrete).second) roots.push_back(concrete);
            }
            return true;
        };
        for (const auto* type : body.discovery_roots)
            if (!root(type)) return false;
        for (const auto& [identity, signature] : body.host_signatures) {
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
        std::unordered_set<CheckedLambdaIdentity, CheckedLambdaIdentityHash> known_lambdas;
        for (const auto& lambda : lambda_bodies) known_lambdas.insert(lambda.body);
        std::unordered_set<std::uint32_t> current_lambdas;
        for (const auto& lambda : body.discovery_lambdas) {
            if (lambda.expression_index >= body.expressions.size() ||
                lambda.expression_index >= body.expression_structure_indices.size() ||
                body.expression_structure_indices[lambda.expression_index] >= body.expression_structures.size() ||
                body.expression_structures[body.expression_structure_indices[lambda.expression_index]].kind != ASTExprType::EXPR_LAMBDA) {
                error = "checked body lambda discovery lacks its indexed checked expression"; return false;
            }
            const CheckedLambdaIdentity identity{&body, lambda.expression_index};
            if (!current_lambdas.insert(lambda.expression_index).second) {
                error = "checked body lambda discovery repeats its indexed identity"; return false;
            }
            if (known_lambdas.insert(identity).second)
                lambda_bodies.push_back({identity, lambda.source_offset});
        }
        std::unordered_set<const Symbol*> known_bindings(bindings.begin(), bindings.end());
        for (const auto* binding : body.discovery_bindings)
            if (known_bindings.insert(binding).second) bindings.push_back(binding);
        for (const auto identity : body.callable_expression_indices) {
            if (identity >= body.expressions.size() || identity >= body.expression_structure_indices.size() ||
                body.expression_structure_indices[identity] >= body.expression_structures.size()) {
                error = "checked body callable discovery index is outside its expressions";
                return false;
            }
            const auto& structure = body.expression_structures[body.expression_structure_indices[identity]];
            if (!structure.binding) {
                error = "checked body callable discovery lacks an authenticated binding";
                return false;
            }
            if (!extra(identity, structure.binding)) return false;
        }
        summary_scan_elapsed_ms += std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - started).count();
        return error.empty() && !types.failed();
    }
    bool scan_body(const CheckedTypedBody& body, std::string& error,
                      CheckedInstanceTypeView& types) {
        return scan_body(body, error, types,
            [](std::uint32_t, const Symbol*) { return true; });
    }
};

} // namespace vj::engine::cpp
#endif
