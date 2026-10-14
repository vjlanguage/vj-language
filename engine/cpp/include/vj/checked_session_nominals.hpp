#ifndef VJ_CHECKED_SESSION_NOMINALS_HPP
#define VJ_CHECKED_SESSION_NOMINALS_HPP

#include "vj/accepted_declaration_index.hpp"
#include "vj/checked_source_nominals.hpp"

namespace vj::engine::cpp {

// Borrow source origins only during admission. The enclosing serialized source
// submission retains its declaration lease until all catalogues can commit.
// The expected domain must be pinned by that frontend's retained read view.
inline std::optional<std::vector<std::uint64_t>> checked_session_nominal_declarations(
    const vj::semantic::AcceptedDeclarationIndex::Prepared& declarations,
    const vj::semantic::DeclarationSessionIdentity& expected_domain,
    const CheckedTypeGraph& graph, std::span<const SourceNominalOrigin> origins,
    std::string& error) {
    error.clear();
    if (declarations.session_identity() != &expected_domain) {
        error = "nominal declarations belong to a different frontend session";
        return std::nullopt;
    }
    try {
        if (!authenticate_source_nominals(declarations.source_graph(), graph, origins, error))
            return std::nullopt;
        std::vector<std::uint64_t> result(graph.nodes().size());
        std::map<std::uint32_t, std::uint64_t> local_to_session;
        std::map<std::uint64_t, std::uint32_t> session_to_local;
        for (std::size_t index = 0; index < graph.nodes().size(); ++index) {
            const auto& node = graph.nodes()[index];
            if (node.kind != IR_TYPE_STRUCT) continue;
            if (!node.nominal_declaration_id || node.nominal_alternative != origins[index].alternative) {
                error = "captured nominal identity differs from its checked declaration origin";
                return std::nullopt;
            }
            const auto identity = declarations.declaration_identity(origins[index].declaration);
            if (!identity || !*identity) {
                error = "nominal origin has no checked session declaration identity";
                return std::nullopt;
            }
            const auto [local, inserted_local] = local_to_session.emplace(node.nominal_declaration_id, *identity);
            const auto [session, inserted_session] = session_to_local.emplace(*identity, node.nominal_declaration_id);
            if ((!inserted_local && local->second != *identity) ||
                (!inserted_session && session->second != node.nominal_declaration_id)) {
                error = "captured nominal declaration numbering is inconsistent";
                return std::nullopt;
            }
            result[index] = *identity;
        }
        return result;
    } catch (const std::bad_alloc&) {
        error = "out of memory while authenticating session nominal declarations";
        return std::nullopt;
    }
}

} // namespace vj::engine::cpp
#endif
