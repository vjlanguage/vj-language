#pragma once

#include "vj/checked_body_catalogue_codec.hpp"
#include "vj/checked_body_image_capture.hpp"
#include "vj/checked_declaration_identity.hpp"
#include "require.hpp"
#include <iostream>

inline void checked_body_catalogues_share_references_and_resource_limits() {
    using namespace vj::semantic::body_image;
    const CatalogueSchema schema{source_schema,
        static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION),
        static_cast<std::uint32_t>(ASTDeclType::DECL_VARIABLE), SYMBOL_MODULE, 4, static_cast<std::uint32_t>(ASTDeclType::DECL_MODULE)};
    Catalogue catalogue;
    catalogue.module = "provider/main.vj";
    catalogue.universe.identity[0] = 0x63;
    catalogue.universe.types = 4; catalogue.universe.symbols = 2; catalogue.universe.declarations = 2;
    for (std::uint32_t i = 0; i < 2; ++i) {
        DeclarationRow d; d.identity[0] = static_cast<std::uint8_t>(i + 1);
        d.module = catalogue.module; d.generation = catalogue.universe.identity;
        d.kind = schema.function_kind; d.signature = {1}; d.source_offset = i;
        d.parameters = {{2}}; d.own_parameter_count = 1;
        if (i) { d.enclosing = {1}; d.parameters.push_back({3}); }
        catalogue.declarations.push_back(d);
        SymbolRow s; s.name = i ? "inner" : "outer"; s.type = {1}; s.declaration = {i + 1};
        s.lexical_owner = d.enclosing; catalogue.symbols.push_back(s);
        Image image; image.universe = catalogue.universe;
        image.entry.kind = named_function; image.entry.owner = {i + 1}; image.entry.signature = d.signature;
        image.entry.enclosing = d.enclosing; image.entry.parameters = d.parameters;
        image.entry.own_parameter_count = d.own_parameter_count;
        image.entry.statement = {0}; image.entry.published = true; image.statements.resize(1);
        catalogue.bodies.push_back(std::move(image));
    }
    std::string error;
    auto bytes = encode_catalogue(catalogue, schema, error); VJ_TEST_REQUIRE(bytes && error.empty());
    auto restored = decode_catalogue(*bytes, catalogue.universe, schema, error);
    VJ_TEST_REQUIRE(restored && *restored == catalogue);
    VJ_TEST_REQUIRE(encode_catalogue(*restored, schema, error) == bytes);
    auto raw = [&](const Catalogue& c) {
        detail::Writer writer; for (auto b : detail::catalogue_magic) writer.byte(b);
        writer.field(std::uint32_t{1}); writer.field(c.universe); writer.field(c.module);
        writer.field(c.declarations); writer.field(c.symbols);
        writer.field(static_cast<std::uint32_t>(c.bodies.size()));
        for (const auto& image : c.bodies) detail::write_image(writer, image);
        VJ_TEST_REQUIRE(writer.good); return writer.bytes;
    };
    std::size_t malformed = 0;
    auto reject = [&](auto mutate) {
        Catalogue bad = catalogue; mutate(bad);
        VJ_TEST_REQUIRE(!encode_catalogue(bad, schema, error) && !error.empty());
        VJ_TEST_REQUIRE(!decode_catalogue(raw(bad), catalogue.universe, schema, error) && !error.empty());
        ++malformed;
    };
    reject([](auto& c) { c.declarations[1].identity = c.declarations[0].identity; });
    reject([](auto& c) { c.declarations[0].identity = {}; });
    reject([](auto& c) { c.declarations[1].enclosing = {2}; });
    reject([](auto& c) { c.declarations[0].enclosing = {2}; });
    reject([](auto& c) { c.declarations[1].module = "foreign/main.vj"; });
    reject([](auto& c) { c.declarations[1].generation[0] ^= 1; });
    reject([](auto& c) { c.declarations[1].parameters[0] = {4}; });
    reject([](auto& c) { c.declarations[1].parameters[1] = {2}; });
    reject([](auto& c) { c.declarations[1].parameters[1] = {}; });
    reject([](auto& c) { c.declarations[1].own_parameter_count = 3; });
    reject([](auto& c) { c.bodies[1].universe.types = 3; });
    reject([](auto& c) { c.bodies[1].entry.owner = {1}; });
    reject([](auto& c) { c.bodies[1].entry.owner = {}; });
    reject([](auto& c) { c.bodies[1].entry.signature = {4}; });
    reject([](auto& c) { c.bodies[1].entry.parameters[1] = {4}; });
    reject([](auto& c) { c.bodies[1].entry.enclosing = {}; });
    reject([](auto& c) { c.symbols[1].type = {5}; });
    reject([](auto& c) { c.symbols[1].lexical_owner = {3}; });
    reject([](auto& c) { c.symbols[1].name = std::string("a\0b", 3); });
    reject([](auto& c) { c.symbols[1].kind = SYMBOL_MODULE + 1; });
    reject([](auto& c) { c.symbols[1].visibility = 5; });
    reject([](auto& c) { c.declarations.pop_back(); });
    reject([](auto& c) { c.symbols.pop_back(); });
    reject([](auto& c) { c.module.clear(); });
    auto invalid_image = catalogue;
    invalid_image.bodies[0].entry.statement = {1};
    VJ_TEST_REQUIRE(!encode_catalogue(invalid_image, schema, error));
    VJ_TEST_REQUIRE(!decode_catalogue(raw(invalid_image), catalogue.universe, schema, error));
    ++malformed;
    std::size_t wire_controls = 0;
    for (std::size_t size = 0; size < bytes->size(); ++size) {
        VJ_TEST_REQUIRE(!decode_catalogue(std::span(*bytes).first(size), catalogue.universe, schema, error));
        ++wire_controls;
    }
    auto wire_reject = [&](auto wire) {
        VJ_TEST_REQUIRE(!decode_catalogue(wire, catalogue.universe, schema, error)); ++wire_controls;
    };
    auto trailing = *bytes; trailing.push_back(0); wire_reject(trailing);
    auto magic = *bytes; magic[0] ^= 1; wire_reject(magic);
    auto version = *bytes; version[8] = 2; wire_reject(version);
    auto foreign = catalogue.universe; foreign.identity[31] = 1;
    VJ_TEST_REQUIRE(!decode_catalogue(*bytes, foreign, schema, error)); ++wire_controls;

    // Each image separately fits. A container must not reset either counter
    // when it moves on to the next body, even with tiny wire element sizes.
    Catalogue aggregate = catalogue;
    for (auto& image : aggregate.bodies) image.discovery_bindings.resize(max_items / 2 + 1, SymbolRef{1});
    for (const auto& image : aggregate.bodies) VJ_TEST_REQUIRE(encode(image, schema.body, error));
    VJ_TEST_REQUIRE(!encode_catalogue(aggregate, schema, error));
    VJ_TEST_REQUIRE(!decode_catalogue(raw(aggregate), aggregate.universe, schema, error));
    ++malformed;
    {
        auto module = aggregate; module.bodies.resize(1);
        const auto wire = encode_catalogue(module, schema, error); VJ_TEST_REQUIRE(wire);
        CatalogueReadBudget shared;
        VJ_TEST_REQUIRE(decode_catalogue(*wire, module.universe, schema, error, &shared));
        const auto before = shared;
        VJ_TEST_REQUIRE(!decode_catalogue(*wire, module.universe, schema, error, &shared));
        VJ_TEST_REQUIRE(shared.elements == before.elements && shared.allocation == before.allocation && shared.wire_bytes == before.wire_bytes);
        ++malformed;
    }

    // Exercise allocation accounting separately: decoded expressions occupy
    // more storage than their compact wire rows. The pair fits the byte/element
    // bounds and each independent image budget, but exceeds the shared budget.
    aggregate = catalogue;
    const auto count = static_cast<std::uint32_t>(
        (max_allocation - detail::validation_budget) * 3 / 5 / (sizeof(Expression) + sizeof(ExpressionRef)));
    for (auto& image : aggregate.bodies) {
        image.expressions.resize(count); image.expression_order.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            auto& e = image.expressions[i]; e.type = {1};
            e.conversions_complete = e.storage_conversions_complete = true;
            image.expression_order.push_back({i});
        }
        VJ_TEST_REQUIRE(encode(image, schema.body, error));
    }
    detail::Budget combined; combined.field(aggregate);
    VJ_TEST_REQUIRE(!combined.good && combined.elements < max_items);
    VJ_TEST_REQUIRE(!encode_catalogue(aggregate, schema, error));
    VJ_TEST_REQUIRE(!decode_catalogue(raw(aggregate), aggregate.universe, schema, error));
    ++malformed;

    {
        auto module = aggregate; module.bodies.resize(1);
        const auto wire = encode_catalogue(module, schema, error); VJ_TEST_REQUIRE(wire);
        CatalogueReadBudget shared;
        VJ_TEST_REQUIRE(decode_catalogue(*wire, module.universe, schema, error, &shared));
        const auto before = shared;
        VJ_TEST_REQUIRE(!decode_catalogue(*wire, module.universe, schema, error, &shared));
        VJ_TEST_REQUIRE(shared.elements == before.elements && shared.allocation == before.allocation && shared.wire_bytes == before.wire_bytes);
        ++malformed;
    }

    {
        auto rows = catalogue;
        std::map<Identity, DeclarationRef> index;
        for (std::uint32_t i = 0; i < rows.declarations.size(); ++i) index.emplace(rows.declarations[i].identity, DeclarationRef{i+1});
        VJ_TEST_REQUIRE(merge_declaration_row(rows, rows.declarations[1], index, error) == std::optional(DeclarationRef{2}));
        for (unsigned mutation = 0; mutation < 5; ++mutation) {
            auto conflict = rows.declarations[1];
            if (mutation == 0) conflict.signature = {4};
            if (mutation == 1) conflict.parameters.back() = {4};
            if (mutation == 2) conflict.enclosing = {};
            if (mutation == 3) conflict.module = "other/module.vj";
            if (mutation == 4) conflict.generation[1] ^= 1;
            VJ_TEST_REQUIRE(!merge_declaration_row(rows, conflict, index, error));
            VJ_TEST_REQUIRE(rows == catalogue && index.size() == 2); ++malformed;
        }
    }

    {
        Catalogue namespaced = catalogue; namespaced.universe.declarations = 4;
        DeclarationRow module; module.identity[0] = 3; module.module = namespaced.module;
        module.generation = namespaced.universe.identity; module.kind = schema.module_kind;
        namespaced.declarations.push_back(module);
        DeclarationRow global; global.identity[0] = 4; global.module = namespaced.module;
        global.generation = namespaced.universe.identity; global.kind = schema.variable_kind;
        global.enclosing = {3}; global.signature = {1}; namespaced.declarations.push_back(global);
        Image image; image.entry.kind = global_initializer; image.entry.owner = {4};
        image.entry.enclosing = {3}; image.entry.expression = {0}; image.entry.published = true;
        image.expressions.resize(1); image.expressions[0].type = {1};
        image.expressions[0].conversions_complete = image.expressions[0].storage_conversions_complete = true;
        image.expression_order = {{0}}; namespaced.bodies.push_back(std::move(image));
        for (auto& body : namespaced.bodies) body.universe = namespaced.universe;
        const auto wire = encode_catalogue(namespaced, schema, error); VJ_TEST_REQUIRE(wire);
        VJ_TEST_REQUIRE(decode_catalogue(*wire, namespaced.universe, schema, error) == std::optional(namespaced));
        namespaced.declarations[2].kind = schema.function_kind; namespaced.declarations[2].signature = {1};
        VJ_TEST_REQUIRE(!encode_catalogue(namespaced, schema, error));
        VJ_TEST_REQUIRE(!decode_catalogue(raw(namespaced), namespaced.universe, schema, error)); ++malformed;
    }

    // Independent Python hashlib vectors use uint64 LE length framing, including
    // the largest offset and ambiguous concatenations across module/context.
    auto hex = [](const Identity& id) {
        std::string result; constexpr char digits[] = "0123456789abcdef";
        for (auto b : id) { result.push_back(digits[b >> 4]); result.push_back(digits[b & 15]); }
        return result;
    };
    VJ_TEST_REQUIRE(hex(vj::checked_declaration_identity("/producer/pkg/provider.vj", "context-123", 7, UINT64_MAX)) ==
        "c8a892b1a7737c07cf6600e72f0edff45019fbf2ae2bca44de476758cab184e3");
    VJ_TEST_REQUIRE(hex(vj::checked_declaration_identity("ab", "c", 0, 0)) ==
        "d72cff47fc3a88ed5c7c18f620fa515a1862296b83027c987f56dc33fde148b3");
    VJ_TEST_REQUIRE(hex(vj::checked_declaration_identity("a", "bc", 0, 0)) ==
        "962f62f97df9c4f382624704adf493e3b793a404302728514f48e060c946db1c");
    const std::string canonical_context(64,'a');
    VJ_TEST_REQUIRE(vj::checked_declaration_identity("/build/pkg/module.vj",canonical_context,7,12)==
        vj::checked_declaration_identity("/installed/pkg/module.vj",canonical_context,7,12));
    VJ_TEST_REQUIRE(vj::checked_declaration_identity("/build/pkg/module.vj",canonical_context,7,12)!=
        vj::checked_declaration_identity("/installed/pkg/module.vj",std::string(64,'b'),7,12));
    std::cout << "checked body catalogue: two-body shared universe, " << wire_controls
              << " malformed wire and " << malformed
              << " malformed shape/resource controls, three declaration-key vectors passed\n";
}
