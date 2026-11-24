#include "direct_code_memory.hpp"
#include "isolated_doctest.hpp"
#include <asmjit/a64.h>
#include <asmjit/x86.h>
#include <atomic>
#include "doctest/doctest.h"
#include <cstdio>
#include <limits>
#include <thread>
#include <unwind.h>
#if defined(__APPLE__) || defined(__linux__)
#include <sys/wait.h>
#include <unistd.h>
#include <csignal>
#endif
#if defined(__APPLE__)
#include <pthread.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif

using namespace vj::engine::cpp;
using GeneratedEntry = std::uint64_t (*)();
using asmjit::Error;

namespace {
struct Trace {
    std::uintptr_t begin = 0;
    std::uintptr_t end = 0;
    bool generated_frame_seen = false;
    unsigned frames = 0;
    bool outer_frame_seen = false;
};
Trace trace;
__attribute__((noinline)) std::uint64_t call_generated(GeneratedEntry fn) {
    auto result = fn();
    asm volatile("" : "+r"(result) : : "memory");
    return result;
}
_Unwind_Reason_Code collect_frame(_Unwind_Context* context, void* opaque) {
    auto& state = *static_cast<Trace*>(opaque);
    const auto pc = _Unwind_GetIP(context);
    state.generated_frame_seen |= pc >= state.begin && pc < state.end;
    if (state.generated_frame_seen)
        state.outer_frame_seen |= _Unwind_GetRegionStart(context) == reinterpret_cast<std::uintptr_t>(&call_generated);
    ++state.frames;
    return _URC_NO_REASON;
}
__attribute__((noinline)) std::uint64_t callback() {
    trace.generated_frame_seen = false;
    trace.frames = 0;
    trace.outer_frame_seen = false;
    (void)_Unwind_Backtrace(collect_frame, &trace);
    return 73;
}
void check(Error status) { REQUIRE_UNARY(status == Error::kOk); }

struct MappingBudgetProbe {
    std::size_t requests = 0;
    std::size_t rejected_bytes = 0;
    std::size_t releases = 0;
    bool reject_reservation = true;
    static bool reject(void* context, std::size_t bytes) noexcept {
        auto& probe = *static_cast<MappingBudgetProbe*>(context);
        ++probe.requests;
        probe.rejected_bytes = bytes;
        return !probe.reject_reservation;
    }
    static void release(void* context, std::size_t) noexcept {
        ++static_cast<MappingBudgetProbe*>(context)->releases;
    }
};

struct AuxiliaryBudgetProbe {
    std::size_t requests = 0;
    std::size_t releases = 0;
    std::size_t charged_bytes = 0;
    std::size_t reject_request = 0;
    static bool reserve(void* context, std::size_t bytes) noexcept {
        auto& probe = *static_cast<AuxiliaryBudgetProbe*>(context);
        ++probe.requests;
        if (probe.requests == probe.reject_request) return false;
        probe.charged_bytes += bytes;
        return true;
    }
    static void release(void* context, std::size_t bytes) noexcept {
        auto& probe = *static_cast<AuxiliaryBudgetProbe*>(context);
        REQUIRE_UNARY(bytes <= probe.charged_bytes);
        probe.charged_bytes -= bytes;
        ++probe.releases;
    }
};

void allocator_rejects_mapping_before_os_allocation() {
    MappingBudgetProbe probe;
    asmjit::JitAllocator::CreateParams params{};
    params.options = asmjit::JitAllocatorOptions::kImmediateRelease;
    params.mapping_context = &probe;
    params.reserve_mapping = &MappingBudgetProbe::reject;
    params.release_mapping = &MappingBudgetProbe::release;
    asmjit::JitAllocator allocator(&params);
    asmjit::JitAllocator::Span span;
    const auto status = allocator.alloc(asmjit::Out<asmjit::JitAllocator::Span>(span), 64);
    REQUIRE_UNARY(status == Error::kOutOfMemory);
    REQUIRE_UNARY(probe.requests == 1 && probe.rejected_bytes > 0 && probe.releases == 0);
    REQUIRE_UNARY(allocator.statistics().reserved_size() == 0);
}

void allocator_bookkeeping_reservations_follow_ownership() {
    AuxiliaryBudgetProbe auxiliary;
    MappingBudgetProbe mapping;
    mapping.reject_reservation = false;
    asmjit::JitAllocator::CreateParams params{};
    params.options = asmjit::JitAllocatorOptions::kImmediateRelease;
    params.mapping_context = &mapping;
    params.reserve_mapping = &MappingBudgetProbe::reject;
    params.release_mapping = &MappingBudgetProbe::release;
    params.auxiliary_context = &auxiliary;
    params.reserve_auxiliary = &AuxiliaryBudgetProbe::reserve;
    params.release_auxiliary = &AuxiliaryBudgetProbe::release;
    {
        asmjit::JitAllocator allocator(&params);
        const auto implementation_bytes = auxiliary.charged_bytes;
        REQUIRE_UNARY(auxiliary.requests == 1 && implementation_bytes > 0);
        asmjit::JitAllocator::Span span;
        REQUIRE_UNARY(allocator.alloc(asmjit::Out<asmjit::JitAllocator::Span>(span), 64) == Error::kOk);
        REQUIRE_UNARY(auxiliary.requests == 2 && auxiliary.charged_bytes > implementation_bytes);
        REQUIRE_UNARY(allocator.release(span.rx()) == Error::kOk);
        REQUIRE_UNARY(auxiliary.charged_bytes == implementation_bytes);
        REQUIRE_UNARY(auxiliary.releases == 1);
    }
    REQUIRE_UNARY(auxiliary.charged_bytes == 0 && auxiliary.releases == 2);
    REQUIRE_UNARY(mapping.requests == 1 && mapping.releases == 1);
}

void allocator_bookkeeping_limit_releases_mapping() {
    AuxiliaryBudgetProbe auxiliary;
    auxiliary.reject_request = 2;
    MappingBudgetProbe mapping;
    mapping.reject_reservation = false;
    asmjit::JitAllocator::CreateParams params{};
    params.options = asmjit::JitAllocatorOptions::kImmediateRelease;
    params.mapping_context = &mapping;
    params.reserve_mapping = &MappingBudgetProbe::reject;
    params.release_mapping = &MappingBudgetProbe::release;
    params.auxiliary_context = &auxiliary;
    params.reserve_auxiliary = &AuxiliaryBudgetProbe::reserve;
    params.release_auxiliary = &AuxiliaryBudgetProbe::release;
    {
        asmjit::JitAllocator allocator(&params);
        const auto implementation_bytes = auxiliary.charged_bytes;
        asmjit::JitAllocator::Span span;
        REQUIRE_UNARY(allocator.alloc(asmjit::Out<asmjit::JitAllocator::Span>(span), 64) == Error::kOutOfMemory);
        REQUIRE_UNARY(auxiliary.requests == 2 && auxiliary.charged_bytes == implementation_bytes);
        REQUIRE_UNARY(mapping.requests == 1 && mapping.releases == 1);
        REQUIRE_UNARY(allocator.statistics().reserved_size() == 0);
    }
    REQUIRE_UNARY(auxiliary.charged_bytes == 0 && auxiliary.releases == 1);
}

DirectFunctionRange emit_leaf(asmjit::CodeHolder& code, std::uint64_t value) {
    const auto begin = code.text_section()->buffer_size();
    if (code.arch() == asmjit::Arch::kAArch64) {
        asmjit::a64::Assembler a(&code);
        check(a.mov(asmjit::a64::x0, value));
        check(a.ret(asmjit::a64::x30));
    } else {
        asmjit::x86::Assembler a(&code);
        check(a.mov(asmjit::x86::rax, value));
        check(a.ret());
    }
    return {begin, code.text_section()->buffer_size() - begin, {}};
}

DirectFunctionRange emit_callback(asmjit::CodeHolder& code) {
    const auto begin = code.text_section()->buffer_size();
    DirectFunctionRange fn{begin, 0, {}};
    auto cfi = [&](std::size_t pc, DirectCfiKind kind, unsigned reg, int offset) {
        fn.cfi.push_back({static_cast<std::uint32_t>(pc - begin), kind, reg, offset});
    };
    if (code.arch() == asmjit::Arch::kAArch64) {
        using namespace asmjit::a64;
        Assembler a(&code);
        check(a.stp(x29, x30, ptr_pre(sp, -16)));
        cfi(a.offset(), DirectCfiKind::DefineCfa, 31, 16);
        cfi(a.offset(), DirectCfiKind::RegisterOffset, 29, -16);
        cfi(a.offset(), DirectCfiKind::RegisterOffset, 30, -8);
        check(a.mov(x29, sp));
        cfi(a.offset(), DirectCfiKind::DefineCfa, 29, 16);
        const auto address = a.new_label();
        check(a.ldr(x16, ptr(address)));
        check(a.blr(x16));
        check(a.ldp(x29, x30, ptr_post(sp, 16)));
        cfi(a.offset(), DirectCfiKind::DefineCfa, 31, 0);
        cfi(a.offset(), DirectCfiKind::RestoreRegister, 29, 0);
        cfi(a.offset(), DirectCfiKind::RestoreRegister, 30, 0);
        check(a.ret(x30));
        fn.size = a.offset() - begin;
        check(a.align(asmjit::AlignMode::kData, 8));
        check(a.bind(address));
        check(a.embed_uint64(reinterpret_cast<std::uintptr_t>(&callback)));
    } else {
        using namespace asmjit::x86;
        Assembler a(&code);
        check(a.push(rbp));
        cfi(a.offset(), DirectCfiKind::DefineCfa, 7, 16);
        cfi(a.offset(), DirectCfiKind::RegisterOffset, 6, -16);
        check(a.mov(rbp, rsp));
        cfi(a.offset(), DirectCfiKind::DefineCfa, 6, 16);
        check(a.mov(rax, reinterpret_cast<std::uintptr_t>(&callback)));
        check(a.call(rax));
        check(a.pop(rbp));
        cfi(a.offset(), DirectCfiKind::DefineCfa, 7, 8);
        cfi(a.offset(), DirectCfiKind::RestoreRegister, 6, 0);
        check(a.ret());
        fn.size = a.offset() - begin;
    }
    return fn;
}

std::unique_ptr<DirectCodeAllocation> leaf(DirectCodeMemory& memory, std::uint64_t value) {
    asmjit::CodeHolder code;
    check(code.init(memory.environment()));
    const auto fn = emit_leaf(code, value);
    std::string error;
    auto allocation = memory.admit(code, std::span(&fn, 1), error);
    if (!allocation) std::fprintf(stderr, "%s\n", error.c_str());
    REQUIRE_UNARY(allocation && error.empty() && allocation->entries().size() == 1);
    return allocation;
}

void allocation_lifetime_and_concurrent_publication() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    REQUIRE_UNARY(memory && error.empty());
    auto first = leaf(*memory, 42);
    auto entry = reinterpret_cast<GeneratedEntry>(first->entries().front());
    REQUIRE_UNARY(entry() == 42);
    std::atomic<bool> started{false}, stop{false};
    std::atomic<unsigned> executions{0};
    std::thread reader([&] {
        started.store(true, std::memory_order_release);
        while (!stop.load(std::memory_order_acquire)) {
            REQUIRE_UNARY(entry() == 42);
            executions.fetch_add(1, std::memory_order_relaxed);
        }
    });
    while (!started.load(std::memory_order_acquire)) std::this_thread::yield();
    for (unsigned i = 0; i < 100; ++i) {
        auto next = leaf(*memory, i);
        REQUIRE_UNARY(reinterpret_cast<GeneratedEntry>(next->entries().front())() == i);
    }
    stop.store(true, std::memory_order_release);
    reader.join();
    REQUIRE_UNARY(executions.load() > 0);
    memory.reset(); // Callable allocation retains the actual runtime owner.
    REQUIRE_UNARY(entry() == 42);
#if defined(__APPLE__)
    mach_vm_address_t address = first->entries().front();
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info{};
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    REQUIRE_UNARY(mach_vm_region(mach_task_self(), &address, &size, VM_REGION_BASIC_INFO_64,
        reinterpret_cast<vm_region_info_t>(&info), &count, &object) == KERN_SUCCESS);
    REQUIRE_UNARY(info.protection & VM_PROT_EXECUTE);
#if defined(__aarch64__) || defined(__arm64__)
    REQUIRE_UNARY(pthread_jit_write_protect_supported_np());
    // Region permissions include write access; the executing thread must still
    // fault on an attempted write without entering the protected write scope.
    const auto child = fork();
    REQUIRE_UNARY(child >= 0);
    if (child == 0) {
        signal(SIGBUS, SIG_DFL);
        signal(SIGSEGV, SIG_DFL);
        *reinterpret_cast<volatile unsigned char*>(first->entries().front()) = 0;
        _exit(1);
    }
    int status = 0;
    REQUIRE_UNARY(waitpid(child, &status, 0) == child);
    REQUIRE_UNARY(WIFSIGNALED(status) && (WTERMSIG(status) == SIGBUS || WTERMSIG(status) == SIGSEGV));
#else
    REQUIRE_UNARY(!(info.protection & VM_PROT_WRITE));
#endif
    if (object != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), object);
#elif defined(__linux__) && defined(__x86_64__)
    auto* maps = std::fopen("/proc/self/maps", "r");
    REQUIRE_UNARY(maps);
    char line[512];
    bool executable_without_write = false;
    while (std::fgets(line, sizeof(line), maps)) {
        unsigned long begin = 0, end = 0;
        char permissions[5]{};
        if (std::sscanf(line, "%lx-%lx %4s", &begin, &end, permissions) == 3 &&
            first->entries().front() >= begin && first->entries().front() < end) {
            executable_without_write = permissions[0] == 'r' && permissions[1] == '-' && permissions[2] == 'x';
            break;
        }
    }
    std::fclose(maps);
    REQUIRE_UNARY(executable_without_write);
    const auto child = fork();
    REQUIRE_UNARY(child >= 0);
    if (child == 0) {
        signal(SIGSEGV, SIG_DFL);
        *reinterpret_cast<volatile unsigned char*>(first->entries().front()) = 0;
        _exit(1);
    }
    int status = 0;
    REQUIRE_UNARY(waitpid(child, &status, 0) == child);
    REQUIRE_UNARY(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV);
#endif
}

void candidate_code_allocation_is_charged_until_release() {
    std::string error;
    constexpr std::size_t candidate_budget = 1024 * 1024;
    auto candidate_memory = std::make_shared<ComponentCandidateMemory>(candidate_budget);
    auto memory = DirectCodeMemory::create(error, candidate_memory);
    REQUIRE_UNARY(memory && error.empty());
    const auto manager_bytes = candidate_memory->reserved_bytes();
    asmjit::CodeHolder code;
    check(code.init(memory->environment()));
    const auto function = emit_leaf(code, 53);
    auto allocation = memory->admit(code, std::span(&function, 1), error);
    REQUIRE_UNARY(allocation && error.empty());
    const auto charged_bytes = candidate_memory->reserved_bytes();
    REQUIRE_UNARY(charged_bytes >= allocation->size());
    REQUIRE_UNARY(candidate_memory->peak_reserved_bytes() >= charged_bytes);
    REQUIRE_UNARY(candidate_memory->peak_reserved_bytes() <= candidate_budget);
    allocation.reset();
    REQUIRE_UNARY(candidate_memory->reserved_bytes() == manager_bytes);
    memory.reset();
    REQUIRE_UNARY(candidate_memory->reserved_bytes() == 0);

#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
    const auto block_granularity = static_cast<std::size_t>(asmjit::VirtMem::info().page_granularity);
    REQUIRE_UNARY(block_granularity > 0 && block_granularity <= std::numeric_limits<std::size_t>::max() / 2);
    const auto first_pool_mapping = block_granularity * 2;
    const auto tight_limit = manager_bytes + sizeof(DirectCodeAllocation) + sizeof(std::uintptr_t) +
        first_pool_mapping - 1;
    auto tight_memory = std::make_shared<ComponentCandidateMemory>(tight_limit);
    memory = DirectCodeMemory::create(error, tight_memory);
    REQUIRE_UNARY(memory && error.empty());
    const auto tight_manager_bytes = tight_memory->reserved_bytes();
    REQUIRE_UNARY(tight_manager_bytes == manager_bytes);
    asmjit::CodeHolder tight_code;
    check(tight_code.init(memory->environment()));
    const auto tight_function = emit_leaf(tight_code, 57);
    bool denied_by_budget = false;
    try {
        (void)memory->admit(tight_code, std::span(&tight_function, 1), error);
    } catch (const std::bad_alloc&) {
        denied_by_budget = true;
    }
    REQUIRE_UNARY(denied_by_budget && error.empty());
    REQUIRE_UNARY(tight_memory->reserved_bytes() == tight_manager_bytes);
    REQUIRE_UNARY(tight_memory->peak_reserved_bytes() ==
        tight_manager_bytes + sizeof(DirectCodeAllocation) + sizeof(std::uintptr_t));
    memory.reset();
    REQUIRE_UNARY(tight_memory->reserved_bytes() == 0);
#endif

    const auto page = static_cast<std::size_t>(asmjit::VirtMem::info().page_size);
    REQUIRE_UNARY(page > 0);
    const auto limit = page * 4;
    auto exhausted_memory = std::make_shared<ComponentCandidateMemory>(limit);
    memory = DirectCodeMemory::create(error, exhausted_memory);
    REQUIRE_UNARY(memory && error.empty());
    const auto exhausted_manager_bytes = exhausted_memory->reserved_bytes();
    REQUIRE_UNARY(limit > exhausted_manager_bytes + sizeof(DirectCodeAllocation));
    auto held_budget = exhausted_memory->reserve_external(
        limit - exhausted_manager_bytes - sizeof(DirectCodeAllocation));
    asmjit::CodeHolder exhausted_code;
    check(exhausted_code.init(memory->environment()));
    const auto exhausted_function = emit_leaf(exhausted_code, 59);
    bool rejected = false;
    try {
        (void)memory->admit(exhausted_code, std::span(&exhausted_function, 1), error);
    } catch (const ComponentCandidateMemory::LimitExceeded&) {
        rejected = true;
    }
    REQUIRE_UNARY(rejected);
    REQUIRE_UNARY(exhausted_memory->reserved_bytes() == limit - sizeof(DirectCodeAllocation));
    REQUIRE_UNARY(exhausted_memory->peak_reserved_bytes() <= limit);
    held_budget.reset();
    REQUIRE_UNARY(exhausted_memory->reserved_bytes() == exhausted_manager_bytes);
    memory.reset();
    REQUIRE_UNARY(exhausted_memory->reserved_bytes() == 0);

#if (!defined(__linux__) || !defined(__x86_64__)) && \
    !(defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__)))
    auto undersized_pool_memory = std::make_shared<ComponentCandidateMemory>(4096);
    memory = DirectCodeMemory::create(error, undersized_pool_memory);
    REQUIRE_UNARY(memory && error.empty());
    asmjit::CodeHolder pool_code;
    check(pool_code.init(memory->environment()));
    const auto pool_function = emit_leaf(pool_code, 61);
    rejected = false;
    try {
        (void)memory->admit(pool_code, std::span(&pool_function, 1), error);
    } catch (const ComponentCandidateMemory::LimitExceeded&) {
        rejected = true;
    }
    REQUIRE_UNARY(rejected);
    REQUIRE_UNARY(undersized_pool_memory->reserved_bytes() == 0);
#endif
}

#if defined(__linux__) && defined(__x86_64__)
void serialized_allocations_execute_current_bytes() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    REQUIRE_UNARY(memory);
    auto live = leaf(*memory, 42);
    for (std::uint64_t value = 0; value < 100; ++value) {
        asmjit::CodeHolder code;
        check(code.init(memory->environment()));
        const auto fn = emit_leaf(code, value);
        check(code.flatten());
        check(code.resolve_cross_section_fixups());
        std::vector<std::uint8_t> bytes(code.code_size());
        check(code.copy_flattened_data(bytes.data(), bytes.size()));
        auto allocation = memory->admit_serialized(bytes, std::span(&fn, 1), {}, error);
        REQUIRE_UNARY(allocation && error.empty());
        REQUIRE_UNARY(reinterpret_cast<GeneratedEntry>(allocation->entries().front())() == value);
        REQUIRE_UNARY(reinterpret_cast<GeneratedEntry>(live->entries().front())() == 42);
    }
}
#endif

void ordered_catalog_and_real_unwind() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    REQUIRE_UNARY(memory);
    asmjit::CodeHolder code;
    check(code.init(memory->environment()));
    std::vector<DirectFunctionRange> functions;
    functions.push_back(emit_leaf(code, 19));
    functions.push_back(emit_callback(code));
    functions.push_back(emit_leaf(code, 91));
    auto allocation = memory->admit(code, functions, error);
    REQUIRE_UNARY(allocation && error.empty());
    const auto entries = allocation->entries();
    REQUIRE_UNARY(entries.size() == 3);
    REQUIRE_UNARY(reinterpret_cast<GeneratedEntry>(entries[0])() == 19);
    REQUIRE_UNARY(reinterpret_cast<GeneratedEntry>(entries[2])() == 91);
    trace.begin = entries[1]; trace.end = entries[1] + functions[1].size;
    REQUIRE_UNARY(call_generated(reinterpret_cast<GeneratedEntry>(entries[1])) == 73);
    REQUIRE_UNARY(trace.generated_frame_seen && trace.outer_frame_seen && trace.frames >= 4);
}

void reject_incomplete_catalog() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    REQUIRE_UNARY(memory);
    for (unsigned scenario = 0; scenario < 8; ++scenario) {
        asmjit::CodeHolder code;
        check(code.init(memory->environment()));
        std::vector<DirectFunctionRange> functions{emit_leaf(code, 11)};
        switch (scenario) {
            case 0: functions.clear(); break;
            case 1: functions[0].size = 0; break;
            case 2: ++functions[0].size; break;
            case 3: functions.push_back(functions[0]); break;
            case 4: functions[0].cfi.push_back({0, DirectCfiKind::DefineCfa, 255, 16}); break;
            case 5: functions[0].cfi.push_back({0, DirectCfiKind::RegisterOffset, 1, -3}); break;
            case 6: functions[0].cfi.push_back({static_cast<std::uint32_t>(functions[0].size), DirectCfiKind::RestoreRegister, 1, 0}); break;
            case 7: functions[0].cfi.push_back({0, static_cast<DirectCfiKind>(99), 1, 0}); break;
        }
        REQUIRE_UNARY(!memory->admit(code, functions, error) && !error.empty());
    }
    // Function offsets are text-relative. The pinned library orders text first
    // (INT32_MIN), even before negative-order sections. Deliberately corrupt its
    // public section-order span to exercise VJ's defensive admission boundary.
    asmjit::CodeHolder shifted;
    check(shifted.init(memory->environment()));
    asmjit::Section* prior = nullptr;
    check(shifted.new_section(asmjit::Out<asmjit::Section*>(prior), ".prior",
        SIZE_MAX, asmjit::SectionFlags::kNone, 8, -1));
    if (shifted.arch() == asmjit::Arch::kAArch64) {
        asmjit::a64::Assembler a(&shifted);
        check(a.section(prior));
        check(a.embed_uint64(0));
    } else {
        asmjit::x86::Assembler a(&shifted);
        check(a.section(prior));
        check(a.embed_uint64(0));
    }
    const auto shifted_fn = emit_leaf(shifted, 11);
    auto sections = shifted.sections_by_order();
    REQUIRE_UNARY(sections.size() == 2 && sections[0] == shifted.text_section());
    std::swap(sections[0], sections[1]);
    REQUIRE_UNARY(!memory->admit(shifted, std::span(&shifted_fn, 1), error));
    // This revision rejects the corrupt order during flattening, before the
    // owner's offset guard; either boundary must fail before publication.
    REQUIRE_UNARY(!error.empty());
    asmjit::CodeHolder unresolved;
    check(unresolved.init(memory->environment()));
    if (unresolved.arch() == asmjit::Arch::kAArch64) {
        asmjit::a64::Assembler a(&unresolved);
        check(a.b(a.new_label()));
    } else {
        asmjit::x86::Assembler a(&unresolved);
        check(a.jmp(a.new_label()));
    }
    DirectFunctionRange fn{0, unresolved.text_section()->buffer_size(), {}};
    REQUIRE_UNARY(!memory->admit(unresolved, std::span(&fn, 1), error) && !error.empty());
    auto good = leaf(*memory, 99);
    REQUIRE_UNARY(reinterpret_cast<GeneratedEntry>(good->entries().front())() == 99);
}

void direct_function_cfi_uses_candidate_budget() {
    auto memory = std::make_shared<ComponentCandidateMemory>(sizeof(DirectCfiStep));
    {
        DirectFunctionRange range{0, 1, memory};
        range.cfi.push_back({0, DirectCfiKind::DefineCfa, 7, 8});
        REQUIRE_UNARY(memory->reserved_bytes() >= sizeof(DirectCfiStep));
    }
    REQUIRE_UNARY(memory->reserved_bytes() == 0);

    auto limited = std::make_shared<ComponentCandidateMemory>(sizeof(DirectCfiStep) - 1);
    DirectFunctionRange range{0, 1, limited};
    bool rejected = false;
    try {
        range.cfi.push_back({0, DirectCfiKind::DefineCfa, 7, 8});
    } catch (const ComponentCandidateMemory::LimitExceeded&) {
        rejected = true;
    }
    REQUIRE_UNARY(rejected && limited->reserved_bytes() == 0);
}
} // namespace

TEST_CASE("allocator_rejects_mapping_before_os_allocation") {
    allocator_rejects_mapping_before_os_allocation();
}

TEST_CASE("allocator_bookkeeping_reservations_follow_ownership") {
    allocator_bookkeeping_reservations_follow_ownership();
}

TEST_CASE("allocator_bookkeeping_limit_releases_mapping") {
    allocator_bookkeeping_limit_releases_mapping();
}

TEST_CASE("candidate_code_allocation_is_charged_until_release") {
    candidate_code_allocation_is_charged_until_release();
}

TEST_CASE("allocation_lifetime_and_concurrent_publication") {
    allocation_lifetime_and_concurrent_publication();
}

#if defined(__linux__) && defined(__x86_64__)
TEST_CASE("serialized_allocations_execute_current_bytes") {
    serialized_allocations_execute_current_bytes();
}

#endif
TEST_CASE("ordered_catalog_and_real_unwind") {
    ordered_catalog_and_real_unwind();
}

TEST_CASE("reject_incomplete_catalog") {
    reject_incomplete_catalog();
}

TEST_CASE("direct_function_cfi_uses_candidate_budget") {
    direct_function_cfi_uses_candidate_budget();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "GA");
}
