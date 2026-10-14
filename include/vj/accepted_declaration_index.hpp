#pragma once

#include "vj/checked_source_owner.hpp"
#include <exception>
#include <map>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace vj::semantic {

// One serialized frontend owns publication. This index never lends mutable
// symbols or chains a candidate scope onto an accepted symbol table.
class AcceptedDeclarationIndex final {
    using DeclarationIdentities = std::map<const ASTDecl*, uint64_t>;
    using SourceOwners = std::map<const CheckedSourceOwner*, std::shared_ptr<const CheckedSourceOwner>>;
public:
    class Reference final {
        friend class AcceptedDeclarationIndex;
        std::shared_ptr<const CheckedSourceOwner> source_;
        const Symbol* symbol_;
        uint64_t revision_;
        std::shared_ptr<const DeclarationIdentities> identities_;
        Reference(std::shared_ptr<const CheckedSourceOwner> source, const Symbol* symbol,
                  uint64_t revision, std::shared_ptr<const DeclarationIdentities> identities)
            : source_(std::move(source)), symbol_(symbol), revision_(revision),
              identities_(std::move(identities)) {}
    public:
        [[nodiscard]] const Symbol& binding() const noexcept { return *symbol_; }
        [[nodiscard]] std::optional<uint64_t> declaration_identity(const ASTDecl* declaration) const {
            const auto found = identities_->find(declaration);
            return found == identities_->end() ? source_->graph().referenced_declaration_identity(declaration)
                                               : std::optional(found->second);
        }
        [[nodiscard]] const CheckedSourceOwner& source_owner() const noexcept { return *source_; }
    };

private:
    struct NameLess {
        using is_transparent = void;
        bool operator()(std::string_view a, std::string_view b) const noexcept { return a < b; }
    };
    using Names = std::map<std::string, Reference, NameLess>;
    struct State {
        std::shared_ptr<const DeclarationSessionIdentity> identity = std::make_shared<DeclarationSessionIdentity>();
        Names accepted;
        DeclarationIdentities declarations;
        SourceOwners sources;
        const std::thread::id thread = std::this_thread::get_id();
        bool preparing = false;
        bool closed = false;
        uint64_t revision = 0;
    };
    std::shared_ptr<State> state_ = std::make_shared<State>();

public:
    class ReadView final : public ReadOnlyDeclarations {
        friend class AcceptedDeclarationIndex;
        std::weak_ptr<State> state_;
        const std::thread::id thread_;
        const uint64_t frontier_;
        std::shared_ptr<const DeclarationSessionIdentity> identity_;
        mutable Names references_;
        mutable std::map<const CheckedSourceOwner*, Reference> batches_;
        mutable std::unordered_map<const ASTDecl*, uint64_t> identity_cache_;
        mutable std::unordered_set<const Scope*> global_scopes_;
        mutable std::unordered_map<const ASTDecl*, const SemanticAnalyzer*> owners_;
        SourceOwners module_sources_;
        std::vector<const VJModule*> modules_;
        explicit ReadView(const std::shared_ptr<State>& state)
            : state_(state), thread_(state->thread), frontier_(state->revision), identity_(state->identity),
              module_sources_(state->sources) {
            std::unordered_set<const VJModule*> seen;
            for (const auto& [key, source] : module_sources_) {
                (void)key;
                for (const auto& node : source->graph().nodes())
                    if (node.definition_owner && seen.insert(node.definition_owner).second)
                        modules_.push_back(node.definition_owner);
            }
            for (const auto& [declaration, identity] : state->declarations)
                identity_cache_.emplace(declaration, identity);
        }
    public:
        [[nodiscard]] const DeclarationSessionIdentity* session_identity() const noexcept override {
            return identity_.get();
        }
        [[nodiscard]] std::span<const VJModule* const> checked_modules() const noexcept override {
            if (thread_ != std::this_thread::get_id()) return {};
            return modules_;
        }
        [[nodiscard]] const Symbol* lookup(std::string_view name) const override {
            if (thread_ != std::this_thread::get_id()) return nullptr;
            if (const auto found = references_.find(name); found != references_.end())
                return &found->second.binding();
            const auto state = state_.lock();
            if (!state || state->closed) return nullptr;
            const auto found = state->accepted.find(name);
            if (found == state->accepted.end() || found->second.revision_ > frontier_) return nullptr;
            const auto& reference = found->second;
            const auto& graph = reference.source_owner().graph();
            // Referenced owners remain alive after the index closes. The weak
            // index link prevents index -> source -> read-view ownership cycles.
            batches_.emplace(&reference.source_owner(), reference);
            global_scopes_.insert(graph.nodes()[0].analyzer->symbol_table->global_scope);
            for (const auto* symbol = &reference.binding(); symbol; symbol = symbol->overload_next) {
                if (symbol->declaration) {
                    const auto* owner = graph.declaration_owner(symbol->declaration);
                    if (owner) owners_.emplace(symbol->declaration, owner);
                }
            }
            const auto retained = references_.emplace(std::string(name), reference);
            return &retained.first->second.binding();
        }
        [[nodiscard]] bool permits_private_global(const Symbol* symbol) const noexcept override {
            return thread_ == std::this_thread::get_id() && symbol &&
                global_scopes_.contains(symbol->declaring_scope);
        }
        [[nodiscard]] std::optional<uint64_t> declaration_identity(
            const ASTDecl* declaration) const override {
            if (thread_ != std::this_thread::get_id()) return std::nullopt;
            if (const auto found = identity_cache_.find(declaration); found != identity_cache_.end())
                return found->second;
            for (const auto& entry : batches_) {
                if (const auto identity = entry.second.declaration_identity(declaration)) {
                    identity_cache_.emplace(declaration, *identity);
                    return identity;
                }
            }
            return std::nullopt;
        }
        [[nodiscard]] const SemanticAnalyzer* declaration_owner(
            const ASTDecl* declaration) const noexcept override {
            if (thread_ != std::this_thread::get_id()) return nullptr;
            const auto found = owners_.find(declaration);
            if (found != owners_.end()) return found->second;
            // Imported namespace members can be resolved through the retained
            // module payload without a second global name lookup.
            for (const auto& entry : batches_) {
                if (const auto* owner = entry.second.source_owner().graph().declaration_owner(declaration))
                    return owner;
            }
            for (const auto& [key, source] : module_sources_) {
                (void)key;
                if (const auto* owner = source->graph().declaration_owner(declaration)) return owner;
            }
            return nullptr;
        }
    };

    [[nodiscard]] std::shared_ptr<const ReadOnlyDeclarations> read_view() const {
        if (state_->thread != std::this_thread::get_id() || state_->closed) return {};
        return std::shared_ptr<const ReadOnlyDeclarations>(new ReadView(state_));
    }

    AcceptedDeclarationIndex() = default;
    AcceptedDeclarationIndex(const AcceptedDeclarationIndex&) = delete;
    AcceptedDeclarationIndex& operator=(const AcceptedDeclarationIndex&) = delete;
    ~AcceptedDeclarationIndex() {
        if (state_->thread != std::this_thread::get_id()) std::terminate();
        state_->closed = true;
    }

    class Prepared final {
        friend class AcceptedDeclarationIndex;
        std::shared_ptr<State> state_;
        std::shared_ptr<const CheckedSourceOwner> source_;
        Names additions_;
        DeclarationIdentities declaration_additions_;
        SourceOwners source_additions_;
        std::shared_ptr<DeclarationIdentities> identities_ = std::make_shared<DeclarationIdentities>();
        bool committed_ = false;
        Prepared(std::shared_ptr<State> state, std::shared_ptr<const CheckedSourceOwner> source)
            : state_(std::move(state)), source_(std::move(source)) {
            state_->preparing = true;
        }
    public:
        Prepared(const Prepared&) = delete;
        Prepared& operator=(const Prepared&) = delete;
        ~Prepared() {
            if (state_->thread != std::this_thread::get_id()) std::terminate();
            if (!committed_) state_->preparing = false;
        }
        [[nodiscard]] size_t size() const noexcept { return additions_.size(); }
        [[nodiscard]] const DeclarationSessionIdentity* session_identity() const noexcept {
            return state_->identity.get();
        }
        [[nodiscard]] const CheckedCompilationGraph& source_graph() const noexcept {
            return source_->graph();
        }
        [[nodiscard]] std::optional<uint64_t> declaration_identity(const ASTDecl* declaration) const {
            const auto found = identities_->find(declaration);
            return found == identities_->end() ? source_->graph().referenced_declaration_identity(declaration)
                                               : std::optional(found->second);
        }
        // Same allocator and nonthrowing comparator: map node transfer neither
        // allocates nor invalidates accepted references. No effects run here.
        [[nodiscard]] bool commit() noexcept {
            if (state_->thread != std::this_thread::get_id() || state_->closed) return false;
            if (committed_) return true;
            state_->sources.merge(source_additions_);
            state_->declarations.merge(declaration_additions_);
            state_->accepted.merge(additions_);
            ++state_->revision;
            state_->preparing = false;
            committed_ = true;
            return true;
        }
    };

    [[nodiscard]] std::unique_ptr<Prepared> prepare(
        std::shared_ptr<const CheckedSourceOwner> source, std::string& error) {
        error.clear();
        if (state_->thread != std::this_thread::get_id() ||
            !source || state_->closed || state_->preparing ||
            state_->revision == std::numeric_limits<uint64_t>::max()) {
            error = "accepted declaration preparation requires an idle source-owning frontend";
            return {};
        }
        if (source->accepted_session_identity() &&
            source->accepted_session_identity() != state_->identity.get()) {
            error = "checked source references declarations from a different frontend session";
            return {};
        }
        if (state_->sources.contains(source.get())) {
            error = "checked source generation is already accepted";
            return {};
        }
        auto prepared = std::unique_ptr<Prepared>(new Prepared(state_, source));
        prepared->source_additions_.emplace(source.get(), source);
        for (const auto& record : source->graph().declarations()) {
            if (!record.declaration || record.owner >= source->graph().nodes().size() ||
                source->graph().declaration_owner(record.declaration) !=
                    source->graph().nodes()[record.owner].analyzer) {
                error = "declaration identity requires its exact checked source owner";
                return {};
            }
            const auto accepted = state_->declarations.find(record.declaration);
            uint64_t identity;
            if (accepted != state_->declarations.end()) identity = accepted->second;
            else {
                const auto count = static_cast<uint64_t>(state_->declarations.size());
                const auto tail = static_cast<uint64_t>(prepared->declaration_additions_.size());
                if (tail >= std::numeric_limits<uint64_t>::max() - count) {
                    error = "session declaration identity range is exhausted";
                    return {};
                }
                identity = count + tail + 1;
                if (!prepared->declaration_additions_.emplace(record.declaration, identity).second) {
                    error = "candidate declaration identity is duplicated";
                    return {};
                }
            }
            prepared->identities_->emplace(record.declaration, identity);
        }
        for (const auto* symbol : source->globals()) {
            if (!symbol->name || !symbol->name[0] || !symbol->declaring_scope) {
                error = "checked source binding lacks its name or lexical owner";
                return {};
            }
            if (state_->accepted.contains(symbol->name)) {
                error = "submission redeclares accepted binding: ";
                error += symbol->name;
                return {};
            }
            if (!prepared->additions_.emplace(symbol->name,
                    Reference(source, symbol, state_->revision + 1, prepared->identities_)).second) {
                error = "checked source contains duplicate publication names";
                return {};
            }
        }
        return prepared;
    }

    [[nodiscard]] std::optional<Reference> lookup(std::string_view name) const noexcept {
        if (state_->thread != std::this_thread::get_id() || state_->closed) return {};
        const auto found = state_->accepted.find(name);
        return found == state_->accepted.end() ? std::nullopt : std::optional(found->second);
    }
    [[nodiscard]] std::optional<uint64_t> declaration_identity(const ASTDecl* declaration) const noexcept {
        if (state_->thread != std::this_thread::get_id() || state_->closed) return std::nullopt;
        const auto found = state_->declarations.find(declaration);
        return found == state_->declarations.end() ? std::nullopt : std::optional(found->second);
    }
    [[nodiscard]] size_t declaration_count() const noexcept {
        return state_->thread == std::this_thread::get_id() ? state_->declarations.size() : 0;
    }
    [[nodiscard]] size_t size() const noexcept {
        return state_->thread == std::this_thread::get_id() ? state_->accepted.size() : 0;
    }
};

} // namespace vj::semantic
