#pragma once

#include "vj/checked_body_image.hpp"
#include <algorithm>
#include <bit>
#include <optional>
#include <span>
#include <type_traits>

namespace vj::semantic::body_image {
namespace detail {
template<class T> inline constexpr bool is_vector = false;
template<class T, class A> inline constexpr bool is_vector<std::vector<T, A>> = true;
inline constexpr std::array<std::uint8_t, 8> magic{'V','J','B','O','D','Y','0','1'};
inline constexpr std::size_t validation_budget = std::size_t(max_items) * 64;

struct Budget {
    std::size_t allocation = validation_budget, elements = 0;
    bool good = true;
    template<class T> void field(const T& value) {
        if (!good) return;
        if constexpr (std::is_same_v<T, std::string> || is_vector<T>) {
            const auto count = value.size();
            const auto size = sizeof(typename T::value_type);
            if (count > (max_allocation - allocation) / size) { good = false; return; }
            allocation += count * size;
            if constexpr (is_vector<T>) {
                if (count > max_items - elements) { good = false; return; }
                elements += count;
                if constexpr (!std::is_same_v<typename T::value_type, bool>)
                    for (const auto& element : value) field(element);
            }
        } else if constexpr (requires { value.fields(); })
            std::apply([&](const auto&... members) { (field(members), ...); }, value.fields());
    }
};

struct Writer {
    std::vector<std::uint8_t> bytes;
    bool good = true;
    void byte(std::uint8_t value) {
        if (bytes.size() >= max_bytes) { good = false; return; }
        bytes.push_back(value);
    }
    template<class T> void field(const T& value) {
        if (!good) return;
        if constexpr (std::is_same_v<T, bool>) byte(value ? 1 : 0);
        else if constexpr (std::is_integral_v<T>) {
            using U = std::make_unsigned_t<T>;
            const U bits = std::bit_cast<U>(value);
            for (std::size_t i = 0; i < sizeof(T); ++i) byte(static_cast<std::uint8_t>(bits >> (i * 8)));
        } else if constexpr (requires { T::reference_kind; }) field(value.value);
        else if constexpr (std::is_same_v<T, std::string>) {
            if (value.size() > max_bytes) { good = false; return; }
            field(static_cast<std::uint32_t>(value.size()));
            for (unsigned char c : value) byte(c);
        } else if constexpr (is_vector<T>) {
            if (value.size() > max_items) { good = false; return; }
            field(static_cast<std::uint32_t>(value.size()));
            for (const auto& element : value) {
                if constexpr (std::is_same_v<typename T::value_type, bool>) field(bool(element));
                else field(element);
            }
        } else if constexpr (std::is_same_v<T, Identity>) { for (auto c : value) byte(c); }
        else std::apply([&](const auto&... members) { (field(members), ...); }, value.fields());
    }
};

struct Reader {
    std::span<const std::uint8_t> bytes;
    std::size_t position = 0, allocation = 0, elements = 0;
    bool good = true;
    bool charge(std::size_t count, std::size_t size) {
        if (size && count > (max_allocation - allocation) / size) return good = false;
        allocation += count * size;
        return true;
    }
    std::uint8_t byte() {
        if (position == bytes.size()) { good = false; return 0; }
        return bytes[position++];
    }
    template<class T> void field(T& value) {
        if (!good) return;
        if constexpr (std::is_same_v<T, bool>) {
            const auto raw = byte(); if (raw > 1) good = false; value = raw == 1;
        } else if constexpr (std::is_integral_v<T>) {
            using U = std::make_unsigned_t<T>;
            U bits = 0;
            for (std::size_t i = 0; i < sizeof(T); ++i) bits |= U(byte()) << (i * 8);
            value = std::bit_cast<T>(bits);
        } else if constexpr (requires { T::reference_kind; }) field(value.value);
        else if constexpr (std::is_same_v<T, std::string>) {
            std::uint32_t count = 0; field(count);
            if (!good || count > bytes.size() - position || !charge(count, 1)) { good = false; return; }
            value.assign(reinterpret_cast<const char*>(bytes.data() + position), count); position += count;
        } else if constexpr (is_vector<T>) {
            std::uint32_t count = 0; field(count);
            // Every element occupies at least one wire byte. Check before resize.
            if (!good || count > max_items - elements || count > bytes.size() - position ||
                !charge(count, sizeof(typename T::value_type))) { good = false; return; }
            elements += count; value.resize(count);
            for (std::size_t i = 0; i < count && good; ++i) {
                if constexpr (std::is_same_v<typename T::value_type, bool>) { bool b = false; field(b); value[i] = b; }
                else field(value[i]);
            }
        } else if constexpr (std::is_same_v<T, Identity>) { for (auto& c : value) c = byte(); }
        else std::apply([&](auto&... members) { (field(members), ...); }, value.fields());
    }
};

template<class T, std::size_t... I>
inline void field_record_prefix(Reader& reader, T& value, std::index_sequence<I...>) {
    auto members = value.fields();
    (reader.field(std::get<I>(members)), ...);
}
template<class T>
inline void field_record_without_last(Reader& reader, T& value) {
    constexpr std::size_t member_count = std::tuple_size_v<decltype(value.fields())>;
    static_assert(member_count > 0);
    field_record_prefix(reader, value, std::make_index_sequence<member_count - 1>{});
}

template<class T, class F> void references(T& value, F&& visit) {
    using U = std::remove_cvref_t<T>;
    if constexpr (requires { U::reference_kind; }) visit(value);
    else if constexpr (is_vector<U>) {
        if constexpr (!std::is_same_v<typename U::value_type, bool>)
            for (auto& element : value) references(element, visit);
    } else if constexpr (requires { value.fields(); })
        std::apply([&](auto&... members) { (references(members, visit), ...); }, value.fields());
}

inline bool universe_valid(const Universe& u) {
    return std::any_of(u.identity.begin(), u.identity.end(), [](auto b) { return b != 0; }) &&
        u.types <= max_items && u.symbols <= max_items && u.declarations <= max_items;
}
} // namespace detail

// Structural transport validation only. Type/signature/owner compatibility must
// still be proved by the authenticated package resolver and checked admission.
inline bool validate(const Image& image, const Schema& schema, std::string& error) {
    auto fail = [&](const char* message) { error = message; return false; };
    error.clear();
    detail::Budget budget; budget.field(image);
    if (!budget.good) return fail("body image aggregate resource limit");
    const auto ne = image.expressions.size(), ns = image.statements.size(), np = image.patterns.size();
    if (!detail::universe_valid(image.universe) || ne > max_items || ns > max_items - ne ||
        np > max_items - ne - ns) return fail("body image universe or node limit");
    bool valid_refs = true;
    detail::references(image, [&](const auto& ref) {
        using R = std::remove_cvref_t<decltype(ref)>;
        if (ref.empty()) return;
        if constexpr (R::reference_kind == ReferenceKind::Type) valid_refs &= ref.value <= image.universe.types;
        else if constexpr (R::reference_kind == ReferenceKind::Symbol) valid_refs &= ref.value <= image.universe.symbols;
        else if constexpr (R::reference_kind == ReferenceKind::Declaration) valid_refs &= ref.value <= image.universe.declarations;
        else if constexpr (R::reference_kind == ReferenceKind::Expression) valid_refs &= ref.value < ne;
        else if constexpr (R::reference_kind == ReferenceKind::Statement) valid_refs &= ref.value < ns;
        else valid_refs &= ref.value < np;
    });
    if (!valid_refs) return fail("body image reference outside universe");
    const auto& entry = image.entry;
    if (!entry.published || entry.owner.empty() || entry.own_parameter_count > entry.parameters.size())
        return fail("body image unpublished entry or parameter environment");
    if (entry.kind == named_function) {
        if (entry.signature.empty() || entry.statement.empty() || !entry.expression.empty())
            return fail("body image function entry shape");
        if (!image.statements[entry.statement.value].parent.empty()) return fail("body image function root parent");
    } else if (entry.kind == global_initializer) {
        if (entry.expression.empty() || !entry.statement.empty() || !entry.formals.empty() ||
            !entry.parameters.empty() || entry.asynchronous || entry.variadic || entry.activity)
            return fail("body image initializer entry shape");
    } else return fail("body image entry kind");
    auto unique_nonnull = [](const auto& refs) {
        std::vector<std::uint32_t> seen; seen.reserve(refs.size());
        for (const auto& r : refs) {
            if (r.empty()) return false;
            seen.push_back(r.value);
        }
        std::sort(seen.begin(), seen.end());
        return std::adjacent_find(seen.begin(), seen.end()) == seen.end();
    };
    if (!unique_nonnull(entry.parameters)) return fail("body image duplicate parameter");
    auto formals_valid = [&](const auto& formals) {
        std::vector<std::uint32_t> seen; seen.reserve(formals.size() * 2);
        for (const auto& f : formals) {
            if (f.binding.empty() || f.type.empty()) return false;
            seen.push_back(f.binding.value);
            if (!f.alias.empty()) seen.push_back(f.alias.value);
        }
        std::sort(seen.begin(), seen.end());
        return std::adjacent_find(seen.begin(), seen.end()) == seen.end();
    };
    if (!formals_valid(entry.formals)) return fail("body image formal binding shape");
    if (image.expression_order.size() != ne) return fail("body image expression order size");
    std::vector<bool> ordered(ne, false);
    for (auto ref : image.expression_order) {
        if (ref.empty() || ordered[ref.value]) return fail("body image expression order permutation");
        ordered[ref.value] = true;
    }
    for (const auto& e : image.expressions) {
        if (e.kind > schema.expression_max || e.type.empty() || e.member_operation > schema.member_max ||
            !e.conversions_complete || !e.storage_conversions_complete)
            return fail("body image expression facts incomplete");
        if (e.has_reference && (e.reference_declaration.empty() || e.reference_signature.empty()))
            return fail("body image callable reference incomplete");
        if (e.checked_argument_count != e.checked_arguments.size() ||
            (e.has_callee_operand && (e.kind != schema.call_kind || e.operands.empty() || e.operands.front().empty())))
            return fail("body image call operand shape");
        if (e.kind == schema.call_kind && !e.instantiation.published)
            return fail("body image unpublished call instantiation");
        if (e.kind == static_cast<std::uint32_t>(ASTExprType::EXPR_DESTRUCT_ASSIGN)) {
            if (e.assignment_pattern.empty() || e.assignment_pattern.value >= np)
                return fail("body image destructuring assignment pattern reference");
        } else if (!e.assignment_pattern.empty()) {
            return fail("body image unexpected assignment pattern reference");
        }
        for (auto argument : e.instantiation.arguments)
            if (argument.empty()) return fail("body image absent type argument");
        std::vector<TypeRef> receiver_parameters;
        receiver_parameters.reserve(e.instantiation.receivers.size());
        for (const auto& receiver : e.instantiation.receivers) {
            if (receiver.parameter.empty() || receiver.value.empty()) return fail("body image absent receiver mapping");
            receiver_parameters.push_back(receiver.parameter);
        }
        if (!unique_nonnull(receiver_parameters)) return fail("body image duplicate receiver parameter");
        std::vector<SymbolRef> captures; captures.reserve(e.captures.size());
        for (const auto& capture : e.captures) captures.push_back(capture.binding);
        if (!unique_nonnull(captures)) return fail("body image absent or duplicate capture");
        if (e.match_patterns.size() != e.match_values.size() || e.match_patterns.size() != e.match_bodies.size() ||
            e.match_patterns.size() != e.match_is_block.size() || e.field_names.size() != e.field_is_spread.size() ||
            e.template_parts.size() != e.template_part_is_expression.size() ||
            (!e.operand_is_spread.empty() && e.operand_is_spread.size() != e.operands.size()))
            return fail("body image paired expression arrays");
        for (auto r : e.operands) if (r.empty()) return fail("body image absent operand");
        for (auto r : e.checked_arguments) if (r.empty()) return fail("body image absent checked argument");
        for (std::size_t i = 0; i < e.match_patterns.size(); ++i)
            if (e.match_patterns[i].empty() || (e.match_is_block[i] ?
                (e.match_bodies[i].empty() || !e.match_values[i].empty()) :
                (e.match_values[i].empty() || !e.match_bodies[i].empty()))) return fail("body image match arm shape");
        for (const auto& c : e.conversions) if (c.kind > schema.conversion_max || c.source.empty() || c.target.empty())
            return fail("body image conversion shape");
        for (const auto& c : e.storage_conversions) if (c.kind > schema.conversion_max || c.source.empty() || c.target.empty())
            return fail("body image storage conversion shape");
        if (!formals_valid(e.lambda_formals)) return fail("body image lambda formals");
        if (e.kind == schema.lambda_kind && (e.lambda_parameter_count != e.lambda_formals.size() ||
            (e.lambda_is_expression ? (e.lambda_expression.empty() || !e.lambda_statement.empty()) :
                                     (e.lambda_statement.empty() || !e.lambda_expression.empty()))))
            return fail("body image lambda root");
    }
    for (const auto& s : image.statements) {
        if (s.kind > schema.statement_max || s.declaration_kind > schema.declaration_max ||
            (s.has_conditional_binding && s.conditional_binding.empty())) return fail("body image statement shape");
        for (auto r : s.children) if (r.empty()) return fail("body image absent child statement");
    }
    std::uint32_t previous_try = UINT32_MAX;
    for (const auto& region : image.try_regions) {
        if (region.statement.empty() || region.diagnostic_type.empty() ||
            (previous_try != UINT32_MAX && region.statement.value <= previous_try) ||
            image.statements[region.statement.value].children.size() !=
                1 + region.clauses.size() + region.has_finally)
            return fail("body image try region shape");
        for (const auto& clause : region.clauses)
            if (clause.binding.empty() || clause.type.empty()) return fail("body image catch binding shape");
        previous_try = region.statement.value;
    }
    std::vector<std::uint32_t> cleanup_owners;
    cleanup_owners.reserve(image.cleanup_regions.size());
    for (const auto& region : image.cleanup_regions) {
        if (region.statement.empty() || region.body.empty() ||
            region.statement.value >= ns || region.body.value >= ns ||
            (!region.parent.empty() && region.parent.value >= ns) ||
            region.statement == region.body)
            return fail("body image cleanup region reference shape");
        const auto& owner = image.statements[region.statement.value];
        if (std::find(owner.children.begin(), owner.children.end(), region.body) == owner.children.end() ||
            image.statements[region.body.value].parent != region.statement ||
            image.statements[region.statement.value].parent != region.parent)
            return fail("body image cleanup region topology");
        cleanup_owners.push_back(region.statement.value);
    }
    std::sort(cleanup_owners.begin(), cleanup_owners.end());
    if (std::adjacent_find(cleanup_owners.begin(), cleanup_owners.end()) != cleanup_owners.end())
        return fail("body image duplicate cleanup region");
    for (const auto& p : image.patterns) {
        if (p.kind > schema.pattern_max || p.inner_kind > schema.pattern_max ||
            p.field_patterns.size() != p.field_names.size()) return fail("body image pattern shape");
        for (auto r : p.elements) if (r.empty()) return fail("body image absent pattern element");
        for (auto r : p.field_patterns) if (r.empty()) return fail("body image absent field pattern");
    }
    if (!unique_nonnull(image.callable_uses)) return fail("body image callable discovery index");
    for (auto use : image.callable_uses)
        if (image.expressions[use.value].binding.empty()) return fail("body image callable discovery binding");
    for (std::size_t i = 0; i < image.hosts.size(); ++i)
        if (image.hosts[i].signature.empty() || (i && image.hosts[i-1].identity >= image.hosts[i].identity))
            return fail("body image host ordering");
    std::vector<bool> lambda_seen(ne, false);
    for (const auto& l : image.lambdas) {
        if (l.expression.empty() || lambda_seen[l.expression.value] ||
            image.expressions[l.expression.value].kind != schema.lambda_kind ||
            image.expressions[l.expression.value].source_offset != l.source_offset) return fail("body image lambda catalogue");
        lambda_seen[l.expression.value] = true;
    }
    // Iterative DFS bounds stack usage independently of hostile graph depth.
    // Parent links are checked separately because they intentionally reverse
    // statement-child edges; including them would reject every normal block.
    const auto total = ne + ns + np;
    std::vector<std::vector<std::uint32_t>> edges(total);
    std::size_t edge_count = 0;
    auto collect = [&](std::size_t node, const auto& value, const StatementRef* parent) {
        detail::references(value, [&](const auto& ref) {
            using R = std::remove_cvref_t<decltype(ref)>;
            if (ref.empty() || edge_count > max_items) return;
            std::size_t target = total;
            if constexpr (R::reference_kind == ReferenceKind::Expression) target = ref.value;
            else if constexpr (R::reference_kind == ReferenceKind::Statement) {
                if (&ref != parent) target = ne + ref.value;
            } else if constexpr (R::reference_kind == ReferenceKind::Pattern) target = ne + ns + ref.value;
            if (target != total) { edges[node].push_back(static_cast<std::uint32_t>(target)); ++edge_count; }
        });
    };
    for (std::size_t i = 0; i < ne; ++i) collect(i, image.expressions[i], nullptr);
    for (std::size_t i = 0; i < ns; ++i) collect(ne+i, image.statements[i], &image.statements[i].parent);
    for (std::size_t i = 0; i < np; ++i) collect(ne+ns+i, image.patterns[i], nullptr);
    if (edge_count > max_items) return fail("body image edge limit");
    auto acyclic = [](const auto& graph) {
        std::vector<std::uint8_t> color(graph.size(), 0);
        std::vector<std::pair<std::uint32_t, std::size_t>> stack;
        stack.reserve(graph.size());
        for (std::uint32_t start = 0; start < graph.size(); ++start) {
            if (color[start]) continue;
            stack.emplace_back(start, 0); color[start] = 1;
            while (!stack.empty()) {
                auto& [node, next] = stack.back();
                if (next == graph[node].size()) { color[node] = 2; stack.pop_back(); continue; }
                const auto child = graph[node][next++];
                if (color[child] == 1) return false;
                if (color[child] == 0) { color[child] = 1; stack.emplace_back(child, 0); }
            }
        }
        return true;
    };
    if (!acyclic(edges)) return fail("body image child cycle");
    edges.clear(); edges.resize(ns);
    for (std::size_t i = 0; i < ns; ++i)
        if (!image.statements[i].parent.empty()) edges[i].push_back(image.statements[i].parent.value);
    if (!acyclic(edges)) return fail("body image parent cycle");
    return true;
}

inline std::optional<std::vector<std::uint8_t>> encode(const Image& image, const Schema& schema, std::string& error) {
    if (!validate(image, schema, error)) return std::nullopt;
    detail::Writer writer;
    for (auto c : detail::magic) writer.byte(c);
    writer.field(std::uint32_t{6}); writer.field(image);
    if (!writer.good) { error = "body image wire size limit"; return std::nullopt; }
    return std::move(writer.bytes);
}

namespace detail {
// The enclosing package decoder owns the cumulative allocation/element budget.
// This reads one image without resetting that budget or consuming trailing rows.
inline std::optional<Image> read_image(Reader& reader, const Universe& expected,
                                       const Schema& schema, std::string& error,
                                       bool validate_semantics = true) {
    for (auto c : magic) if (reader.byte() != c || !reader.good) {
        error = "body image magic"; return std::nullopt;
    }
    std::uint32_t version = 0; reader.field(version);
    Image image; reader.field(image.universe);
    if (!reader.good || version < 1 || version > 6 || image.universe != expected) {
        error = "body image version or authenticated universe mismatch"; return std::nullopt;
    }
    reader.field(image.entry);
    if (version <= 3) {
        std::uint32_t count = 0; reader.field(count);
        if (!reader.good || count > max_items - reader.elements || count > reader.bytes.size() - reader.position ||
            !reader.charge(count, sizeof(Expression))) {
            error = "body image malformed expression rows or resource limit"; return std::nullopt;
        }
        reader.elements += count;
        image.expressions.resize(count);
        for (auto& e : image.expressions) {
            reader.field(e.kind); reader.field(e.type); reader.field(e.fact_binding);
            reader.field(e.fact_call_target); reader.field(e.fact_call_signature);
            reader.field(e.source_offset); reader.field(e.operation); reader.field(e.member_operation);
            reader.field(e.binding); reader.field(e.reference_declaration); reader.field(e.reference_signature);
            reader.field(e.reference_identity); reader.field(e.has_reference);
            reader.field(e.call_target); reader.field(e.call_variant); reader.field(e.call_signature);
            reader.field(e.instantiation); reader.field(e.receiver_parameter_count);
            reader.field(e.argument_count); reader.field(e.checked_argument_count);
            reader.field(e.has_type_arguments); reader.field(e.has_workflow_input); reader.field(e.has_callee_operand);
            reader.field(e.unary_prefix); reader.field(e.lambda_parameter_count);
            reader.field(e.conversions_complete); reader.field(e.storage_conversions_complete);
            reader.field(e.conversions); reader.field(e.storage_conversions); reader.field(e.captures);
            reader.field(e.lambda_formals); reader.field(e.lambda_expression); reader.field(e.lambda_statement);
            reader.field(e.lambda_is_expression);
            if (version >= 2) reader.field(e.lambda_asynchronous);
            reader.field(e.operands); reader.field(e.checked_arguments);
            reader.field(e.match_patterns); reader.field(e.match_values); reader.field(e.match_bodies);
            reader.field(e.match_is_block); reader.field(e.field_names); reader.field(e.field_is_spread);
            reader.field(e.operand_is_spread); reader.field(e.borrowable_access_chain);
            reader.field(e.borrowable_access_chain_complete); reader.field(e.integer_value);
            reader.field(e.float_bits); reader.field(e.bool_value); reader.field(e.string_value);
            reader.field(e.member_name); reader.field(e.has_literal_value);
            if (version >= 3) {
                reader.field(e.template_parts); reader.field(e.template_part_is_expression);
                // Version 3 decoded all interpolated parts with template rules.
                e.template_is_backtick = !e.template_parts.empty();
            }
            if (!reader.good) break;
        }
        reader.field(image.statements); reader.field(image.patterns); reader.field(image.cleanup_regions);
        reader.field(image.expression_order); reader.field(image.discovery_roots); reader.field(image.discovery_bindings);
        reader.field(image.hosts); reader.field(image.callable_uses); reader.field(image.lambdas);
    } else if (version == 4) {
        reader.field(image.expressions); reader.field(image.statements); reader.field(image.patterns);
        reader.field(image.cleanup_regions); reader.field(image.expression_order); reader.field(image.discovery_roots);
        reader.field(image.discovery_bindings); reader.field(image.hosts); reader.field(image.callable_uses);
        reader.field(image.lambdas);
    } else if (version == 5) {
        std::uint32_t count = 0; reader.field(count);
        if (!reader.good || count > max_items - reader.elements ||
            count > reader.bytes.size() - reader.position ||
            !reader.charge(count, sizeof(Expression))) {
            error = "body image malformed expression rows or resource limit";
            return std::nullopt;
        }
        reader.elements += count;
        image.expressions.resize(count);
        for (auto& expression : image.expressions)
            detail::field_record_without_last(reader, expression);
        reader.field(image.statements); reader.field(image.patterns); reader.field(image.cleanup_regions);
        reader.field(image.expression_order); reader.field(image.discovery_roots);
        reader.field(image.discovery_bindings); reader.field(image.hosts);
        reader.field(image.callable_uses); reader.field(image.lambdas); reader.field(image.try_regions);
    } else {
        std::apply([&](auto& universe, auto& entry, auto&... members) {
            (void)universe; (void)entry; (reader.field(members), ...);
        }, image.fields());
    }
    if (!reader.good) {
        error = "body image malformed, truncated or resource limit"; return std::nullopt;
    }
    if (validate_semantics && !validate(image, schema, error)) return std::nullopt;
    return image;
}
inline void write_image(Writer& writer, const Image& image) {
    for (auto c : magic) writer.byte(c);
    writer.field(std::uint32_t{6}); writer.field(image);
}
} // namespace detail

inline std::optional<Image> decode(std::span<const std::uint8_t> bytes, const Universe& expected,
                                   const Schema& schema, std::string& error) {
    error.clear();
    if (bytes.size() > max_bytes || !detail::universe_valid(expected)) {
        error = "body image size or expected universe invalid"; return std::nullopt;
    }
    detail::Reader reader{bytes};
    // One reserve covers peak validation scratch. Nested images share it.
    reader.allocation = detail::validation_budget;
    auto image = detail::read_image(reader, expected, schema, error);
    if (!image) return std::nullopt;
    if (reader.position != bytes.size()) {
        error = "body image trailing bytes"; return std::nullopt;
    }
    return image;
}
} // namespace vj::semantic::body_image
