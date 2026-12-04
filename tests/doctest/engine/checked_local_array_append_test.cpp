#include "vj/checked_local_array_append.hpp"
#include "doctest/doctest.h"
#include "isolated_doctest.hpp"

using namespace vj::engine::cpp;

namespace {

CheckedFunctionTables body_with_append() {
    CheckedFunctionTables body;
    body.descriptor.value_count = 7;
    body.descriptor.local_count = 2;
    body.instructions = {
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=0,.immediate=1},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.left=0,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2},
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=3,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=4,.immediate=6,.call_argument_count=2},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.left=4,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=5,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=6,.immediate=5,
            .first_call_argument=2,.call_argument_count=1},
    };
    body.call_arguments = {{3},{2},{5}};
    body.blocks = {
        {.id=0,.instruction_count=3,.terminator={.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1}},
        {.id=1,.first_instruction=3,.instruction_count=4,.terminator={
            .kind=VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH,.value=1,.first_block=1,.second_block=2}},
        {.id=2,.first_instruction=7,.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=6}},
    };
    return body;
}

constexpr std::uint8_t unshared[]{0,0};

} // namespace

TEST_CASE("fresh_loop_local") {
    const auto sites = prove_checked_local_array_appends(body_with_append(), unshared, {});
    REQUIRE(sites.size() == 1);
    CHECK(sites[0].instruction == 5);
    CHECK(sites[0].local == 0);
}

TEST_CASE("terminal_local_publication") {
    auto body = body_with_append();
    body.blocks.back().instruction_count = 1;
    body.blocks.back().terminator.value = 5;
    body.instructions.pop_back();
    body.call_arguments.pop_back();
    CHECK(prove_checked_local_array_appends(body, unshared, {}).size() == 1);
}

TEST_CASE("copied_prefix_before_append") {
    auto body = body_with_append();
    body.blocks[1].terminator.second_block = 2;
    body.blocks[2].terminator = {.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1};
    body.instructions.back() = {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.left=5,.local_slot=1};
    body.call_arguments.pop_back();
    CHECK(prove_checked_local_array_appends(body, unshared, {}).empty());
}

TEST_CASE("escaping_receiver_before_append") {
    auto body = body_with_append();
    body.blocks[2].terminator = {.kind=VJ_CPP_TERMINATOR_BRANCH,.first_block=1};
    body.instructions.back() = {.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.left=5};
    body.call_arguments.pop_back();
    CHECK(prove_checked_local_array_appends(body, unshared, {}).empty());
}

TEST_CASE("delayed_length_observes_pre_append_array") {
    auto body = body_with_append();
    body.instructions.erase(body.instructions.begin() + 7);
    body.instructions.insert(body.instructions.begin() + 4,
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=5,.local_slot=0});
    body.blocks[1].instruction_count = 6;
    body.blocks[2].first_instruction = 9;
    body.blocks[2].instruction_count = 0;
    CHECK(prove_checked_local_array_appends(body, unshared, {}).empty());
}

TEST_CASE("captured_receiver") {
    auto body = body_with_append();
    body.instructions[3] = {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=2,.reserved2=1};
    const VjCppScalarCfgCapture captures[]{{.source_local_slot=0}};
    CHECK(prove_checked_local_array_appends(body, unshared, captures).empty());
}

TEST_CASE("entry_reentry") {
    auto body = body_with_append();
    body.blocks[1].terminator.first_block = 0;
    CHECK(prove_checked_local_array_appends(body, unshared, {}).empty());
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "checked local array append");
}
