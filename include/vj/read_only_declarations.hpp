#pragma once

#include <string_view>
#include <cstdint>
#include <optional>
#include <span>

struct Symbol;
struct ASTDecl;
struct SemanticAnalyzer;
struct VJModule;

namespace vj::semantic {

// A checking session may read an earlier, completely checked generation. The
// implementation retains the referenced source owners and never lends mutable
// bindings. This is separate from the candidate's definition table.
struct DeclarationSessionIdentity final {};

class ReadOnlyDeclarations {
public:
    virtual ~ReadOnlyDeclarations() = default;
    [[nodiscard]] virtual const DeclarationSessionIdentity* session_identity() const noexcept = 0;
    [[nodiscard]] virtual const Symbol* lookup(std::string_view name) const = 0;
    // The view pins these complete module owners at its publication frontier.
    [[nodiscard]] virtual std::span<const VJModule* const> checked_modules() const noexcept = 0;
    [[nodiscard]] virtual bool permits_private_global(const Symbol* symbol) const noexcept = 0;
    [[nodiscard]] virtual std::optional<uint64_t> declaration_identity(
        const ASTDecl* declaration) const = 0;
    [[nodiscard]] virtual const SemanticAnalyzer* declaration_owner(
        const ASTDecl* declaration) const noexcept = 0;
};

} // namespace vj::semantic
