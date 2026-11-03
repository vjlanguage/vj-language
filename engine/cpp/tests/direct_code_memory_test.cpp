#include "direct_code_memory.hpp"
#include <asmjit/a64.h>
#include <asmjit/x86.h>
#include <atomic>
#include <cassert>
#include <cstdio>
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
void check(Error status) { assert(status == Error::kOk); }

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
    assert(allocation && error.empty() && allocation->entries().size() == 1);
    return allocation;
}

void allocation_lifetime_and_concurrent_publication() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    assert(memory && error.empty());
    auto first = leaf(*memory, 42);
    auto entry = reinterpret_cast<GeneratedEntry>(first->entries().front());
    assert(entry() == 42);
    std::atomic<bool> started{false}, stop{false};
    std::atomic<unsigned> executions{0};
    std::thread reader([&] {
        started.store(true, std::memory_order_release);
        while (!stop.load(std::memory_order_acquire)) {
            assert(entry() == 42);
            executions.fetch_add(1, std::memory_order_relaxed);
        }
    });
    while (!started.load(std::memory_order_acquire)) std::this_thread::yield();
    for (unsigned i = 0; i < 100; ++i) {
        auto next = leaf(*memory, i);
        assert(reinterpret_cast<GeneratedEntry>(next->entries().front())() == i);
    }
    stop.store(true, std::memory_order_release);
    reader.join();
    assert(executions.load() > 0);
    memory.reset(); // Callable allocation retains the actual runtime owner.
    assert(entry() == 42);
#if defined(__APPLE__)
    mach_vm_address_t address = first->entries().front();
    mach_vm_size_t size = 0;
    vm_region_basic_info_data_64_t info{};
    mach_msg_type_number_t count = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t object = MACH_PORT_NULL;
    assert(mach_vm_region(mach_task_self(), &address, &size, VM_REGION_BASIC_INFO_64,
        reinterpret_cast<vm_region_info_t>(&info), &count, &object) == KERN_SUCCESS);
    assert(info.protection & VM_PROT_EXECUTE);
#if defined(__aarch64__) || defined(__arm64__)
    assert(pthread_jit_write_protect_supported_np());
    // Region permissions include write access; the executing thread must still
    // fault on an attempted write without entering the protected write scope.
    const auto child = fork();
    assert(child >= 0);
    if (child == 0) {
        signal(SIGBUS, SIG_DFL);
        signal(SIGSEGV, SIG_DFL);
        *reinterpret_cast<volatile unsigned char*>(first->entries().front()) = 0;
        _exit(1);
    }
    int status = 0;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFSIGNALED(status) && (WTERMSIG(status) == SIGBUS || WTERMSIG(status) == SIGSEGV));
#else
    assert(!(info.protection & VM_PROT_WRITE));
#endif
    if (object != MACH_PORT_NULL) mach_port_deallocate(mach_task_self(), object);
#elif defined(__linux__) && defined(__x86_64__)
    auto* maps = std::fopen("/proc/self/maps", "r");
    assert(maps);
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
    assert(executable_without_write);
    const auto child = fork();
    assert(child >= 0);
    if (child == 0) {
        signal(SIGSEGV, SIG_DFL);
        *reinterpret_cast<volatile unsigned char*>(first->entries().front()) = 0;
        _exit(1);
    }
    int status = 0;
    assert(waitpid(child, &status, 0) == child);
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV);
#endif
}

#if defined(__linux__) && defined(__x86_64__)
void serialized_allocations_execute_current_bytes() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    assert(memory);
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
        assert(allocation && error.empty());
        assert(reinterpret_cast<GeneratedEntry>(allocation->entries().front())() == value);
        assert(reinterpret_cast<GeneratedEntry>(live->entries().front())() == 42);
    }
}
#endif

void ordered_catalog_and_real_unwind() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    assert(memory);
    asmjit::CodeHolder code;
    check(code.init(memory->environment()));
    std::vector<DirectFunctionRange> functions;
    functions.push_back(emit_leaf(code, 19));
    functions.push_back(emit_callback(code));
    functions.push_back(emit_leaf(code, 91));
    auto allocation = memory->admit(code, functions, error);
    assert(allocation && error.empty());
    const auto entries = allocation->entries();
    assert(entries.size() == 3);
    assert(reinterpret_cast<GeneratedEntry>(entries[0])() == 19);
    assert(reinterpret_cast<GeneratedEntry>(entries[2])() == 91);
    trace.begin = entries[1]; trace.end = entries[1] + functions[1].size;
    assert(call_generated(reinterpret_cast<GeneratedEntry>(entries[1])) == 73);
    assert(trace.generated_frame_seen && trace.outer_frame_seen && trace.frames >= 4);
}

void reject_incomplete_catalog() {
    std::string error;
    auto memory = DirectCodeMemory::create(error);
    assert(memory);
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
        assert(!memory->admit(code, functions, error) && !error.empty());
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
    assert(sections.size() == 2 && sections[0] == shifted.text_section());
    std::swap(sections[0], sections[1]);
    assert(!memory->admit(shifted, std::span(&shifted_fn, 1), error));
    // This revision rejects the corrupt order during flattening, before the
    // owner's offset guard; either boundary must fail before publication.
    assert(!error.empty());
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
    assert(!memory->admit(unresolved, std::span(&fn, 1), error) && !error.empty());
    auto good = leaf(*memory, 99);
    assert(reinterpret_cast<GeneratedEntry>(good->entries().front())() == 99);
}
} // namespace

int main() {
    allocation_lifetime_and_concurrent_publication();
#if defined(__linux__) && defined(__x86_64__)
    serialized_allocations_execute_current_bytes();
#endif
    ordered_catalog_and_real_unwind();
    reject_incomplete_catalog();
    std::puts("Direct code execution, protected mappings, owner lifetime, catalog validation and native unwind passed.");
}
