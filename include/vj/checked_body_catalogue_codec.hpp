#pragma once

#include "vj/checked_body_catalogue.hpp"
#include "vj/checked_body_image_codec.hpp"

namespace vj::semantic::body_image {

// These domains come from the frontend, never from the wire. This transport
// check cannot authenticate imports, grant host capabilities or admit execution.
struct CatalogueSchema final {
    Schema body;
    std::uint32_t function_kind, variable_kind, symbol_max, visibility_max;
    std::uint32_t module_kind = UINT32_MAX;
};

inline bool validate_catalogue(const Catalogue& catalogue, const CatalogueSchema& schema,
                               std::string& error) {
    error.clear();
    auto fail = [&](const char* message) { error = message; return false; };
    detail::Budget budget; budget.field(catalogue);
    if (!budget.good) return fail("body catalogue aggregate resource limit");
    const auto& u = catalogue.universe;
    auto name_valid = [](const std::string& value) {
        return !value.empty() && value.find('\0') == std::string::npos;
    };
    if (!detail::universe_valid(u) || !name_valid(catalogue.module) ||
        catalogue.declarations.size() != u.declarations || catalogue.symbols.size() != u.symbols)
        return fail("body catalogue universe or module");
    bool valid_refs = true;
    // Body-local indices are validated against each individual image below.
    auto external = [&](const auto& ref) {
        using R = std::remove_cvref_t<decltype(ref)>;
        if (ref.empty()) return;
        if constexpr (R::reference_kind == ReferenceKind::Type) valid_refs &= ref.value <= u.types;
        else if constexpr (R::reference_kind == ReferenceKind::Symbol) valid_refs &= ref.value <= u.symbols;
        else if constexpr (R::reference_kind == ReferenceKind::Declaration) valid_refs &= ref.value <= u.declarations;
    };
    detail::references(catalogue.declarations, external);
    detail::references(catalogue.symbols, external);
    if (!valid_refs) return fail("body catalogue external reference outside universe");
    auto nonzero = [](const Identity& id) {
        return std::any_of(id.begin(), id.end(), [](auto b) { return b != 0; });
    };
    // Release catalogue-sized uniqueness scratch before image graph validation.
    {
        std::vector<Identity> keys; keys.reserve(catalogue.declarations.size());
        for (std::size_t i = 0; i < catalogue.declarations.size(); ++i) {
            const auto& d = catalogue.declarations[i];
            if (!nonzero(d.identity) || !nonzero(d.generation) || !name_valid(d.module) ||
                d.kind > schema.body.declaration_max || d.own_parameter_count > d.parameters.size())
                return fail("body catalogue declaration shape");
            if (d.module == catalogue.module && d.generation != u.identity)
                return fail("body catalogue local generation mismatch");
            // Parents precede children: no recursion or attacker-controlled DFS.
            const DeclarationRow* parent = nullptr;
            if (!d.enclosing.empty()) {
                if (d.enclosing.value > i) return fail("body catalogue declaration parent order");
                parent = &catalogue.declarations[d.enclosing.value - 1];
                if (parent->module != d.module || parent->generation != d.generation)
                    return fail("body catalogue declaration parent generation");
            }
            const auto outer_count = d.parameters.size() - d.own_parameter_count;
            if (outer_count != (parent ? parent->parameters.size() : 0) ||
                (parent && !std::equal(parent->parameters.begin(), parent->parameters.end(), d.parameters.begin())))
                return fail("body catalogue binder parent environment");
            std::vector<std::uint32_t> parameters; parameters.reserve(d.parameters.size());
            for (auto p : d.parameters) {
                if (p.empty()) return fail("body catalogue absent binder");
                parameters.push_back(p.value);
            }
            std::sort(parameters.begin(), parameters.end());
            if (std::adjacent_find(parameters.begin(), parameters.end()) != parameters.end())
                return fail("body catalogue duplicate binder");
            keys.push_back(d.identity);
        }
        std::sort(keys.begin(), keys.end());
        if (std::adjacent_find(keys.begin(), keys.end()) != keys.end())
            return fail("body catalogue duplicate declaration identity");
    }
    for (const auto& s : catalogue.symbols) {
        if (!name_valid(s.name) || s.link_name.find('\0') != std::string::npos ||
            s.kind > schema.symbol_max || s.visibility > schema.visibility_max)
            return fail("body catalogue symbol shape");
        // Some compiler bindings (formals, host operations, namespace handles)
        // have no source declaration. Their semantic authority is a later gate.
    }
    {
        std::vector<std::uint32_t> owners; owners.reserve(catalogue.bodies.size());
        for (const auto& image : catalogue.bodies) {
            if (image.universe != u || image.entry.owner.empty() || image.entry.owner.value > u.declarations)
                return fail("body catalogue image universe or owner");
            owners.push_back(image.entry.owner.value);
        }
        std::sort(owners.begin(), owners.end());
        if (std::adjacent_find(owners.begin(), owners.end()) != owners.end())
            return fail("body catalogue duplicate body owner");
    }
    for (const auto& image : catalogue.bodies) {
        if (!validate(image, schema.body, error)) return false;
        const auto& d = catalogue.declarations[image.entry.owner.value - 1];
        const auto& e = image.entry;
        if (d.module != catalogue.module || d.enclosing != e.enclosing ||
            d.parameters != e.parameters || d.own_parameter_count != e.own_parameter_count)
            return fail("body catalogue entry owner or binders");
        if (e.kind == named_function) {
            if (d.kind != schema.function_kind || d.signature != e.signature)
                return fail("body catalogue callable signature");
        } else if (d.kind != schema.variable_kind ||
            (!d.enclosing.empty() && catalogue.declarations[d.enclosing.value-1].kind != schema.module_kind))
            return fail("body catalogue initializer owner");
    }
    return true;
}

namespace detail {
inline constexpr std::array<std::uint8_t, 8> catalogue_magic{'V','J','B','O','D','C','A','T'};
} // namespace detail

inline std::optional<std::vector<std::uint8_t>> encode_catalogue(
    const Catalogue& catalogue, const CatalogueSchema& schema, std::string& error) {
    if (!validate_catalogue(catalogue, schema, error)) return std::nullopt;
    detail::Writer writer;
    for (auto c : detail::catalogue_magic) writer.byte(c);
    writer.field(std::uint32_t{1}); writer.field(catalogue.universe);
    writer.field(catalogue.module); writer.field(catalogue.declarations); writer.field(catalogue.symbols);
    writer.field(static_cast<std::uint32_t>(catalogue.bodies.size()));
    for (const auto& image : catalogue.bodies) detail::write_image(writer, image);
    if (!writer.good) { error = "body catalogue wire size limit"; return std::nullopt; }
    return std::move(writer.bytes);
}

// One instance belongs to a whole semantic-pack decode transaction. Independent
// module catalogues cannot each reset the aggregate resource allowance.
struct CatalogueReadBudget final {
    std::size_t allocation = detail::validation_budget, elements = 0, wire_bytes = 0;
};

inline std::optional<Catalogue> decode_catalogue(std::span<const std::uint8_t> bytes,
    const Universe& expected, const CatalogueSchema& schema, std::string& error, CatalogueReadBudget* shared = nullptr) {
    error.clear();
    if (bytes.size() > max_bytes || !detail::universe_valid(expected) ||
        (shared && (shared->wire_bytes > max_bytes || bytes.size() > max_bytes - shared->wire_bytes ||
                    shared->allocation > max_allocation || shared->elements > max_items))) {
        error = "body catalogue size or expected universe invalid"; return std::nullopt;
    }
    detail::Reader reader{bytes};
    reader.allocation = shared ? shared->allocation : detail::validation_budget;
    reader.elements = shared ? shared->elements : 0;
    for (auto c : detail::catalogue_magic) if (reader.byte() != c || !reader.good) {
        error = "body catalogue magic"; return std::nullopt;
    }
    std::uint32_t version = 0; reader.field(version);
    Catalogue catalogue; reader.field(catalogue.universe);
    if (!reader.good || version != 1 || catalogue.universe != expected) {
        error = "body catalogue version or authenticated universe mismatch"; return std::nullopt;
    }
    reader.field(catalogue.module); reader.field(catalogue.declarations); reader.field(catalogue.symbols);
    std::uint32_t count = 0; reader.field(count);
    if (!reader.good || catalogue.declarations.size() != expected.declarations ||
        catalogue.symbols.size() != expected.symbols || count > max_items - reader.elements ||
        count > bytes.size() - reader.position || !reader.charge(count, sizeof(Image))) {
        error = "body catalogue malformed rows or resource limit"; return std::nullopt;
    }
    reader.elements += count;
    catalogue.bodies.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        auto image = detail::read_image(reader, expected, schema.body, error, false);
        if (!image) return std::nullopt;
        catalogue.bodies.push_back(std::move(*image));
    }
    if (!reader.good || reader.position != bytes.size()) {
        error = "body catalogue malformed or trailing bytes"; return std::nullopt;
    }
    if (!validate_catalogue(catalogue, schema, error)) return std::nullopt;
    if (shared) { shared->allocation = reader.allocation; shared->elements = reader.elements; shared->wire_bytes += bytes.size(); }
    return catalogue;
}
} // namespace vj::semantic::body_image
