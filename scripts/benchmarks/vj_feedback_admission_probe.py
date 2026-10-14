import json
import lldb


def member(value, name):
    return value.GetChildMemberWithName(name)


def number(value, name):
    return member(value, name).GetValueAsUnsigned()


def on_rejection(frame, bp_loc, internal_dict):
    function = frame.FindVariable("function")
    process = frame.GetThread().GetProcess()
    name_value = member(member(function, "name"), "chars")
    error = lldb.SBError()
    name = process.ReadCStringFromMemory(name_value.GetLoadAddress(), 2048, error)
    profile_type = process.GetTarget().FindFirstType("VjRuntimeFunctionFeedback")
    profile = member(function, "runtime_profile").Cast(profile_type.GetPointerType()).Dereference()
    operations = member(profile, "operations")
    rejected = []
    for index in range(operations.GetNumChildren()):
        operation = operations.GetChildAtIndex(index)
        failures = []
        observations = number(operation, "observation_count")
        misses = number(operation, "miss_count")
        if observations and misses * 100 > observations * 20:
            failures.append({"role": "miss_ratio", "observations": observations, "misses": misses})
        roles = [(role, member(operation, role)) for role in ("lhs_types", "rhs_types", "result_types")]
        arguments = member(operation, "argument_types")
        roles += [("argument_" + str(i), arguments.GetChildAtIndex(i)) for i in range(number(operation, "argument_type_count"))]
        for role, feedback in roles:
            count = number(feedback, "observation_count")
            types = member(feedback, "types")
            entries = [{"type": number(types.GetChildAtIndex(i), "type"), "count": number(types.GetChildAtIndex(i), "count")} for i in range(number(feedback, "type_count"))]
            dominant = max([entry["count"] for entry in entries] or [0])
            if number(feedback, "state") == 3 or (count and dominant * 100 < count * 80):
                failures.append({"role": role, "state": number(feedback, "state"), "observations": count, "entries": entries})
        for role in ("receiver_shapes", "post_store_shapes", "call_targets"):
            feedback = member(operation, role)
            if number(feedback, "state") == 3:
                failures.append({"role": role, "state": 3, "observations": number(feedback, "observation_count"), "details": str(feedback)})
        if failures:
            rejected.append({"offset": number(operation, "bytecode_offset"), "site_kind": number(operation, "site_kind"), "failures": failures})
    print("ADMISSION_PROBE " + json.dumps({"function": name, "pid": process.GetProcessID(), "operation_count": operations.GetNumChildren(), "rejected": rejected}), flush=True)
    return False
