#include "vj/component_process_environment.hpp"
#include "support/require.hpp"
#include <iostream>

using namespace vj::engine::cpp;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result;
    result.kind = kind;
    result.children.assign(children.begin(), children.end());
    return result;
}

struct Fixture {
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<const CheckedComponentProgram> code;
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<const ComponentReferenceOwner> references;
    std::shared_ptr<ConstructionRoots> roots;
    std::unique_ptr<ComponentProcessEnvironment> process;
    std::uint32_t listener_word = 0;
    std::uint32_t bool_word = 0;

    static bool validate(void* raw, const CheckedValueLayouts&, std::uint32_t shape,
        VjValue value, std::string& error) {
        const auto& fixture = *static_cast<Fixture*>(raw);
        if (shape == fixture.listener_word - 1 && value.tag == VJ_VALUE_FUNCTION_ID &&
            value.auxiliary == fixture.heap->arena_id() && value.payload < fixture.code->functions().size() &&
            fixture.code->functions()[value.payload].signature == fixture.listener_word &&
            !fixture.code->functions()[value.payload].closure_code) return true;
        error = "only the checked top-level function ID zero is valid in this fixture";
        return false;
    }

    Fixture() {
        auto graph = CheckedTypeGraph::admit_owned({
            node(IR_TYPE_VOID),
            node(IR_TYPE_ANY),
            node(IR_TYPE_STRING),
            node(IR_TYPE_FUNCTION, {0, 1, 2}),
            node(IR_TYPE_I1),
        }, {3, 4}, error);
        VJ_TEST_REQUIRE(graph);
        listener_word = *graph->identity(3);
        bool_word = *graph->identity(4);
        const auto void_word = *graph->identity(0);
        CheckedProgramTables tables;
        tables.function_signatures_ = {listener_word};
        tables.function_results_ = {void_word};
        tables.function_names_ = {"onUncaughtException"};
        tables.checked_types_ = std::move(*graph);
        tables.functions_.resize(1);
        auto& listener = tables.functions_[0];
        listener.descriptor.value_count = 2;
        listener.descriptor.local_count = 2;
        listener.descriptor.result_type = VJ_CPP_SCALAR_VOID;
        listener.parameters = {{0, VJ_CPP_SCALAR_HANDLE, 0}, {1, VJ_CPP_SCALAR_STRING, 1}};
        listener.blocks = {{.terminator = {.kind = VJ_CPP_TERMINATOR_RETURN,
            .value = UINT32_MAX, .result_type = VJ_CPP_SCALAR_VOID}}};
        auto source = CheckedSourceProgram::publish_tables(std::move(tables), error);
        VJ_TEST_REQUIRE(source);
        code = CheckedComponentProgram::freeze(source, 4096, error);
        VJ_TEST_REQUIRE(code);
        VJ_TEST_REQUIRE(code->functions().size() == 1);
        VJ_TEST_REQUIRE(code->functions()[0].signature == listener_word);
        VJ_TEST_REQUIRE(!code->functions()[0].closure_code);
        shapes = code->shapes();
        VJ_TEST_REQUIRE(shapes);
        VJ_TEST_REQUIRE(*shapes->graph().identity(3) == listener_word);
        VJ_TEST_REQUIRE(*shapes->graph().identity(4) == bool_word);
        heap = std::make_shared<ComponentHeap>(shapes, 8, 64);
        references = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
            heap->arena_id(), 1, std::shared_ptr<void>(this, [](void*) {}), validate,
        });
        VJ_TEST_REQUIRE(heap->bind_references(references, error));
        roots = std::make_shared<ConstructionRoots>(references);
        process = ComponentProcessEnvironment::create(heap, references, roots, {}, error);
        VJ_TEST_REQUIRE(process);
    }
};

int main() {
    Fixture fixture;
    auto output = ValueConstruction::create(fixture.shapes, fixture.roots, fixture.bool_word, fixture.error);
    VJ_TEST_REQUIRE(output);
    const std::uint64_t listener_id[]{0};
    const std::span<const std::uint64_t> arguments[]{listener_id};
    VJ_TEST_REQUIRE(fixture.process->execute(VJCompilerHostIdentity::ProcessOnUncaughtException,
        arguments, fixture.bool_word, *output, fixture.error, fixture.listener_word));
    const auto listeners = fixture.process->uncaught_exception_listeners();
    VJ_TEST_REQUIRE(listeners.size() == 1);
    VJ_TEST_REQUIRE(listeners[0].callable.tag == VJ_VALUE_FUNCTION_ID);
    VJ_TEST_REQUIRE(listeners[0].callable.auxiliary == fixture.heap->arena_id());
    VJ_TEST_REQUIRE(listeners[0].callable.payload == 0);
    VJ_TEST_REQUIRE(listeners[0].signature == fixture.listener_word);
    VJ_TEST_REQUIRE(output->borrow([](std::span<const std::uint64_t> words, std::string&) {
        return words.size() == 1 && words[0] == 1;
    }, fixture.error));
    std::cout << "process uncaughtException registration retains top-level function ID 0\n";
}
