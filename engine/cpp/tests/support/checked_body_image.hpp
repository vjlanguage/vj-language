#pragma once

#include "vj/checked_body_image_codec.hpp"
#include "vj/checked_body_image_capture.hpp"
#include "vj/checked_body_catalogue_codec.hpp"
#include "vj/checked_declaration_identity.hpp"
#include "vj/checked_source_owner.hpp"
#include "require.hpp"
#include <memory>
#include <utility>

inline void checked_body_images_are_bounded_and_source_free() {
    using namespace vj::semantic::body_image;
    const Schema schema{25, 14, 9, 11, 2, 1, 21, 11};
    Image image;
    image.universe.identity[0] = 0x42;
    image.universe.types = 4; image.universe.symbols = 4; image.universe.declarations = 2;
    image.entry.kind = named_function; image.entry.owner = {1}; image.entry.signature = {1};
    image.entry.statement = {0}; image.entry.published = true;
    image.entry.parameters = {{2}}; image.entry.own_parameter_count = 1;
    image.entry.formals = {{{1}, {2}, {2}}};
    image.expressions.resize(2);
    for (auto& e : image.expressions) {
        e.type = {2}; e.conversions_complete = true; e.storage_conversions_complete = true;
    }
    auto& literal = image.expressions[0];
    literal.integer_value = INT64_MIN; literal.float_bits = UINT64_C(0xfff8000000000042);
    literal.string_value = std::string("a\0b\xff", 4); literal.has_literal_value = true;
    literal.source_offset = UINT64_MAX;
    auto& call = image.expressions[1]; call.kind = schema.call_kind;
    call.operands = {{0}}; call.has_callee_operand = true;
    call.checked_arguments = {{0}}; call.checked_argument_count = 1;
    call.binding = {3}; call.call_target = {3}; call.call_signature = {3};
    call.fact_call_target = {4}; call.fact_call_signature = {4};
    call.instantiation.arguments = {{2}};
    call.instantiation.receivers = {{{2}, {3}}}; call.instantiation.published = true;
    call.conversions = {{1, {2}, {3}, {4}}};
    call.captures = {{{4}, true}};
    image.statements.resize(2); image.statements[0].children = {{1}};
    image.statements[1].parent = {0}; image.statements[1].primary = {1};
    image.cleanup_regions = {{{0}, {1}, {}}};
    image.expression_order = {{0}, {1}}; image.callable_uses = {{1}};
    image.discovery_roots = {{2}}; image.discovery_bindings = {{3}};
    image.hosts = {{0, {1}}, {9, {2}}};
    std::string error;
    const auto bytes = encode(image, schema, error); VJ_TEST_REQUIRE(bytes && error.empty());
    const auto decoded = decode(*bytes, image.universe, schema, error);
    VJ_TEST_REQUIRE(decoded && *decoded == image && error.empty());
    VJ_TEST_REQUIRE(encode(*decoded, schema, error) == bytes);
    auto template_image = image;
    template_image.expressions[0].template_is_backtick = true;
    const auto template_bytes = encode(template_image, schema, error);
    VJ_TEST_REQUIRE(template_bytes && error.empty());
    VJ_TEST_REQUIRE(decode(*template_bytes, image.universe, schema, error) == template_image);
    for (std::uint32_t legacy_version : {1U, 2U, 3U}) {
        auto expected_legacy = image;
        if (legacy_version == 3) {
            expected_legacy.expressions[0].template_parts = {"legacy"};
            expected_legacy.expressions[0].template_part_is_expression = {false};
            expected_legacy.expressions[0].template_is_backtick = true;
        }
        detail::Writer legacy;
        for (auto c : detail::magic) legacy.byte(c);
        legacy.field(legacy_version); legacy.field(expected_legacy.universe); legacy.field(expected_legacy.entry);
        legacy.field(static_cast<std::uint32_t>(expected_legacy.expressions.size()));
        for (const auto& e : expected_legacy.expressions) {
            legacy.field(e.kind); legacy.field(e.type); legacy.field(e.fact_binding);
            legacy.field(e.fact_call_target); legacy.field(e.fact_call_signature);
            legacy.field(e.source_offset); legacy.field(e.operation); legacy.field(e.member_operation);
            legacy.field(e.binding); legacy.field(e.reference_declaration); legacy.field(e.reference_signature);
            legacy.field(e.reference_identity); legacy.field(e.has_reference);
            legacy.field(e.call_target); legacy.field(e.call_variant); legacy.field(e.call_signature);
            legacy.field(e.instantiation); legacy.field(e.receiver_parameter_count);
            legacy.field(e.argument_count); legacy.field(e.checked_argument_count);
            legacy.field(e.has_type_arguments); legacy.field(e.has_workflow_input); legacy.field(e.has_callee_operand);
            legacy.field(e.unary_prefix); legacy.field(e.lambda_parameter_count);
            legacy.field(e.conversions_complete); legacy.field(e.storage_conversions_complete);
            legacy.field(e.conversions); legacy.field(e.storage_conversions); legacy.field(e.captures);
            legacy.field(e.lambda_formals); legacy.field(e.lambda_expression); legacy.field(e.lambda_statement);
            legacy.field(e.lambda_is_expression);
            if (legacy_version >= 2) legacy.field(e.lambda_asynchronous);
            legacy.field(e.operands); legacy.field(e.checked_arguments);
            legacy.field(e.match_patterns); legacy.field(e.match_values); legacy.field(e.match_bodies);
            legacy.field(e.match_is_block); legacy.field(e.field_names); legacy.field(e.field_is_spread);
            legacy.field(e.operand_is_spread); legacy.field(e.borrowable_access_chain);
            legacy.field(e.borrowable_access_chain_complete); legacy.field(e.integer_value);
            legacy.field(e.float_bits); legacy.field(e.bool_value); legacy.field(e.string_value);
            legacy.field(e.member_name); legacy.field(e.has_literal_value);
            if (legacy_version >= 3) {
                legacy.field(e.template_parts); legacy.field(e.template_part_is_expression);
            }
        }
        legacy.field(image.statements); legacy.field(image.patterns); legacy.field(image.cleanup_regions);
        legacy.field(image.expression_order); legacy.field(image.discovery_roots); legacy.field(image.discovery_bindings);
        legacy.field(image.hosts); legacy.field(image.callable_uses); legacy.field(image.lambdas);
        VJ_TEST_REQUIRE(legacy.good);
        auto legacy_image = decode(legacy.bytes, image.universe, schema, error);
        VJ_TEST_REQUIRE(legacy_image && *legacy_image == expected_legacy && error.empty());
    }
    // This data-only control deliberately owns no source arena or AST objects.
    auto source_free_bytes = *bytes; const auto universe = image.universe;
    {
        Image temporary = image;
        VJ_TEST_REQUIRE(encode(temporary, schema, error) == bytes);
    }
    VJ_TEST_REQUIRE(decode(source_free_bytes, universe, schema, error) == decoded);
    std::size_t rejected = 0;
    for (std::size_t size = 0; size < bytes->size(); ++size) {
        VJ_TEST_REQUIRE(!decode(std::span(*bytes).first(size), universe, schema, error));
        ++rejected;
    }
    auto wire_reject = [&](std::vector<std::uint8_t> wire) {
        auto invalid = decode(wire, universe, schema, error);
        VJ_TEST_REQUIRE(!invalid && !error.empty()); ++rejected;
    };
    auto suffix = *bytes; suffix.push_back(0); wire_reject(std::move(suffix));
    auto magic = *bytes; magic[0] ^= 1; wire_reject(std::move(magic));
    auto version = *bytes; version[8] = 7; wire_reject(std::move(version));
    auto foreign = universe; foreign.identity[31] = 1;
    VJ_TEST_REQUIRE(!decode(*bytes, foreign, schema, error)); ++rejected;
    foreign = universe; ++foreign.types;
    VJ_TEST_REQUIRE(!decode(*bytes, foreign, schema, error)); ++rejected;
    // The entry parameter vector starts after 12 header +44 universe +28
    // fixed entry bytes. Its count is checked before any vector allocation.
    constexpr std::size_t parameters_count = 84;
    auto count = *bytes;
    for (std::size_t i = 0; i < 4; ++i) count[parameters_count+i] = 0xff;
    wire_reject(std::move(count));
    detail::Writer prefix; prefix.field(image.entry.kind); prefix.field(image.entry.owner);
    prefix.field(image.entry.enclosing); prefix.field(image.entry.signature); prefix.field(image.entry.statement);
    prefix.field(image.entry.expression); prefix.field(image.entry.own_parameter_count);
    prefix.field(image.entry.parameters); prefix.field(image.entry.formals);
    auto boolean = *bytes; boolean[56 + prefix.bytes.size()] = 2; wire_reject(std::move(boolean));
    std::size_t malformed = 0;
    auto reject = [&](auto mutate) {
        Image bad = image; mutate(bad);
        VJ_TEST_REQUIRE(!encode(bad, schema, error) && !error.empty());
        // Bypass encoder validation to prove decoder independently rejects.
        detail::Writer raw; for (auto c : detail::magic) raw.byte(c);
        raw.field(std::uint32_t{4}); raw.field(bad);
        VJ_TEST_REQUIRE(!decode(raw.bytes, universe, schema, error) && !error.empty());
        ++malformed;
    };
    reject([](auto& b) { b.entry.owner = {3}; });
    reject([](auto& b) { b.entry.published = false; });
    reject([](auto& b) { b.entry.signature = {}; });
    reject([](auto& b) { b.entry.parameters.push_back({2}); });
    reject([](auto& b) { b.entry.own_parameter_count = 2; });
    reject([](auto& b) { b.entry.formals.push_back({{2}, {1}, {}}); });
    reject([](auto& b) { b.expressions[0].type = {5}; });
    reject([](auto& b) { b.expressions[0].kind = 26; });
    reject([](auto& b) { b.expressions[0].conversions_complete = false; });
    reject([](auto& b) { b.expressions[1].has_reference = true; });
    reject([](auto& b) { b.expressions[1].checked_argument_count = 0; });
    reject([](auto& b) { b.expressions[1].operands = {{}}; });
    reject([](auto& b) { b.expressions[0].operands = {{1}}; });
    reject([](auto& b) { b.statements[1].children = {{0}}; });
    reject([](auto& b) { b.cleanup_regions[0].body = {0}; });
    reject([](auto& b) { b.cleanup_regions[0].parent = {1}; });
    reject([](auto& b) { b.statements[0].parent = {1}; });
    reject([](auto& b) { b.expression_order[0] = {1}; });
    reject([](auto& b) { b.expression_order[0] = {}; });
    reject([](auto& b) { b.expressions[0].match_patterns = {{}}; });
    reject([](auto& b) { b.expressions[0].field_names = {"x"}; });
    reject([](auto& b) { b.hosts[1].identity = 0; });
    reject([](auto& b) { b.lambdas = {{{0}, 0}}; });
    reject([](auto& b) { b.expressions[1].conversions[0].source = {}; });
    reject([](auto& b) { b.expressions[1].instantiation.published = false; });
    reject([](auto& b) { b.expressions[1].instantiation.arguments = {{}}; });
    reject([](auto& b) { b.expressions[1].instantiation.receivers[0].value = {}; });
    reject([](auto& b) { b.expressions[1].instantiation.receivers.push_back(b.expressions[1].instantiation.receivers[0]); });
    reject([](auto& b) { b.expressions[1].captures[0].binding = {}; });
    reject([](auto& b) { b.expressions[1].captures.push_back(b.expressions[1].captures[0]); });
    Image aggregate = image;
    aggregate.expressions[0].field_names.resize(max_items / 2);
    aggregate.expressions[0].field_is_spread.resize(max_items / 2);
    VJ_TEST_REQUIRE(!encode(aggregate, schema, error) && error == "body image aggregate resource limit");
    detail::Writer oversized; for (auto c : detail::magic) oversized.byte(c);
    oversized.field(std::uint32_t{4}); oversized.field(aggregate);
    VJ_TEST_REQUIRE(oversized.good && !decode(oversized.bytes, universe, schema, error)); ++malformed;
    Image deep = image; deep.statements.resize(4096);
    deep.statements[0].children = {{1}};
    for (std::uint32_t i = 1; i < deep.statements.size(); ++i) {
        deep.statements[i].parent = {i - 1};
        if (i + 1 < deep.statements.size()) deep.statements[i].children = {{i + 1}};
    }
    auto deep_bytes = encode(deep, schema, error); VJ_TEST_REQUIRE(deep_bytes);
    VJ_TEST_REQUIRE(decode(*deep_bytes, universe, schema, error) == std::optional<Image>{deep});
    // A separate lambda/pattern graph preserves cross-table edges and parent
    // links without incorrectly rejecting shared DAG operands.
    Image lambda = image; lambda.expressions[1].kind = schema.lambda_kind;
    lambda.expressions[1].has_callee_operand = false;
    lambda.expressions[1].lambda_is_expression = true; lambda.expressions[1].lambda_expression = {0};
    lambda.expressions[1].lambda_asynchronous = true;
    lambda.expressions[1].lambda_formals = {{{3}, {2}, {}}};
    lambda.expressions[1].lambda_parameter_count = 1; lambda.lambdas = {{{1}, 0}};
    lambda.patterns.resize(2); lambda.patterns[0].inner = {1};
    lambda.statements[1].pattern = {0};
    auto lambda_bytes = encode(lambda, schema, error); VJ_TEST_REQUIRE(lambda_bytes);
    VJ_TEST_REQUIRE(decode(*lambda_bytes, universe, schema, error) == std::optional<Image>{lambda});
    lambda.patterns[1].inner = {0}; VJ_TEST_REQUIRE(!encode(lambda, schema, error));
    Image initializer = image; initializer.entry = {};
    initializer.entry.kind = global_initializer; initializer.entry.owner = {2};
    initializer.entry.expression = {1}; initializer.entry.published = true;
    auto initializer_bytes = encode(initializer, schema, error); VJ_TEST_REQUIRE(initializer_bytes);
    VJ_TEST_REQUIRE(decode(*initializer_bytes, universe, schema, error) == std::optional<Image>{initializer});
    std::cout << "checked body image: exact scalar/byte and graph roundtrips, " << rejected
              << " malformed wire controls and " << malformed << " malformed shape controls passed\n";
}

inline void checked_source_bodies_capture_without_syntax_payloads() {
    using namespace vj::semantic::body_image;
    std::vector<std::pair<Universe, std::vector<std::uint8_t>>> retained;
    std::size_t captured = 0;
    std::size_t parent_rejections = 0, order_rejections = 0, lambda_rejections = 0;
    std::optional<Catalogue> retained_catalogue;
    std::vector<std::uint8_t> retained_catalogue_bytes;
    {
        std::string error;
        auto owner = vj::semantic::CheckedSourceOwner::check(
            "enum Choice { Empty, Number(int) } "
            "func echo<T>(value: T) -> T { return value; } "
            "async func task(value: int) -> int { return value; } "
            "let seed: int = echo<int>(19); "
            "func main() -> int { mut count: int = 0; while count < 2 { count = count + 1; } "
            "for index in 0..1 { count = count + index; } for item in [0] { count = count + item; } "
            "let read: func() -> int = () => seed + count; "
            "let choice = Choice::Number(read()); "
            "let selected = match choice { Choice::Number(n) => n, _ => 0 }; "
            "return echo<int>(selected); }",
            std::filesystem::absolute("tests/bodyImageCapture.vj").string(), error);
        if (!owner) std::cerr << error << '\n'; VJ_TEST_REQUIRE(owner);
        auto* analyzer = const_cast<SemanticAnalyzer*>(owner->graph().nodes()[0].analyzer);
        // Fixture-local reference tables prove capture/transport only. Production
        // package catalogue authentication is deliberately not simulated here.
        std::unordered_map<const Type*, TypeRef> types;
        std::unordered_map<const Symbol*, SymbolRef> symbols;
        std::unordered_map<const ASTDecl*, DeclarationRef> declarations;
        auto declare = [&](const ASTDecl* p) {
            auto [it, added] = declarations.try_emplace(p, DeclarationRef{static_cast<std::uint32_t>(declarations.size() + 1)});
            (void)added; return it->second;
        };
        ReferencePublisher publisher;
        publisher.type = [&](const Type* p) { return types.try_emplace(p, TypeRef{static_cast<std::uint32_t>(types.size()+1)}).first->second; };
        publisher.symbol = [&](const Symbol* p) { return symbols.try_emplace(p, SymbolRef{static_cast<std::uint32_t>(symbols.size()+1)}).first->second; };
        publisher.declaration = declare;
        publisher.function = [&](const ASTFuncDecl* p) {
            auto found = analyzer->declarations.function(p);
            return found ? declare(found->declaration) : DeclarationRef{};
        };
        publisher.universe = [&] {
            Universe u; u.identity[0] = 0x73;
            u.types = static_cast<std::uint32_t>(types.size()); u.symbols = static_cast<std::uint32_t>(symbols.size());
            u.declarations = static_cast<std::uint32_t>(declarations.size()); return u;
        };
        std::vector<Image> captured_images;
        auto verify = [&](const std::shared_ptr<const CheckedTypedBody>& body) {
            VJ_TEST_REQUIRE(body);
            BindingEnvironment environment;
            if (body->owner) {
                const auto& f = body->function_entry.signature->as.function;
                environment.own_parameter_count = static_cast<std::uint32_t>(f.type_param_count);
                for (std::size_t i = 0; i < f.type_param_count; ++i) environment.parameters.push_back(f.type_param_variables[i]);
            }
            auto first = capture(*body, publisher, environment, error);
            if (!first) std::cerr << error << '\n'; VJ_TEST_REQUIRE(first);
            const auto bytes = encode(*first, source_schema, error); VJ_TEST_REQUIRE(bytes);
            VJ_TEST_REQUIRE(decode(*bytes, first->universe, source_schema, error) == first);
            for (const auto& fact : body->expressions) {
                auto* source = const_cast<ASTExpr*>(fact.source);
                source->as = {}; source->inferred_type = nullptr; source->type = ASTExprType::EXPR_NULL;
            }
            for (const auto& fact : body->statements) {
                auto* source = const_cast<ASTStmt*>(fact.source); source->as = {}; source->type = ASTStmtType::STMT_EMPTY;
            }
            auto indexed = *body;
            indexed.function_entry.root = nullptr;
            for (auto& f : indexed.expressions) f.source = nullptr;
            for (auto& f : indexed.statements) { f.source = nullptr; f.parent = nullptr; }
            for (auto& f : indexed.patterns) {
                f.source = nullptr; f.variant_inner = nullptr;
                f.variant_elements.clear(); f.variant_field_patterns.clear();
            }
            for (auto& f : indexed.statement_structures) {
                f.statement = nullptr; f.pattern = nullptr; f.children.clear();
                f.primary_expression = nullptr; f.secondary_expression = nullptr; f.tertiary_expression = nullptr;
                f.declaration_initializer = nullptr; f.range_start = nullptr; f.range_end = nullptr;
            }
            for (auto& f : indexed.expression_structures) {
                f.expression = nullptr; f.operands.clear(); f.checked_arguments.clear();
                for (auto& arm : f.match_arms) { arm.pattern = nullptr; arm.value = nullptr; arm.body = nullptr; }
            }
            auto second = capture(indexed, publisher, environment, error);
            VJ_TEST_REQUIRE(second && second == first);
            VJ_TEST_REQUIRE(encode(*second, source_schema, error) == bytes);
            if (!indexed.statements.empty()) {
                auto bad = indexed; bad.statements.front().parent_index = static_cast<std::uint32_t>(bad.statements.size());
                VJ_TEST_REQUIRE(!capture(bad, publisher, environment, error)); ++parent_rejections;
            }
            if (!indexed.expression_order_indices.empty()) {
                auto bad = indexed; bad.expression_order_indices.front() = static_cast<std::uint32_t>(bad.expressions.size());
                VJ_TEST_REQUIRE(!capture(bad, publisher, environment, error)); ++order_rejections;
            }
            if (!indexed.discovery_lambdas.empty()) {
                auto bad = indexed; bad.discovery_lambdas.front().expression_index = static_cast<std::uint32_t>(bad.expressions.size());
                VJ_TEST_REQUIRE(!capture(bad, publisher, environment, error)); ++lambda_rejections;
            }
            auto missing = publisher; missing.type = [](const Type*) { return TypeRef{}; };
            VJ_TEST_REQUIRE(!capture(*body, missing, environment, error));
            if (body->owner && environment.own_parameter_count) {
                auto bad = environment; bad.own_parameter_count = 0;
                VJ_TEST_REQUIRE(!capture(*body, publisher, bad, error));
            }
            captured_images.push_back(*first);
            retained.emplace_back(first->universe, *bytes); ++captured;
        };
        // Seal every body before poisoning any shared syntax payload.
        std::vector<std::shared_ptr<const CheckedTypedBody>> bodies;
        for (const auto& [function, summary] : analyzer->checked_body_summaries) {
            auto body = CheckedTypedBody::seal(function, summary, summary.facts(), error);
            if (!body) std::cerr << "body capture function " << function->name << ": " << error << '\n';
            VJ_TEST_REQUIRE(body); bodies.push_back(std::move(body));
        }
        std::size_t global_count = 0;
        for (const auto* global : owner->globals()) {
            const auto* declaration = global->declaration;
            if (!declaration || declaration->type != ASTDeclType::DECL_VARIABLE) continue;
            const auto& summary = analyzer->checked_global_summaries.at(declaration);
            auto body = CheckedTypedBody::seal_initializer(declaration, summary, error);
            if (!body) std::cerr << "body capture initializer: " << error << '\n';
            VJ_TEST_REQUIRE(body); bodies.push_back(std::move(body)); ++global_count;
        }
        VJ_TEST_REQUIRE(global_count == 1);
        for (const auto& body : bodies) verify(body);
        // Assemble the fixture's complete reference rows, then freeze ONE final
        // universe for all four bodies. These fixture rows are transport data,
        // not a substitute for ordinary package/dependency admission.
        Catalogue catalogue; catalogue.module = "tests/bodyImageCapture.vj";
        catalogue.declarations.resize(declarations.size());
        catalogue.symbols.resize(symbols.size());
        for (const auto& [source, ref] : symbols) {
            auto& row = catalogue.symbols[ref.value - 1];
            row.name = source->name ? source->name : "";
            row.link_name = source->link_name ? source->link_name : "";
            row.kind = static_cast<std::uint32_t>(source->kind); row.flags = source->flags;
            row.effects = source->function_effects; row.host_identity = source->compiler_host_identity;
            row.visibility = static_cast<std::uint32_t>(source->visibility);
            row.overload_index = source->overload_index; row.enum_discriminant = source->enum_discriminant;
            row.source_offset = source->location.offset;
            if (source->type) row.type = publisher.type(source->type);
            if (const auto d = declarations.find(source->declaration); d != declarations.end()) row.declaration = d->second;
        }
        catalogue.universe = publisher.universe();
        for (const auto& [source, ref] : declarations) {
            auto& row = catalogue.declarations[ref.value - 1];
            row.module = catalogue.module; row.generation = catalogue.universe.identity;
            row.kind = static_cast<std::uint32_t>(source->type); row.source_offset = source->location.offset;
            row.identity = vj::checked_declaration_identity(catalogue.module, "fixture-reference-universe", row.kind, row.source_offset);
        }
        for (auto& image : captured_images) {
            image.universe = catalogue.universe;
            auto& row = catalogue.declarations[image.entry.owner.value - 1];
            row.signature = image.entry.signature; row.parameters = image.entry.parameters;
            row.own_parameter_count = image.entry.own_parameter_count;
            for (const auto& statement : image.statements) {
                if (statement.declaration.empty()) continue;
                auto& local = catalogue.declarations[statement.declaration.value - 1];
                local.enclosing = image.entry.owner; local.parameters = image.entry.parameters;
                local.signature = statement.declaration_type;
            }
        }
        for (auto& symbol : catalogue.symbols)
            if (!symbol.declaration.empty()) symbol.lexical_owner = catalogue.declarations[symbol.declaration.value - 1].enclosing;
        catalogue.bodies = std::move(captured_images);
        const CatalogueSchema schema{source_schema,
            static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION),
            static_cast<std::uint32_t>(ASTDeclType::DECL_VARIABLE), SYMBOL_MODULE, 4};
        auto encoded = encode_catalogue(catalogue, schema, error);
        if (!encoded) std::cerr << "real body catalogue: " << error << '\n';
        VJ_TEST_REQUIRE(encoded);
        retained_catalogue_bytes = std::move(*encoded); retained_catalogue = std::move(catalogue);
    }
    // The source owner and all transient pointer maps are now destroyed.
    VJ_TEST_REQUIRE(captured == 4);
    for (const auto& [universe, bytes] : retained) {
        std::string error; auto body = decode(bytes, universe, source_schema, error);
        VJ_TEST_REQUIRE(body && encode(*body, source_schema, error) == std::optional(bytes));
    }
    const CatalogueSchema catalogue_schema{source_schema,
        static_cast<std::uint32_t>(ASTDeclType::DECL_FUNCTION),
        static_cast<std::uint32_t>(ASTDeclType::DECL_VARIABLE), SYMBOL_MODULE, 4};
    std::string catalogue_error;
    VJ_TEST_REQUIRE(retained_catalogue && retained_catalogue->bodies.size() == 4);
    VJ_TEST_REQUIRE(decode_catalogue(retained_catalogue_bytes, retained_catalogue->universe,
        catalogue_schema, catalogue_error) == retained_catalogue);
    VJ_TEST_REQUIRE(parent_rejections > 0 && order_rejections > 0 && lambda_rejections > 0);
    std::cout << "indexed body capture: identical bytes after topology syntax retirement; " << parent_rejections << " parent, "
        << order_rejections << " order and " << lambda_rejections << " lambda identity rejections passed\n";
    std::cout << "checked body catalogue capture: four real bodies share a frozen universe after source-owner destruction\n";
    std::cout << "checked body capture: " << captured
              << " sealed generic/async/closure/loop/initializer bodies survive syntax poisoning and source-owner destruction\n";
}

inline void candidate_generation_clone_accounts_tables_and_cleanup_rows() {
    using namespace vj::engine::cpp;

    CheckedProgramTables source;
    source.host_nominals_.emplace(3, 7);
    source.host_signatures_.emplace(5, 11);
    source.function_names_.push_back("body");
    source.function_source_offsets_.push_back(23);
    source.function_source_paths_.push_back("pkg/body.vj");
    source.function_signatures_.push_back(11);
    source.function_results_.push_back(7);
    source.globals_.push_back({1, 1, {}});
    source.global_types_.push_back(13);
    source.global_bindings_.emplace_back();
    source.initializers_.push_back(0);
    source.captures_.push_back({1, 2, 3, 4});
    source.capture_types_.push_back(19);
    CheckedFunctionTables function;
    VjCppScalarCfgBlock block{};
    block.instruction_count = 1;
    function.blocks.push_back(block);
    VjCppScalarCfgInstruction instruction{};
    instruction.opcode = VJ_CPP_OPCODE_REGISTER_CLEANUP;
    instruction.reserved = 1;
    instruction.immediate = 17;
    instruction.reserved2 = 3;
    function.instructions.push_back(instruction);
    source.functions_.push_back(std::move(function));

    auto complete_budget = std::make_shared<ComponentCandidateMemory>(4096);
    auto clone = source.clone_function_rows_into(complete_budget);
    VJ_TEST_REQUIRE(clone.host_nominals_ == source.host_nominals_);
    VJ_TEST_REQUIRE(clone.host_signatures_ == source.host_signatures_);
    VJ_TEST_REQUIRE(clone.function_signatures_ == source.function_signatures_);
    VJ_TEST_REQUIRE(clone.function_results_ == source.function_results_);
    VJ_TEST_REQUIRE(clone.function_names_ == source.function_names_);
    VJ_TEST_REQUIRE(clone.function_source_offsets_ == source.function_source_offsets_);
    VJ_TEST_REQUIRE(clone.function_source_paths_ == source.function_source_paths_);
    VJ_TEST_REQUIRE(clone.globals_.size() == source.globals_.size());
    VJ_TEST_REQUIRE(clone.globals_[0].scalar_type == source.globals_[0].scalar_type);
    VJ_TEST_REQUIRE(clone.globals_[0].initialized == source.globals_[0].initialized);
    VJ_TEST_REQUIRE(clone.global_types_ == source.global_types_);
    VJ_TEST_REQUIRE(clone.global_bindings_ == source.global_bindings_);
    VJ_TEST_REQUIRE(clone.initializers_ == source.initializers_);
    VJ_TEST_REQUIRE(clone.captures_.size() == source.captures_.size());
    VJ_TEST_REQUIRE(clone.captures_[0].source_local_slot == source.captures_[0].source_local_slot);
    VJ_TEST_REQUIRE(clone.captures_[0].target_local_slot == source.captures_[0].target_local_slot);
    VJ_TEST_REQUIRE(clone.captures_[0].scalar_type == source.captures_[0].scalar_type);
    VJ_TEST_REQUIRE(clone.captures_[0].mode == source.captures_[0].mode);
    VJ_TEST_REQUIRE(clone.capture_types_ == source.capture_types_);
    VJ_TEST_REQUIRE(clone.function_signatures_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.function_results_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.function_names_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.function_source_offsets_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.function_source_paths_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.globals_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.global_types_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.global_bindings_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.initializers_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.captures_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.capture_types_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.functions_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.host_nominals_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.host_signatures_.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.functions_[0].blocks.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.functions_[0].instructions.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.functions_[0].cleanup_regions.get_allocator().memory() == complete_budget);
    VJ_TEST_REQUIRE(clone.functions_[0].derived_cleanup_regions.empty());
    CheckedProgramTables map_source;
    map_source.host_nominals_.emplace(3, 7);
    map_source.host_signatures_.emplace(5, 11);
    auto map_budget = std::make_shared<ComponentCandidateMemory>(4096);
    auto map_clone = map_source.clone_function_rows_into(map_budget);
    const auto host_map_bytes = map_budget->reserved_bytes();
    VJ_TEST_REQUIRE(map_clone.host_nominals_.get_allocator().memory() == map_budget);
    VJ_TEST_REQUIRE(map_clone.host_signatures_.get_allocator().memory() == map_budget);
    const auto expected_accounted_bytes = host_map_bytes + 2 * sizeof(std::uint32_t) +
        2 * sizeof(CheckedProgramTables::CandidateString) +
        sizeof(std::uint64_t) + sizeof(VjCppScalarCfgGlobal) + sizeof(CheckedGlobalBinding) +
        3 * sizeof(std::uint32_t) + sizeof(VjCppScalarCfgCapture) + sizeof(CheckedFunctionTables) +
        sizeof(VjCppScalarCfgBlock) +
        sizeof(VjCppScalarCfgInstruction) +
        2 * sizeof(VjCppScalarCfgCleanupRegion);
    VJ_TEST_REQUIRE(complete_budget->reserved_bytes() == expected_accounted_bytes);
    const auto source_view = source.functions_[0].view();
    const auto clone_view = clone.functions_[0].view();
    VJ_TEST_REQUIRE(clone_view.cleanup_region_count == source_view.cleanup_region_count);
    for (std::size_t i = 0; i < source_view.cleanup_region_count; ++i) {
        VJ_TEST_REQUIRE(clone_view.cleanup_regions[i].site_identity == source_view.cleanup_regions[i].site_identity);
        VJ_TEST_REQUIRE(clone_view.cleanup_regions[i].body_block == source_view.cleanup_regions[i].body_block);
        VJ_TEST_REQUIRE(clone_view.cleanup_regions[i].parent_block == source_view.cleanup_regions[i].parent_block);
    }

    auto insufficient_budget = std::make_shared<ComponentCandidateMemory>(expected_accounted_bytes - 1);
    bool rejected = false;
    try {
        (void)source.clone_function_rows_into(insufficient_budget);
    } catch (const ComponentCandidateMemory::LimitExceeded&) {
        rejected = true;
    }
    VJ_TEST_REQUIRE(rejected && insufficient_budget->reserved_bytes() == 0);
    VJ_TEST_REQUIRE(source.functions_[0].instructions.size() == 1);
}
