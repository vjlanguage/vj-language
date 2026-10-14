#!/usr/bin/env python3
"""Wave 4kg: additional C++ fixups for concurrency subsystem .cpp files."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
RT = ROOT / "src" / "runtime"


def fix_void_ptr_ctx_assignments(text: str) -> str:
    def repl(m: re.Match[str]) -> str:
        typ = m.group(2).strip()
        name = m.group(3)
        src = m.group(4)
        return f"{m.group(1)}{typ}* {name} = static_cast<{typ}*>({src});"

    return re.sub(
        r"^(\s*)([\w][\w\s\*]*?)\* (\w+) = (ctx|arg|user_data|c);$",
        repl,
        text,
        flags=re.MULTILINE,
    )


def fix_void_data_assignments(text: str) -> str:
    replacements = [
        (r"char\* arr = data;", "char* arr = static_cast<char*>(data);"),
        (r"const char\* l = left;", "const char* l = static_cast<const char*>(left);"),
        (r"const char\* r = right;", "const char* r = static_cast<const char*>(right);"),
        (r"char\* d = dest;", "char* d = static_cast<char*>(dest);"),
        (r"char\* src = arr->data;", "char* src = static_cast<char*>(arr->data);"),
        (r"char\* dst = temp;", "char* dst = static_cast<char*>(temp);"),
    ]
    for old, new in replacements:
        text = text.replace(old, new)
    return text


def fix_lockfree_ptr_loads(text: str) -> str:
    patterns = [
        (r"old_head = vj_atomic_ptr_load", "old_head = static_cast<VjLFStackNode*>(vj_atomic_ptr_load"),
        (
            r"VjConcurrentMapEntry\* (\w+) = vj_atomic_ptr_load",
            r"VjConcurrentMapEntry* \1 = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load",
        ),
        (r"entry = vj_atomic_ptr_load", "entry = static_cast<VjConcurrentMapEntry*>(vj_atomic_ptr_load"),
    ]
    for pat, repl in patterns:
        text = re.sub(pat, repl, text)
    return text


def fix_volatile_loops(text: str) -> str:
    return text.replace("for (volatile int i = 0;", "for (int i = 0;")


def fix_parallel_default_config(text: str) -> str:
    old = """VjParallelConfig vj_parallel_default_config(void) {
    return (VjParallelConfig){
        .num_threads = 0,  // Auto-detect
        .min_chunk_size = 64,
        .max_chunk_size = 4096,
        .work_stealing = true,
        .use_affinity = false
    };
}"""
    new = """VjParallelConfig vj_parallel_default_config(void) {
    VjParallelConfig config{};
    config.num_threads = 0;  // Auto-detect
    config.min_chunk_size = 64;
    config.max_chunk_size = 4096;
    config.work_stealing = true;
    config.use_affinity = false;
    return config;
}"""
    return text.replace(old, new)


def fix_parallel_ranges(text: str) -> str:
    text = text.replace(
        "return (VjParallelRange){ .start = start, .end = end, .step = 1 };",
        "VjParallelRange range{}; range.start = start; range.end = end; range.step = 1; return range;",
    )
    text = text.replace(
        "return (VjParallelRange){ .start = start, .end = end, .step = step };",
        "VjParallelRange range{}; range.start = start; range.end = end; range.step = step; return range;",
    )
    return text


def fix_parallel_stats(text: str) -> str:
    old = """    return (VjParallelStats){
        .total_operations = 0,
        .total_elements_processed = 0,
        .total_time_ns = 0,
        .max_parallelism = 0,
        .speedup_factor = 1.0
    };"""
    new = """    VjParallelStats stats{};
    stats.total_operations = 0;
    stats.total_elements_processed = 0;
    stats.total_time_ns = 0;
    stats.max_parallelism = 0;
    stats.speedup_factor = 1.0;
    return stats;"""
    return text.replace(old, new)


def fix_atomic_struct_inits(text: str) -> str:
    """Fix struct inits that omit atomic fields initialized separately."""
    fixes = [
        (
            """    IsSortedContext isc = {
        .arr = arr,
        .compare = compare,
        .user_data = user_data
    };
    vj_atomic_bool_init(&isc.sorted, true);""",
            """    IsSortedContext isc{};
    isc.arr = arr;
    isc.compare = compare;
    isc.user_data = user_data;
    vj_atomic_bool_init(&isc.sorted, true);""",
        ),
        (
            """    FindContext fc = {
        .arr = arr,
        .predicate = predicate,
        .user_data = user_data
    };
    vj_atomic_size_init(&fc.found_index, SIZE_MAX);""",
            """    FindContext fc{};
    fc.arr = arr;
    fc.predicate = predicate;
    fc.user_data = user_data;
    vj_atomic_size_init(&fc.found_index, SIZE_MAX);""",
        ),
        (
            """    AllContext ac = {
        .arr = arr,
        .predicate = predicate,
        .user_data = user_data
    };
    vj_atomic_bool_init(&ac.all_match, true);""",
            """    AllContext ac{};
    ac.arr = arr;
    ac.predicate = predicate;
    ac.user_data = user_data;
    vj_atomic_bool_init(&ac.all_match, true);""",
        ),
        (
            """    IotaContext ic = {
        .data = arr->data,
        .start = start
    };""",
            """    IotaContext ic{};
    ic.data = static_cast<int64_t*>(arr->data);
    ic.start = start;""",
        ),
    ]
    for old, new in fixes:
        text = text.replace(old, new)
    return text


def fix_filter_context_init(text: str) -> str:
    old = """    FilterContext fc = {
        .input = input,
        .predicate = predicate,
        .user_data = user_data,
        .flags = flags
    };
    vj_atomic_size_init(&fc.count, 0);"""
    new = """    FilterContext fc{};
    fc.input = input;
    fc.predicate = predicate;
    fc.user_data = user_data;
    fc.flags = flags;
    vj_atomic_size_init(&fc.count, 0);"""
    return text.replace(old, new)


def fix_async_executor_config(text: str) -> str:
    old = """VjExecutorConfig vj_executor_default_config(void) {
    return (VjExecutorConfig){
        .type = VJ_EXECUTOR_SINGLE_THREADED,
        .num_threads = 1,
        .task_queue_size = 1024,
        .enable_steal = false
    };
}"""
    new = """VjExecutorConfig vj_executor_default_config(void) {
    VjExecutorConfig config{};
    config.type = VJ_EXECUTOR_SINGLE_THREADED;
    config.num_threads = 1;
    config.task_queue_size = 1024;
    config.enable_steal = false;
    return config;
}"""
    return text.replace(old, new)


def fix_async_unused_result(text: str) -> str:
    old = "static void all_callback(void* result, void* error, void* user_data) {\n    AllState* state = user_data;"
    new = "static void all_callback(void* result, void* error, void* user_data) {\n    (void)result;\n    AllState* state = static_cast<AllState*>(user_data);"
    return text.replace(old, new)


def fix_atomics_malloc(text: str) -> str:
    return text.replace(
        "hp = malloc(sizeof(VjHazardPointer));",
        "hp = static_cast<VjHazardPointer*>(malloc(sizeof(VjHazardPointer)));",
    )


def fix_concurrency_calloc(text: str) -> str:
    return re.sub(
        r"task->context\.stack_base = calloc\(1, stack_size\);",
        "task->context.stack_base = static_cast<uint8_t*>(calloc(1, stack_size));",
        text,
    )


def main() -> None:
    atomics = (RT / "atomics.cpp").read_text()
    atomics = fix_volatile_loops(atomics)
    atomics = fix_atomics_malloc(atomics)
    (RT / "atomics.cpp").write_text(atomics)
    print("  fixed atomics.cpp")

    lockfree = (RT / "lockfree.cpp").read_text()
    lockfree = fix_lockfree_ptr_loads(lockfree)
    (RT / "lockfree.cpp").write_text(lockfree)
    print("  fixed lockfree.cpp")

    async_src = (RT / "async.cpp").read_text()
    async_src = fix_volatile_loops(async_src)
    async_src = fix_void_ptr_ctx_assignments(async_src)
    async_src = fix_async_executor_config(async_src)
    async_src = fix_async_unused_result(async_src)
    async_src = async_src.replace(
        "RaceState* state = user_data;",
        "RaceState* state = static_cast<RaceState*>(user_data);",
    )
    async_src = async_src.replace(
        "ThenState* state = user_data;",
        "ThenState* state = static_cast<ThenState*>(user_data);",
    )
    async_src = async_src.replace(
        "CatchState* state = user_data;",
        "CatchState* state = static_cast<CatchState*>(user_data);",
    )
    (RT / "async.cpp").write_text(async_src)
    print("  fixed async.cpp")

    parallel = (RT / "parallel.cpp").read_text()
    parallel = fix_void_ptr_ctx_assignments(parallel)
    parallel = fix_void_data_assignments(parallel)
    parallel = fix_parallel_default_config(parallel)
    parallel = fix_parallel_ranges(parallel)
    parallel = fix_parallel_stats(parallel)
    parallel = fix_atomic_struct_inits(parallel)
    parallel = fix_filter_context_init(parallel)
    (RT / "parallel.cpp").write_text(parallel)
    print("  fixed parallel.cpp")

    concurrency = (RT / "concurrency.cpp").read_text()
    concurrency = fix_concurrency_calloc(concurrency)
    (RT / "concurrency.cpp").write_text(concurrency)
    print("  fixed concurrency.cpp")


if __name__ == "__main__":
    main()
