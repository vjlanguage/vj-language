#include "vj/workflow.hpp"

#include <cassert>
#include <cstdint>
#include <cstddef>

namespace {

VjWorkflowOperationSpec operation(VjWorkflowOperationId id,
                                  VjWorkflowOperationKind kind,
                                  const char* binding = nullptr,
                                  uint64_t numeric_value = 0) {
    size_t length = 0;
    if (binding != nullptr) {
        while (binding[length] != '\0') {
            ++length;
        }
    }
    return VjWorkflowOperationSpec{id, kind, VjWorkflowSourceLocation{1, 1, 1, 1},
                                   binding, length, numeric_value};
}

void add_block(VjWorkflowIr* workflow, VjWorkflowBlockId id) {
    assert(vj_workflow_ir_add_block(workflow, id) == VJ_WORKFLOW_IR_OK);
}

void add_operation(VjWorkflowIr* workflow, const VjWorkflowOperationSpec& spec) {
    assert(vj_workflow_ir_add_operation(workflow, &spec) == VJ_WORKFLOW_IR_OK);
}

} // namespace

void run_ir_shape_tests() {
    assert(vj_workflow_ir_abi_version() == VJ_WORKFLOW_IR_ABI_VERSION);
    assert(vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION - 1) == nullptr);

    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 5; ++id) {
        add_block(workflow, id);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);

    const VjWorkflowOperationSpec prepare = operation(101, VJ_WORKFLOW_OPERATION_TASK, "prepare");
    const VjWorkflowOperationSpec condition = operation(102, VJ_WORKFLOW_OPERATION_IF, "approved");
    const VjWorkflowOperationSpec accepted = operation(103, VJ_WORKFLOW_OPERATION_TASK, "accepted");
    const VjWorkflowOperationSpec rejected = operation(104, VJ_WORKFLOW_OPERATION_TASK, "rejected");
    const VjWorkflowOperationSpec parallel = operation(105, VJ_WORKFLOW_OPERATION_PARALLEL);
    const VjWorkflowOperationSpec first_branch = operation(106, VJ_WORKFLOW_OPERATION_TASK, "notifyA");
    const VjWorkflowOperationSpec second_branch = operation(107, VJ_WORKFLOW_OPERATION_TASK, "notifyB");
    add_operation(workflow, prepare);
    add_operation(workflow, condition);
    add_operation(workflow, accepted);
    add_operation(workflow, rejected);
    add_operation(workflow, parallel);
    add_operation(workflow, first_branch);
    add_operation(workflow, second_branch);
    assert(vj_workflow_ir_append_operation(workflow, 1, 101) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 102) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 1, 105) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 103) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 104) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, 106) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 5, 107) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 102, VJ_WORKFLOW_CHILD_THEN, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 102, VJ_WORKFLOW_CHILD_ELSE, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 105, VJ_WORKFLOW_CHILD_BRANCH, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 105, VJ_WORKFLOW_CHILD_BRANCH, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(workflow);

    VjWorkflowIr* missing_else = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(missing_else, 1);
    add_block(missing_else, 2);
    assert(vj_workflow_ir_set_root_block(missing_else, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec invalid_if = operation(201, VJ_WORKFLOW_OPERATION_IF, "flag");
    const VjWorkflowOperationSpec child_task = operation(202, VJ_WORKFLOW_OPERATION_TASK, "work");
    add_operation(missing_else, invalid_if);
    add_operation(missing_else, child_task);
    assert(vj_workflow_ir_append_operation(missing_else, 1, 201) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(missing_else, 2, 202) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(missing_else, 201, VJ_WORKFLOW_CHILD_THEN, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(missing_else).error == VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE);
    vj_workflow_ir_destroy(missing_else);

    VjWorkflowIr* duplicate_owner = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(duplicate_owner, 1);
    add_block(duplicate_owner, 2);
    const VjWorkflowOperationSpec task = operation(301, VJ_WORKFLOW_OPERATION_TASK, "once");
    add_operation(duplicate_owner, task);
    assert(vj_workflow_ir_append_operation(duplicate_owner, 1, 301) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(duplicate_owner, 2, 301) ==
           VJ_WORKFLOW_IR_OPERATION_ALREADY_OWNED);
    vj_workflow_ir_destroy(duplicate_owner);

}

void run_control_operation_tests() {
    VjWorkflowIr* controls = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    for (VjWorkflowBlockId id = 1; id <= 8; ++id) {
        add_block(controls, id);
    }
    assert(vj_workflow_ir_set_root_block(controls, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec for_each = operation(401, VJ_WORKFLOW_OPERATION_FOR_EACH, "items", 4);
    const VjWorkflowOperationSpec timeout = operation(402, VJ_WORKFLOW_OPERATION_TIMEOUT, nullptr, 1000);
    const VjWorkflowOperationSpec retry = operation(403, VJ_WORKFLOW_OPERATION_RETRY, nullptr, 3);
    const VjWorkflowOperationSpec try_operation = operation(404, VJ_WORKFLOW_OPERATION_TRY);
    const VjWorkflowOperationSpec wait = operation(405, VJ_WORKFLOW_OPERATION_WAIT, "approval");
    const VjWorkflowOperationSpec event = operation(406, VJ_WORKFLOW_OPERATION_AWAIT_EVENT, "shipment.received");
    const VjWorkflowOperationSpec cancel = operation(407, VJ_WORKFLOW_OPERATION_CANCEL, "childScope");
    const VjWorkflowOperationSpec body_task = operation(409, VJ_WORKFLOW_OPERATION_TASK, "body");
    const VjWorkflowOperationSpec timeout_task = operation(410, VJ_WORKFLOW_OPERATION_TASK, "onTimeout");
    const VjWorkflowOperationSpec retry_task = operation(411, VJ_WORKFLOW_OPERATION_TASK, "retryBody");
    const VjWorkflowOperationSpec try_task = operation(412, VJ_WORKFLOW_OPERATION_TASK, "tryBody");
    const VjWorkflowOperationSpec catch_task = operation(413, VJ_WORKFLOW_OPERATION_TASK, "recover");
    const VjWorkflowOperationSpec finally_task = operation(414, VJ_WORKFLOW_OPERATION_TASK, "cleanup");
    add_operation(controls, for_each);
    add_operation(controls, timeout);
    add_operation(controls, retry);
    add_operation(controls, try_operation);
    add_operation(controls, wait);
    add_operation(controls, event);
    add_operation(controls, cancel);
    add_operation(controls, body_task);
    add_operation(controls, timeout_task);
    add_operation(controls, retry_task);
    add_operation(controls, try_task);
    add_operation(controls, catch_task);
    add_operation(controls, finally_task);
    for (VjWorkflowOperationId id = 401; id <= 408; ++id) {
        assert(vj_workflow_ir_append_operation(controls, 1, id) == VJ_WORKFLOW_IR_OK);
    }
    assert(vj_workflow_ir_append_operation(controls, 2, 409) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(controls, 3, 410) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(controls, 4, 411) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(controls, 5, 412) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(controls, 6, 413) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(controls, 7, 414) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(controls, 401, VJ_WORKFLOW_CHILD_BODY, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(controls, 402, VJ_WORKFLOW_CHILD_BODY, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(controls, 402, VJ_WORKFLOW_CHILD_TIMEOUT, 4) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(controls, 403, VJ_WORKFLOW_CHILD_BODY, 5) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(controls, 404, VJ_WORKFLOW_CHILD_BODY, 6) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(controls, 404, VJ_WORKFLOW_CHILD_CATCH, 7) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(controls, 404, VJ_WORKFLOW_CHILD_FINALLY, 8) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(controls).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(controls);
}

void run_choose_operation_tests() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 4; ++id) {
        add_block(workflow, id);
    }
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowOperationSpec choose = operation(501, VJ_WORKFLOW_OPERATION_CHOOSE);
    const VjWorkflowOperationSpec paid = operation(502, VJ_WORKFLOW_OPERATION_TASK, "ship");
    const VjWorkflowOperationSpec canceled = operation(503, VJ_WORKFLOW_OPERATION_TASK, "cancel");
    const VjWorkflowOperationSpec fallback = operation(504, VJ_WORKFLOW_OPERATION_TASK, "requestPayment");
    add_operation(workflow, choose);
    add_operation(workflow, paid);
    add_operation(workflow, canceled);
    add_operation(workflow, fallback);
    assert(vj_workflow_ir_append_operation(workflow, 1, 501) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 502) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 503) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 4, 504) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm paid_arm{0, false, "order.isPaid", 12, 2};
    const VjWorkflowChoiceArm canceled_arm{1, false, "order.isCanceled", 16, 3};
    const VjWorkflowChoiceArm fallback_arm{2, true, nullptr, 0, 4};
    assert(vj_workflow_ir_add_choice_arm(workflow, 501, &paid_arm) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, 501, &canceled_arm) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(workflow, 501, &fallback_arm) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_choice_arm_count(workflow, 501) == 3);
    VjWorkflowChoiceArm observed{};
    assert(vj_workflow_ir_choice_arm_at(workflow, 501, 1, &observed) == VJ_WORKFLOW_IR_OK);
    assert(!observed.is_else && observed.binding_length == 16 && observed.block_id == 3);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(workflow);

    VjWorkflowIr* invalid = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(invalid, 1);
    add_block(invalid, 2);
    add_block(invalid, 3);
    assert(vj_workflow_ir_set_root_block(invalid, 1) == VJ_WORKFLOW_IR_OK);
    add_operation(invalid, operation(601, VJ_WORKFLOW_OPERATION_CHOOSE));
    add_operation(invalid, operation(602, VJ_WORKFLOW_OPERATION_TASK, "fallback"));
    add_operation(invalid, operation(603, VJ_WORKFLOW_OPERATION_TASK, "late"));
    assert(vj_workflow_ir_append_operation(invalid, 1, 601) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(invalid, 2, 602) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(invalid, 3, 603) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowChoiceArm early_else{0, true, nullptr, 0, 2};
    const VjWorkflowChoiceArm late_when{1, false, "late", 4, 3};
    assert(vj_workflow_ir_add_choice_arm(invalid, 601, &early_else) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_choice_arm(invalid, 601, &late_when) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(invalid).error == VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE);
    vj_workflow_ir_destroy(invalid);
}

void run_race_operation_tests() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    for (VjWorkflowBlockId id = 1; id <= 3; ++id) add_block(workflow, id);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);
    add_operation(workflow, operation(701, VJ_WORKFLOW_OPERATION_RACE, nullptr,
                                      VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS));
    add_operation(workflow, operation(702, VJ_WORKFLOW_OPERATION_TASK, "primary"));
    add_operation(workflow, operation(703, VJ_WORKFLOW_OPERATION_TASK, "replica"));
    assert(vj_workflow_ir_append_operation(workflow, 1, 701) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 2, 702) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(workflow, 3, 703) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 701, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(workflow, 701, VJ_WORKFLOW_CHILD_BRANCH, 3) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(workflow);

    VjWorkflowIr* invalid = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(invalid, 1);
    add_block(invalid, 2);
    assert(vj_workflow_ir_set_root_block(invalid, 1) == VJ_WORKFLOW_IR_OK);
    add_operation(invalid, operation(711, VJ_WORKFLOW_OPERATION_RACE,
                                     nullptr, VJ_WORKFLOW_RACE_MODE_NONE));
    add_operation(invalid, operation(712, VJ_WORKFLOW_OPERATION_TASK, "only"));
    assert(vj_workflow_ir_append_operation(invalid, 1, 711) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(invalid, 2, 712) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_child_block(invalid, 711, VJ_WORKFLOW_CHILD_BRANCH, 2) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(invalid).error == VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE);
    vj_workflow_ir_destroy(invalid);
}

void run_schema_tests() {
    VjWorkflowIr* workflow = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    assert(workflow != nullptr);
    add_block(workflow, 1);
    assert(vj_workflow_ir_set_root_block(workflow, 1) == VJ_WORKFLOW_IR_OK);

    const VjWorkflowSchemaFieldSpec address_fields[] = {
        {"city", 4, "string", 6},
    };
    const VjWorkflowSchemaSpec address{"Address", 7, address_fields, 1};
    assert(vj_workflow_ir_add_schema(workflow, &address) == VJ_WORKFLOW_IR_OK);

    const VjWorkflowSchemaFieldSpec customer_fields[] = {
        {"id", 2, "int", 3},
        {"active", 6, "bool", 4},
        {"address", 7, "Address", 7},
        {"tags", 4, "[string]", 8},
    };
    const VjWorkflowSchemaSpec customer{"Customer", 8, customer_fields, 4};
    assert(vj_workflow_ir_add_schema(workflow, &customer) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_schema_count(workflow) == 2);
    assert(vj_workflow_ir_add_schema(workflow, &customer) ==
           VJ_WORKFLOW_IR_INVALID_ARGUMENT);

    VjWorkflowSchemaSpec observed{};
    assert(vj_workflow_ir_schema_at(workflow, 0, &observed) == VJ_WORKFLOW_IR_OK);
    assert(observed.name_length == 7 && observed.field_count == 1);
    assert(vj_workflow_ir_find_schema(workflow, "Customer", 8, &observed) ==
           VJ_WORKFLOW_IR_OK);
    assert(observed.field_count == 4 && observed.fields[2].type_name_length == 7);
    assert(vj_workflow_ir_validate(workflow).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(workflow);

    VjWorkflowIr* unknown = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(unknown, 1);
    assert(vj_workflow_ir_set_root_block(unknown, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowSchemaFieldSpec unknown_fields[] = {
        {"value", 5, "Missing", 7},
    };
    const VjWorkflowSchemaSpec unknown_schema{"Envelope", 8, unknown_fields, 1};
    assert(vj_workflow_ir_add_schema(unknown, &unknown_schema) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(unknown).error == VJ_WORKFLOW_IR_INVALID_ARGUMENT);
    vj_workflow_ir_destroy(unknown);

    VjWorkflowIr* cyclic = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(cyclic, 1);
    assert(vj_workflow_ir_set_root_block(cyclic, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowSchemaFieldSpec cyclic_fields[] = {
        {"next", 4, "Node", 4},
    };
    const VjWorkflowSchemaSpec cyclic_schema{"Node", 4, cyclic_fields, 1};
    assert(vj_workflow_ir_add_schema(cyclic, &cyclic_schema) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(cyclic).error == VJ_WORKFLOW_IR_INVALID_ARGUMENT);
    vj_workflow_ir_destroy(cyclic);

    VjWorkflowIr* recursive = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(recursive, 1);
    assert(vj_workflow_ir_set_root_block(recursive, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowSchemaFieldSpec recursive_fields[] = {
        {"value", 5, "int", 3},
        {"children", 8, "[Tree]", 6},
    };
    const VjWorkflowSchemaSpec recursive_schema{"Tree", 4, recursive_fields, 2};
    assert(vj_workflow_ir_add_schema(recursive, &recursive_schema) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(recursive).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(recursive);

    VjWorkflowIr* mutually_recursive =
        vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(mutually_recursive, 1);
    assert(vj_workflow_ir_set_root_block(mutually_recursive, 1) == VJ_WORKFLOW_IR_OK);
    const VjWorkflowSchemaFieldSpec branch_fields[] = {
        {"leaves", 6, "[Leaf]", 6},
    };
    const VjWorkflowSchemaSpec branch_schema{"Branch", 6, branch_fields, 1};
    const VjWorkflowSchemaFieldSpec leaf_fields[] = {
        {"branch", 6, "Branch", 6},
    };
    const VjWorkflowSchemaSpec leaf_schema{"Leaf", 4, leaf_fields, 1};
    assert(vj_workflow_ir_add_schema(mutually_recursive, &branch_schema) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_add_schema(mutually_recursive, &leaf_schema) ==
           VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(mutually_recursive).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(mutually_recursive);
}

void run_evaluator_tests() {
    const VjWorkflowArgumentSpec literal{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
    const VjWorkflowArgumentSpec result_reference{
        VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT, 801};

    VjWorkflowIr* valid = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(valid, 1);
    assert(vj_workflow_ir_set_root_block(valid, 1) == VJ_WORKFLOW_IR_OK);
    VjWorkflowOperationSpec evaluator = operation(
        801, VJ_WORKFLOW_OPERATION_EVALUATE, "increment");
    evaluator.arguments = &literal;
    evaluator.argument_count = 1;
    VjWorkflowOperationSpec consumer = operation(
        802, VJ_WORKFLOW_OPERATION_TASK, "consume");
    consumer.arguments = &result_reference;
    consumer.argument_count = 1;
    add_operation(valid, evaluator);
    add_operation(valid, consumer);
    assert(vj_workflow_ir_append_operation(valid, 1, 801) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(valid, 1, 802) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(valid).error == VJ_WORKFLOW_IR_OK);
    vj_workflow_ir_destroy(valid);

    VjWorkflowIr* forward = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(forward, 1);
    assert(vj_workflow_ir_set_root_block(forward, 1) == VJ_WORKFLOW_IR_OK);
    add_operation(forward, evaluator);
    add_operation(forward, consumer);
    assert(vj_workflow_ir_append_operation(forward, 1, 802) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(forward, 1, 801) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(forward).error == VJ_WORKFLOW_IR_INVALID_ARGUMENT);
    vj_workflow_ir_destroy(forward);

    VjWorkflowIr* cross_block = vj_workflow_ir_create(VJ_WORKFLOW_IR_ABI_VERSION);
    add_block(cross_block, 1);
    add_block(cross_block, 2);
    assert(vj_workflow_ir_set_root_block(cross_block, 1) == VJ_WORKFLOW_IR_OK);
    add_operation(cross_block, evaluator);
    add_operation(cross_block, consumer);
    assert(vj_workflow_ir_append_operation(cross_block, 1, 801) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_append_operation(cross_block, 2, 802) == VJ_WORKFLOW_IR_OK);
    assert(vj_workflow_ir_validate(cross_block).error ==
           VJ_WORKFLOW_IR_INVALID_ARGUMENT);
    vj_workflow_ir_destroy(cross_block);
}

int main() {
    run_ir_shape_tests();
    run_control_operation_tests();
    run_choose_operation_tests();
    run_race_operation_tests();
    run_schema_tests();
    run_evaluator_tests();
    return 0;
}
