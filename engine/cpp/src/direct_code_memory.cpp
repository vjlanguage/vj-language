#include "native_code_status.hpp"
#include <bit>
#include <atomic>
#include "vj/jit_code_profile.hpp"
#include "direct_code_memory.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#if defined(__APPLE__) || defined(__linux__)
#include <dlfcn.h>
#endif
#if defined(__linux__)
#include <features.h>
#endif
#if defined(__linux__) && !defined(__GLIBC__)
extern "C" void __register_frame(void*);
extern "C" void __deregister_frame(void*);
#endif

namespace vj::engine::cpp {
namespace {
using Bytes = std::vector<std::uint8_t, ComponentCandidateAllocator<std::uint8_t>>;
void u32(Bytes& bytes, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}
void u64(Bytes& bytes, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}
void uleb(Bytes& bytes, std::uint64_t value) {
    do {
        const auto byte = static_cast<std::uint8_t>(value & 127);
        value >>= 7;
        bytes.push_back(byte | (value ? 128 : 0));
    } while (value);
}
void complete_record(Bytes& bytes, std::size_t begin) {
    while (bytes.size() % 8) bytes.push_back(0); // DW_CFA_nop padding.
    const auto length = static_cast<std::uint32_t>(bytes.size() - begin - 4);
    for (unsigned i = 0; i < 4; ++i) bytes[begin + i] = static_cast<std::uint8_t>(length >> (i * 8));
}
[[noreturn]] void release_failure() noexcept {
    std::fputs("direct code allocation release violated ownership\n", stderr);
    std::abort();
}
bool build_unwind(Bytes& bytes,
                  std::vector<std::size_t, ComponentCandidateAllocator<std::size_t>>& fdes,
                  std::span<const DirectFunctionRange> functions,
                  std::uintptr_t base, bool arm, std::string& error) {
    // CIE v1, zR augmentation, absolute 64-bit FDE addresses, code alignment 1,
    // data alignment -8. Absolute addresses avoid a +/-2 GiB metadata constraint.
    u32(bytes, 0); u32(bytes, 0); bytes.push_back(1);
    bytes.insert(bytes.end(), {'z', 'R', 0}); uleb(bytes, 1);
    bytes.push_back(0x78); bytes.push_back(arm ? 30 : 16);
    uleb(bytes, 1); bytes.push_back(0); // DW_EH_PE_absptr.
    bytes.push_back(0x0c); uleb(bytes, arm ? 31 : 7); uleb(bytes, arm ? 0 : 8);
    if (arm) { bytes.push_back(0x08); uleb(bytes, 30); } // LR initially unchanged.
    else { bytes.push_back(0x90); uleb(bytes, 1); } // Return address at CFA - 8.
    complete_record(bytes, 0);
    for (const auto& fn : functions) {
        if (bytes.size() > UINT32_MAX) { error = "direct unwind section exceeds 32-bit records"; return false; }
        const auto begin = bytes.size();
        fdes.push_back(begin);
        u32(bytes, 0); u32(bytes, static_cast<std::uint32_t>(begin + 4));
        u64(bytes, base + fn.offset); u64(bytes, fn.size); uleb(bytes, 0);
        std::uint32_t position = 0;
        for (const auto& step : fn.cfi) {
            const auto advance = step.code_offset - position;
            if (advance < 64) {
                if (advance) bytes.push_back(static_cast<std::uint8_t>(0x40 | advance));
            } else { bytes.push_back(0x04); u32(bytes, advance); }
            position = step.code_offset;
            switch (step.kind) {
                case DirectCfiKind::DefineCfa:
                    bytes.push_back(0x0c); uleb(bytes, step.dwarf_register); uleb(bytes, step.offset); break;
                case DirectCfiKind::RegisterOffset:
                    bytes.push_back(0x05); uleb(bytes, step.dwarf_register);
                    uleb(bytes, static_cast<std::uint64_t>(-static_cast<std::int64_t>(step.offset) / 8)); break;
                case DirectCfiKind::RestoreRegister:
                    bytes.push_back(0x06); uleb(bytes, step.dwarf_register); break;
                default: error = "direct unwind step has an unknown operation"; return false;
            }
        }
        if (bytes.size() - begin - 4 > UINT32_MAX) { error = "direct unwind function record overflow"; return false; }
        complete_record(bytes, begin);
    }
    u32(bytes, 0); // libgcc section terminator; not registered as an Apple FDE.
    return true;
}

bool validate_ranges(std::span<const DirectFunctionRange> functions, std::size_t text_size,
                     bool arm, std::string& error) {
    if (functions.empty()) { error = "direct code catalog is empty"; return false; }
    std::size_t previous_end = 0;
    for (const auto& fn : functions) {
        if (!fn.size || fn.offset < previous_end || fn.offset > text_size ||
            fn.size > text_size - fn.offset || fn.size > UINT32_MAX ||
            (arm && (fn.offset % 4 || fn.size % 4))) {
            error = "direct code function range is overlapping, misaligned or outside text"; return false;
        }
        previous_end = fn.offset + fn.size;
        std::uint32_t previous_pc = 0;
        for (const auto& step : fn.cfi) {
            if (step.code_offset < previous_pc || step.code_offset >= fn.size ||
                (arm && step.code_offset % 4) || step.dwarf_register > (arm ? 31u : 16u)) {
                error = "direct unwind step has an invalid PC or register"; return false;
            }
            previous_pc = step.code_offset;
            if ((step.kind == DirectCfiKind::DefineCfa && step.offset < 0) ||
                (step.kind == DirectCfiKind::RegisterOffset && (step.offset >= 0 || step.offset % 8)) ||
                (step.kind == DirectCfiKind::RestoreRegister && step.offset != 0) ||
                (step.kind != DirectCfiKind::DefineCfa && step.kind != DirectCfiKind::RegisterOffset &&
                 step.kind != DirectCfiKind::RestoreRegister)) {
                error = "direct unwind step has an invalid rule"; return false;
            }
        }
    }
    return true;
}
} // namespace

struct DirectCodeAllocation::Runtime {
    using Register = void (*)(void*);
    std::shared_ptr<ComponentCandidateMemory> candidate_memory;
    ComponentCandidateMemory::ExternalReservation allocator_charge;
    ComponentCandidateMemory::ExternalReservation allocator_auxiliary_charge;
#if !defined(__linux__) || !defined(__x86_64__)
    asmjit::JitAllocator::CreateParams params;
    asmjit::JitAllocator allocator;
#endif
    asmjit::Environment environment;
    Register register_frame = nullptr;
    Register deregister_frame = nullptr;
    void* unwind_handle = nullptr;
    bool individual_fde = false;
    std::shared_ptr<JitCodeProfileSink> profile;
    std::uint64_t profile_epoch = 0;
    std::uint64_t next_resource = 1;
    static inline std::atomic<std::uint64_t> next_epoch{1};
    static bool reserve_mapping(void* context, std::size_t bytes) noexcept {
        auto& runtime = *static_cast<Runtime*>(context);
        if (!runtime.candidate_memory) return true;
        const auto current = runtime.allocator_charge.bytes();
        if (bytes > std::numeric_limits<std::size_t>::max() - current) return false;
        try {
            runtime.allocator_charge.resize(current + bytes);
            return true;
        } catch (...) {
            return false;
        }
    }
    static void release_mapping(void* context, std::size_t bytes) noexcept {
        auto& runtime = *static_cast<Runtime*>(context);
        if (!runtime.candidate_memory) return;
        const auto current = runtime.allocator_charge.bytes();
        if (bytes > current) release_failure();
        runtime.allocator_charge.resize(current - bytes);
    }
    static bool reserve_auxiliary(void* context, std::size_t bytes) noexcept {
        auto& runtime = *static_cast<Runtime*>(context);
        if (!runtime.candidate_memory) return true;
        const auto current = runtime.allocator_auxiliary_charge.bytes();
        if (bytes > std::numeric_limits<std::size_t>::max() - current) return false;
        try {
            runtime.allocator_auxiliary_charge.resize(current + bytes);
            return true;
        } catch (...) {
            return false;
        }
    }
    static void release_auxiliary(void* context, std::size_t bytes) noexcept {
        auto& runtime = *static_cast<Runtime*>(context);
        if (!runtime.candidate_memory) return;
        const auto current = runtime.allocator_auxiliary_charge.bytes();
        if (bytes > current) release_failure();
        runtime.allocator_auxiliary_charge.resize(current - bytes);
    }
    std::string record(const char* event, std::uint64_t resource) const {
        return "\"event\":" + JitCodeProfileSink::quote(event) +
            ",\"owner\":" + std::to_string(reinterpret_cast<std::uintptr_t>(this)) +
            ",\"ownerEpoch\":" + std::to_string(profile_epoch) +
            ",\"resource\":" + std::to_string(resource) + ",\"emitter\":\"direct-asmjit\"";
    }
    void profile_event(const char* event, std::uint64_t resource) noexcept {
        if (!profile) return;
#if defined(__cpp_exceptions)
        try {
#endif
            (void)profile->emit(record(event, resource));
#if defined(__cpp_exceptions)
        } catch (...) { jit_code_profile_failure("direct lifecycle recording allocation failed"); }
#endif
    }
    void profile_load(std::uint64_t resource, std::size_t index, std::uintptr_t address, std::size_t size) noexcept {
#if defined(__cpp_exceptions)
        try {
#endif
            (void)profile->emit(record("load", resource) +
                ",\"unit\":" + std::to_string(resource) +
                ",\"address\":" + std::to_string(address) +
                ",\"size\":" + std::to_string(size) +
                ",\"symbol\":" + JitCodeProfileSink::quote("vj_direct_catalog_" + std::to_string(resource) + "_" + std::to_string(index)));
#if defined(__cpp_exceptions)
        } catch (...) { jit_code_profile_failure("direct code range recording allocation failed"); }
#endif
    }
    void open_profile() {
        profile = jit_code_profile_sink();
        if (!profile) return;
        profile_epoch = next_epoch.fetch_add(1, std::memory_order_relaxed);
        if (!profile_epoch) jit_code_profile_failure("direct owner epoch overflow");
        profile_event("owner_open", 0);
    }
    ~Runtime() {
        profile_event("owner_close", 0);
        if (unwind_handle) dlclose(unwind_handle);
    }
#if !defined(__linux__) || !defined(__x86_64__)
    static asmjit::JitAllocator::CreateParams parameters(void* context) {
        asmjit::JitAllocator::CreateParams params{};
        // Apple Silicon uses MAP_JIT with per-thread write protection. Dual
        // mapping is unavailable there; x86-64 uses separate RW/RX aliases.
#if defined(__x86_64__)
        params.options = asmjit::JitAllocatorOptions::kUseDualMapping;
#endif
        params.options |= asmjit::JitAllocatorOptions::kImmediateRelease;
        params.mapping_context = context;
        params.reserve_mapping = &Runtime::reserve_mapping;
        params.release_mapping = &Runtime::release_mapping;
        params.auxiliary_context = context;
        params.reserve_auxiliary = &Runtime::reserve_auxiliary;
        params.release_auxiliary = &Runtime::release_auxiliary;
        return params;
    }
    explicit Runtime(std::shared_ptr<ComponentCandidateMemory> memory)
        : candidate_memory(std::move(memory)),
          allocator_charge(candidate_memory ? candidate_memory->reserve_external(0)
                                            : ComponentCandidateMemory::ExternalReservation{}),
          allocator_auxiliary_charge(candidate_memory ? candidate_memory->reserve_external(0)
                                                      : ComponentCandidateMemory::ExternalReservation{}),
          params(parameters(this)), allocator(&params) {
#else
    explicit Runtime(std::shared_ptr<ComponentCandidateMemory> memory)
        : candidate_memory(std::move(memory)),
          allocator_charge(candidate_memory ? candidate_memory->reserve_external(0)
                                            : ComponentCandidateMemory::ExternalReservation{}),
          allocator_auxiliary_charge(candidate_memory ? candidate_memory->reserve_external(0)
                                                      : ComponentCandidateMemory::ExternalReservation{}) {
#endif
        environment = asmjit::Environment::host();
        environment.set_object_format(asmjit::ObjectFormat::kJIT);
    }
    bool reserve(DirectCodeAllocation& allocation, asmjit::JitAllocator::Span& span,
                 std::size_t size, std::string& error) {
#if defined(__linux__) && defined(__x86_64__)
        (void)span;
        const auto page = static_cast<std::size_t>(asmjit::VirtMem::info().page_size);
        if (!page || size > std::numeric_limits<std::size_t>::max() - (page - 1)) {
            error = "direct executable mapping size overflows"; return false;
        }
        const auto extent = ((size + page - 1) / page) * page;
        void* mapping = nullptr;
        if (native_code_error(asmjit::VirtMem::alloc(&mapping, extent,
                asmjit::VirtMem::MemoryFlags::kAccessReadWrite), "writable allocation", error)) return false;
        allocation.base_ = mapping;
        allocation.mapped_size_ = extent;
#else
        if (native_code_error(allocator.alloc(asmjit::Out<asmjit::JitAllocator::Span>(span), size),
                              "allocation", error)) return false;
        allocation.base_ = span.rx();
#endif
        return true;
    }
    void release(DirectCodeAllocation& allocation) noexcept {
#if defined(__linux__) && defined(__x86_64__)
        if (asmjit::VirtMem::release(allocation.base_, allocation.mapped_size_) != asmjit::Error::kOk)
            release_failure();
#else
        if (allocator.release(allocation.base_) != asmjit::Error::kOk) release_failure();
#endif
    }
    [[nodiscard]] std::size_t candidate_allocation_granularity() const noexcept {
#if defined(__linux__) && defined(__x86_64__)
        return static_cast<std::size_t>(asmjit::VirtMem::info().page_size);
#else
        return static_cast<std::size_t>(allocator.granularity());
#endif
    }
    template<class Writer>
    bool write_and_seal(DirectCodeAllocation& allocation, asmjit::JitAllocator::Span& span,
                        std::size_t size, Writer&& writer, std::string& error) {
#if defined(__linux__) && defined(__x86_64__)
        (void)span;
        if (native_code_error(writer(allocation.base_), "code copy", error)) return false;
        // Seal only this unpublished allocation. Shared executable slabs and
        // writable aliases cannot establish coherent translated instructions
        // on every supported execution environment.
        if (native_code_error(asmjit::VirtMem::protect(allocation.base_, allocation.mapped_size_,
                asmjit::VirtMem::MemoryFlags::kAccessRead | asmjit::VirtMem::MemoryFlags::kAccessExecute),
                "executable publication", error)) return false;
        asmjit::VirtMem::flush_instruction_cache(allocation.base_, size);
#else
        (void)allocation;
        if (native_code_error(allocator.write(span, [&](asmjit::JitAllocator::Span& writable) noexcept {
                const auto status = writer(writable.rw());
                if (status == asmjit::Error::kOk) writable.shrink(size);
                return status;
            }), "protected copy", error)) return false;
#endif
        return true;
    }
};

DirectCodeAllocation::DirectCodeAllocation(std::shared_ptr<Runtime> runtime,
    std::shared_ptr<ComponentCandidateMemory> candidate_memory,
    ComponentCandidateMemory::ExternalReservation candidate_charge)
    : runtime_(std::move(runtime)), candidate_memory_(std::move(candidate_memory)),
      candidate_code_charge_(std::move(candidate_charge)),
      entries_(ComponentCandidateAllocator<std::uintptr_t>{candidate_memory_}),
      unwind_(ComponentCandidateAllocator<std::uint8_t>{candidate_memory_}),
      fdes_(ComponentCandidateAllocator<std::size_t>{candidate_memory_}),
      operations_(ComponentCandidateAllocator<std::unique_ptr<const AdmittedContinuationOperation>>{candidate_memory_}) {}
DirectCodeAllocation::~DirectCodeAllocation() {
    if (profile_resource_) runtime_->profile_event("remove", profile_resource_);
    if (registered_) {
        if (runtime_->individual_fde) {
            for (auto it = fdes_.rbegin(); it != fdes_.rend(); ++it)
                runtime_->deregister_frame(unwind_.data() + *it);
        } else runtime_->deregister_frame(unwind_.data());
    }
    if (base_) {
        runtime_->release(*this);
    }
}
void DirectCodeAllocation::profile_component_code_range(const void* generation,
    std::uint32_t function, std::string_view function_name, const char* tier) const noexcept {
    if (!profile_resource_ || !runtime_->profile) return;
    if (entries_.size() != 1 || !tier) {
        jit_code_profile_failure("component code attribution requires one named function range");
    }
#if defined(__cpp_exceptions)
    try {
#endif
        (void)runtime_->profile->emit(runtime_->record("component_code_range", profile_resource_) +
            ",\"generation\":" + std::to_string(reinterpret_cast<std::uintptr_t>(generation)) +
            ",\"function\":" + std::to_string(function) +
            ",\"functionName\":" + JitCodeProfileSink::quote(function_name) +
            ",\"tier\":" + JitCodeProfileSink::quote(tier));
#if defined(__cpp_exceptions)
    } catch (...) { jit_code_profile_failure("component code attribution recording failed"); }
#endif
}
DirectCodeMemory::DirectCodeMemory(std::shared_ptr<DirectCodeAllocation::Runtime> runtime,
    std::shared_ptr<ComponentCandidateMemory> candidate_memory,
    ComponentCandidateMemory::ExternalReservation manager_charge)
    : candidate_memory_(std::move(candidate_memory)), manager_charge_(std::move(manager_charge)),
      runtime_(std::move(runtime)) {}
DirectCodeMemory::~DirectCodeMemory() = default;
const asmjit::Environment& DirectCodeMemory::environment() const noexcept { return runtime_->environment; }
std::unique_ptr<DirectCodeMemory> DirectCodeMemory::create(std::string& error,
    std::shared_ptr<ComponentCandidateMemory> candidate_memory) {
    error.clear();
#if defined(__LP64__) && !defined(__arm64e__) && \
    (defined(__aarch64__) || defined(__arm64__) || defined(__x86_64__)) && \
    (defined(__APPLE__) || defined(__linux__))
    static_assert(sizeof(void*) == 8);
    static_assert(std::endian::native == std::endian::little);
#if defined(__APPLE__) && (defined(__aarch64__) || defined(__arm64__))
    if (!asmjit::VirtMem::hardened_runtime_info().has_flag(asmjit::VirtMem::HardenedRuntimeFlags::kMapJit)) {
        error = "direct code requires MAP_JIT on Apple Silicon"; return {};
    }
#endif
    auto runtime_owner = candidate_memory;
    auto runtime = component_candidate_make_shared<DirectCodeAllocation::Runtime>(
        runtime_owner, std::move(candidate_memory));
#if defined(__linux__) && !defined(__GLIBC__)
    runtime->register_frame = &__register_frame;
    runtime->deregister_frame = &__deregister_frame;
#else
    runtime->register_frame = reinterpret_cast<DirectCodeAllocation::Runtime::Register>(dlsym(RTLD_DEFAULT, "__register_frame"));
    runtime->deregister_frame = reinterpret_cast<DirectCodeAllocation::Runtime::Register>(dlsym(RTLD_DEFAULT, "__deregister_frame"));
#if defined(__linux__)
    if (!runtime->register_frame || !runtime->deregister_frame) {
        runtime->unwind_handle = dlopen("libgcc_s.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (runtime->unwind_handle) {
            runtime->register_frame = reinterpret_cast<DirectCodeAllocation::Runtime::Register>(
                dlsym(runtime->unwind_handle, "__register_frame"));
            runtime->deregister_frame = reinterpret_cast<DirectCodeAllocation::Runtime::Register>(
                dlsym(runtime->unwind_handle, "__deregister_frame"));
        }
    }
#endif
#endif
    if (!runtime->register_frame || !runtime->deregister_frame) {
        if (runtime->unwind_handle) {
            dlclose(runtime->unwind_handle);
            runtime->unwind_handle = nullptr;
        }
        error = "direct code requires process unwind registration"; return {};
    }
    runtime->individual_fde = true;
    runtime->open_profile();
    auto manager_charge = runtime_owner ? runtime_owner->reserve_external(sizeof(DirectCodeMemory))
                                        : ComponentCandidateMemory::ExternalReservation{};
    return std::unique_ptr<DirectCodeMemory>(
        new DirectCodeMemory(std::move(runtime), std::move(runtime_owner), std::move(manager_charge)));
#else
    error = "direct code memory requires a qualified LP64 ARM64/x86-64 unwind ABI";
    return {};
#endif
}

std::unique_ptr<DirectCodeAllocation> DirectCodeMemory::admit(asmjit::CodeHolder& code,
    std::span<const DirectFunctionRange> functions, std::string& error) {
    error.clear();
    if (code.environment() != environment() || code.base_address() != asmjit::Globals::kNoBaseAddress) {
        error = "direct code belongs to another target or is already relocated"; return {};
    }
    if (native_code_error(code.flatten(), "layout", error) ||
        native_code_error(code.resolve_cross_section_fixups(), "fixup", error)) return {};
    if (code.has_unresolved_fixups()) { error = "direct code contains unresolved labels"; return {}; }
    if (code.text_section()->offset() != 0) {
        error = "direct code requires text at allocation offset zero"; return {};
    }
    const bool arm = environment().arch() == asmjit::Arch::kAArch64;
    if (!validate_ranges(functions, code.text_section()->buffer_size(), arm, error)) return {};
    const auto estimated = code.code_size();
    if (!estimated) { error = "direct code contains no bytes"; return {}; }
    // Establish rollback ownership before any executable allocation exists.
    std::size_t candidate_bytes = runtime_->candidate_memory ? sizeof(DirectCodeAllocation) : 0;
#if defined(__linux__) && defined(__x86_64__)
    if (runtime_->candidate_memory) {
        const auto granularity = runtime_->candidate_allocation_granularity();
        if (!granularity || estimated > std::numeric_limits<std::size_t>::max() - (granularity - 1)) {
            error = "candidate direct-code reservation size overflows"; return {};
        }
        const auto mapped_bytes = ((estimated + granularity - 1) / granularity) * granularity;
        if (mapped_bytes > std::numeric_limits<std::size_t>::max() - candidate_bytes) {
            error = "candidate direct-code reservation size overflows"; return {};
        }
        candidate_bytes += mapped_bytes;
    }
#endif
    auto candidate_charge = runtime_->candidate_memory
        ? runtime_->candidate_memory->reserve_external(candidate_bytes)
        : ComponentCandidateMemory::ExternalReservation{};
    auto allocation = std::unique_ptr<DirectCodeAllocation>(new DirectCodeAllocation(
        runtime_, runtime_->candidate_memory, std::move(candidate_charge)));
    allocation->entries_.reserve(functions.size());
    asmjit::JitAllocator::Span span;
    if (!runtime_->reserve(*allocation, span, estimated, error)) return {};
    if (reinterpret_cast<std::uintptr_t>(allocation->base_) > std::numeric_limits<std::uintptr_t>::max() - estimated) {
        error = "direct executable address range overflows"; return {};
    }
    if (native_code_error(code.relocate_to_base(reinterpret_cast<std::uintptr_t>(allocation->base_)), "relocation", error)) return {};
    const auto actual = code.code_size();
    if (!actual || actual > estimated) { error = "direct relocation exceeded its allocation"; return {}; }
    for (const auto& section : code.sections()) {
        if (section->offset() > actual || section->real_size() > actual - section->offset()) {
            error = "direct relocated section exceeds its code allocation"; return {};
        }
    }
    if (!runtime_->write_and_seal(*allocation, span, actual, [&](void* writable) noexcept {
            return code.copy_flattened_data(writable, actual, asmjit::CopySectionFlags::kPadSectionBuffer);
        }, error)) return {};
    allocation->size_ = actual;
    const auto base = reinterpret_cast<std::uintptr_t>(allocation->base_);
    if (!build_unwind(allocation->unwind_, allocation->fdes_, functions, base, arm, error)) return {};
    for (const auto& fn : functions) allocation->entries_.push_back(base + fn.offset);
    // Unwind registration has no fallible return. All allocations/validation finish
    // before registration, and no published entry can observe partial metadata.
    if (runtime_->individual_fde) {
        for (const auto offset : allocation->fdes_)
            runtime_->register_frame(allocation->unwind_.data() + offset);
    } else runtime_->register_frame(allocation->unwind_.data());
    allocation->registered_ = true;
    if (runtime_->profile) {
        const auto resource = runtime_->next_resource++;
        if (!resource) jit_code_profile_failure("direct resource identity overflow");
        allocation->profile_resource_ = resource;
        for (std::size_t i = 0; i < functions.size(); ++i) {
            runtime_->profile_load(resource, i, allocation->entries_[i], functions[i].size);
        }
    }
    return allocation;
}

std::unique_ptr<DirectCodeAllocation> DirectCodeMemory::admit_serialized(
    std::span<const std::uint8_t> text,
    std::span<const DirectFunctionRange> functions,
    std::span<const DirectPointerPatch> patches,
    std::string& error) {
    error.clear();
    const bool arm = environment().arch() == asmjit::Arch::kAArch64;
    if (text.empty() || !validate_ranges(functions, text.size(), arm, error)) return {};
    for (const auto& patch : patches) {
        const bool x86 = environment().arch() == asmjit::Arch::kX64;
        const bool valid_encoding = (arm && patch.encoding == 0) || (x86 && patch.encoding == 1);
        if (!valid_encoding || (patch.encoding == 0 && patch.offset % 4) ||
            patch.offset > text.size() || 16 > text.size() - patch.offset || patch.reg > 31) {
            error = "serialized direct code contains an invalid pointer patch";
            return {};
        }
    }
    std::size_t candidate_bytes = runtime_->candidate_memory ? sizeof(DirectCodeAllocation) : 0;
#if defined(__linux__) && defined(__x86_64__)
    if (runtime_->candidate_memory) {
        const auto granularity = runtime_->candidate_allocation_granularity();
        if (!granularity || text.size() > std::numeric_limits<std::size_t>::max() - (granularity - 1)) {
            error = "candidate serialized-code reservation size overflows"; return {};
        }
        const auto mapped_bytes = ((text.size() + granularity - 1) / granularity) * granularity;
        if (mapped_bytes > std::numeric_limits<std::size_t>::max() - candidate_bytes) {
            error = "candidate serialized-code reservation size overflows"; return {};
        }
        candidate_bytes += mapped_bytes;
    }
#endif
    auto candidate_charge = runtime_->candidate_memory
        ? runtime_->candidate_memory->reserve_external(candidate_bytes)
        : ComponentCandidateMemory::ExternalReservation{};
    auto allocation = std::unique_ptr<DirectCodeAllocation>(new DirectCodeAllocation(
        runtime_, runtime_->candidate_memory, std::move(candidate_charge)));
    allocation->entries_.reserve(functions.size());
    asmjit::JitAllocator::Span span;
    if (!runtime_->reserve(*allocation, span, text.size(), error)) return {};
    if (reinterpret_cast<std::uintptr_t>(allocation->base_) > std::numeric_limits<std::uintptr_t>::max() - text.size()) {
        error = "serialized direct executable address range overflows";
        return {};
    }
    const auto actual = text.size();
    if (!runtime_->write_and_seal(*allocation, span, actual, [&](void* writable) noexcept {
            std::memcpy(writable, text.data(), text.size());
            auto* bytes = static_cast<std::uint8_t*>(writable);
            for (const auto& patch : patches) {
                const auto value = static_cast<std::uint64_t>(patch.value);
                if (patch.encoding == 1) {
                    // mov rsi, imm64; six NOP bytes reserve the same fixed
                    // 16-byte site size used by the portable image format.
                    bytes[patch.offset] = 0x48;
                    bytes[patch.offset + 1] = 0xbe;
                    std::memcpy(bytes + patch.offset + 2, &value, sizeof(value));
                    for (unsigned i = 10; i != 16; ++i) bytes[patch.offset + i] = 0x90;
                } else {
                    for (unsigned half = 0; half != 4; ++half) {
                        const auto imm16 = static_cast<std::uint32_t>((value >> (half * 16)) & 0xffffU);
                        const auto opcode = (half == 0 ? 0xD2800000U : 0xF2800000U) |
                            (half << 21) | (imm16 << 5) | patch.reg;
                        std::memcpy(bytes + patch.offset + half * 4, &opcode, sizeof(opcode));
                    }
                }
            }
            return asmjit::Error::kOk;
        }, error)) return {};
    allocation->size_ = actual;
    const auto base = reinterpret_cast<std::uintptr_t>(allocation->base_);
    if (!build_unwind(allocation->unwind_, allocation->fdes_, functions, base, arm, error)) return {};
    for (const auto& fn : functions) allocation->entries_.push_back(base + fn.offset);
    if (runtime_->individual_fde) {
        for (const auto offset : allocation->fdes_)
            runtime_->register_frame(allocation->unwind_.data() + offset);
    } else runtime_->register_frame(allocation->unwind_.data());
    allocation->registered_ = true;
    if (runtime_->profile) {
        const auto resource = runtime_->next_resource++;
        if (!resource) jit_code_profile_failure("direct serialized resource identity overflow");
        allocation->profile_resource_ = resource;
        for (std::size_t i = 0; i < functions.size(); ++i)
            runtime_->profile_load(resource, i, allocation->entries_[i], functions[i].size);
    }
    return allocation;
}
} // namespace vj::engine::cpp
