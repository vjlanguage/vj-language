#ifndef VJ_CHECKED_PROGRAM_TABLES_CODEC_HPP
#define VJ_CHECKED_PROGRAM_TABLES_CODEC_HPP

#include "vj/checked_program_cfg_admission.hpp"
#include "vj/checked_type_graph_codec.hpp"
#include "vj/startup_trace_event.h"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstring>
#include <memory_resource>
#include <type_traits>

namespace vj::engine::cpp {

class CheckedProgramArtifact;

// VPT1 is owned table transport, not the complete artifact envelope or an
// execution permit. Compatibility, source provenance and exact nominal flow
// must be established before a decoded construction owner can be published.
class CheckedProgramTablesCodec final {
    friend class CheckedProgramArtifact;
    friend class CheckedStorageUnitCodec;
    friend class CheckedStorageUnit;
    friend class CheckedStorageUnitCapture;
public:
    struct Limits {
        std::size_t bytes = 128 * 1024 * 1024;
        std::size_t string_bytes = 32 * 1024 * 1024;
        std::uint32_t functions = 65536;
        std::uint32_t rows = 4 * 1024 * 1024;
        std::uint32_t values = 4 * 1024 * 1024;
        std::uint32_t locals = 4 * 1024 * 1024;
        CheckedTypeGraphCodec::Limits types;
    };
private:
    // Enumerate wire fields explicitly. Never serialize ABI padding or views.
    template<class F> static bool fields(std::uint32_t& x, F&& f) { return f(x); }
    template<class F> static bool fields(VjCppScalarCfgParameter& x, F&& f) {
        return f(x.value) && f(x.scalar_type) && f(x.local_slot);
    }
    template<class F> static bool fields(VjCppScalarCfgPhiInput& x, F&& f) {
        return f(x.predecessor) && f(x.value);
    }
    template<class F> static bool fields(VjCppScalarCfgCallArgument& x, F&& f) { return f(x.value); }
    template<class F> static bool fields(VjCppScalarCfgCapture& x, F&& f) {
        return f(x.source_local_slot) && f(x.target_local_slot) && f(x.scalar_type) && f(x.mode);
    }
    template<class F> static bool fields(VjCppScalarCfgGlobal& x, F&& f) {
        // Runtime initialization and heap values have no transport representation.
        return f(x.scalar_type);
    }
    template<class F> static bool fields(CheckedGlobalBinding& x, F&& f) {
        for (std::size_t offset = 0; offset < x.id.package.digest.size(); offset += 4) {
            std::uint32_t word = 0;
            for (unsigned byte = 0; byte < 4; ++byte)
                word |= std::uint32_t(x.id.package.digest[offset + byte]) << (byte * 8);
            if (!f(word)) return false;
            for (unsigned byte = 0; byte < 4; ++byte)
                x.id.package.digest[offset + byte] = static_cast<std::uint8_t>(word >> (byte * 8));
        }
        auto role = static_cast<std::uint32_t>(x.role);
        if (!f(x.id.symbol) || !f(role) || role > 1) return false;
        x.role = static_cast<CheckedGlobalRole>(role);
        return true;
    }
    template<class F> static bool fields(VjCppScalarCfgTerminator& x, F&& f) {
        return f(x.kind) && f(x.value) && f(x.first_block) && f(x.second_block) &&
            f(x.result_type) && f(x.result_type_index);
    }
    template<class F> static bool fields(VjCppScalarCfgBlock& x, F&& f) {
        return f(x.id) && f(x.first_instruction) && f(x.instruction_count) && fields(x.terminator, f) &&
            f(x.exception_handler);
    }
    template<class F> static bool fields(VjCppScalarCfgFunctionView& x, F&& f) {
        return f(x.value_count) && f(x.local_count) && f(x.entry_block) &&
            f(x.result_type) && f(x.asynchronous);
    }
    template<class F> static bool fields(VjCppScalarCfgInstruction& x, F&& f) {
        return f(x.opcode) && f(x.result) && f(x.result_type) && f(x.left) && f(x.right) &&
            f(x.local_slot) && f(x.reserved) && f(x.immediate) && f(x.first_phi_input) &&
            f(x.phi_input_count) && f(x.target_function) && f(x.host_module_index) &&
            f(x.host_function_ordinal) && f(x.host_result_type_index) && f(x.source_module_index) &&
            f(x.source_start) && f(x.source_end) && f(x.first_call_argument) &&
            f(x.call_argument_count) && f(x.reserved2);
    }
    struct Reader {
        std::span<const std::uint8_t> data;
        const Limits& limits;
        std::size_t offset = 0, string_bytes = 0;
        std::uint32_t rows = 0, values = 0, locals = 0;
        bool has_exception_handlers = false;
        template<class T> bool number(T& out) {
            constexpr unsigned width = sizeof(T);
            static_assert(width == 4 || width == 8);
            if (width > data.size() - offset) return false;
            if constexpr (std::endian::native == std::endian::little) {
                std::make_unsigned_t<T> raw{};
                std::memcpy(&raw, data.data() + offset, width);
                offset += width;
                if constexpr (std::is_signed_v<T>) out = std::bit_cast<T>(raw);
                else out = static_cast<T>(raw);
                return true;
            }
            std::uint64_t value = 0;
            for (unsigned i = 0; i < width; ++i) value |= std::uint64_t(data[offset++]) << (8 * i);
            if constexpr (std::is_signed_v<T>) out = std::bit_cast<T>(static_cast<std::make_unsigned_t<T>>(value));
            else out = static_cast<T>(value);
            return true;
        }
        bool count(std::uint32_t& count) {
            if (!number(count) || count > limits.rows - rows || count > (data.size() - offset) / 4)
                return false;
            rows += count; return true;
        }
        bool string(std::string_view* out) {
            std::uint32_t length;
            if (!number(length) || length > data.size() - offset || length > limits.string_bytes - string_bytes)
                return false;
            string_bytes += length;
            if (out) *out = std::string_view{reinterpret_cast<const char*>(data.data() + offset), length};
            offset += length; return true;
        }
        template<class T, class Allocator> bool vector(std::vector<T, Allocator>* out) {
            std::uint32_t length;
            if (!count(length)) return false;
            if constexpr (std::is_same_v<T, CheckedGlobalBinding>)
                if (length > (data.size() - offset) / 44) return false;
            if (out) out->reserve(length);
            for (std::uint32_t i = 0; i < length; ++i) {
                T value{};
                if constexpr (std::is_same_v<T, VjCppScalarCfgBlock>) {
                    if (!has_exception_handlers) {
                        if (!number(value.id) || !number(value.first_instruction) ||
                            !number(value.instruction_count) ||
                            !fields(value.terminator, [&](auto& field) { return number(field); })) return false;
                    } else if (!fields(value, [&](auto& field) { return number(field); })) return false;
                } else if (!fields(value, [&](auto& field) { return number(field); })) return false;
                if (out) out->push_back(value);
            }
            return true;
        }
        template<class Allocator> bool map(
            std::unordered_map<std::uint32_t, std::uint32_t, std::hash<std::uint32_t>,
                std::equal_to<std::uint32_t>, Allocator>* out) {
            std::uint32_t length, previous = 0;
            if (!count(length)) return false;
            for (std::uint32_t i = 0; i < length; ++i) {
                std::uint32_t key, value;
                if (!number(key) || !number(value) || (i && key <= previous)) return false;
                previous = key;
                if (out) out->emplace(key, value);
            }
            return true;
        }
    };
    static bool parse(std::span<const std::uint8_t> data, const Limits& limits,
        CheckedProgramTables* out, std::string& error,
        const std::shared_ptr<ComponentCandidateMemory>& memory = {}) {
        const auto reject = [&] { error = "invalid or oversized checked program tables"; return false; };
        if (data.size() > limits.bytes) return reject();
        Reader r{data, limits};
        std::uint32_t magic, version, type_bytes, entry, functions;
        if (!r.number(magic) || magic != 0x31545056 || !r.number(version) || (version != 7 && version != 8) ||
            !r.number(type_bytes) || type_bytes > limits.types.bytes || type_bytes > data.size() - r.offset)
            return reject();
        r.has_exception_handlers = version >= 8;
        if (out) {
            auto types = CheckedTypeGraphCodec::decode(data.subspan(r.offset, type_bytes), limits.types, error, memory);
            if (!types) return false;
            out->checked_types_ = std::move(*types);
        }
        r.offset += type_bytes;
        if (!r.number(entry) || !r.map(out ? &out->host_nominals_ : nullptr) ||
            !r.map(out ? &out->host_signatures_ : nullptr) ||
            !r.vector(out ? &out->globals_ : nullptr) || !r.vector(out ? &out->global_types_ : nullptr) ||
            !r.vector(out ? &out->global_bindings_ : nullptr) ||
            !r.vector(out ? &out->initializers_ : nullptr) || !r.vector(out ? &out->captures_ : nullptr) ||
            !r.vector(out ? &out->capture_types_ : nullptr) ||
            !r.vector(out ? &out->function_signatures_ : nullptr) ||
            !r.vector(out ? &out->function_results_ : nullptr)) return reject();
        std::uint32_t literals;
        if (!r.count(literals)) return reject();
        for (std::uint32_t i = 0; i < literals; ++i) {
            std::string_view value;
            if (!r.string(out ? &value : nullptr) || (out && !out->literals_.append(value, error)))
                return reject();
        }
        if (!r.count(functions) || !functions || functions > limits.functions || (entry != UINT32_MAX && entry >= functions)) return reject();
        if (out) { out->entry_ = entry; out->functions_.reserve(functions); out->function_names_.reserve(functions); out->function_source_offsets_.reserve(functions); out->function_source_paths_.reserve(functions); }
        for (std::uint32_t i = 0; i < functions; ++i) {
            CheckedFunctionTables function{out ? memory : nullptr}; std::string_view name, source_path; std::uint64_t source_offset = UINT64_MAX;
            if (!r.string(out ? &name : nullptr) ||
                !r.number(source_offset) ||
                !r.string(out ? &source_path : nullptr) ||
                !fields(function.descriptor, [&](auto& field) { return r.number(field); }) ||
                function.descriptor.value_count > limits.values - r.values ||
                function.descriptor.local_count > limits.locals - r.locals ||
                !r.vector(out ? &function.value_type_roots : nullptr) ||
                !r.vector(out ? &function.local_type_roots : nullptr) ||
                !r.vector(out ? &function.parameters : nullptr) || !r.vector(out ? &function.blocks : nullptr) ||
                !r.vector(out ? &function.instructions : nullptr) || !r.vector(out ? &function.phi_inputs : nullptr) ||
                !r.vector(out ? &function.call_arguments : nullptr)) return reject();
            r.values += function.descriptor.value_count; r.locals += function.descriptor.local_count;
            if (out) {
                CheckedProgramTables::append_candidate_string(out->function_names_, name);
                out->function_source_offsets_.push_back(source_offset);
                CheckedProgramTables::append_candidate_string(out->function_source_paths_, source_path);
                out->functions_.push_back(std::move(function));
            }
        }
        return r.offset == data.size() || reject();
    }
    static bool within_limits(const CheckedProgramTables& tables, const Limits& limits) {
        std::size_t rows = 0, strings = 0, values = 0, locals = 0;
        const auto add = [](std::size_t& used, std::size_t count, std::size_t limit) {
            if (count > limit - used) return false;
            used += count; return true;
        };
        if (tables.functions_.size() > limits.functions ||
            tables.function_names_.size() != tables.functions_.size() ||
            tables.function_signatures_.size() != tables.functions_.size() ||
            tables.function_results_.size() != tables.functions_.size() ||
            (!tables.function_source_offsets_.empty() && tables.function_source_offsets_.size() != tables.functions_.size()) ||
            (!tables.function_source_paths_.empty() && tables.function_source_paths_.size() != tables.functions_.size()) ||
            !add(rows, tables.functions_.size(), limits.rows) ||
            !add(rows, tables.host_nominals_.size(), limits.rows) ||
            !add(rows, tables.host_signatures_.size(), limits.rows) ||
            !add(rows, tables.globals_.size(), limits.rows) ||
            !add(rows, tables.global_types_.size(), limits.rows) ||
            !add(rows, tables.global_bindings_.size(), limits.rows) ||
            !add(rows, tables.initializers_.size(), limits.rows) ||
            !add(rows, tables.captures_.size(), limits.rows) ||
            !add(rows, tables.capture_types_.size(), limits.rows) ||
            !add(rows, tables.function_signatures_.size(), limits.rows) ||
            !add(rows, tables.function_results_.size(), limits.rows) ||
            !add(rows, tables.literals_.strings().size(), limits.rows)) return false;
        for (const auto& name : tables.function_names_)
            if (!add(strings, name.size(), limits.string_bytes)) return false;
        for (const auto& path : tables.function_source_paths_)
            if (!add(strings, path.size(), limits.string_bytes)) return false;
        for (const auto& literal : tables.literals_.strings())
            if (!add(strings, literal.size(), limits.string_bytes)) return false;
        for (const auto& function : tables.functions_)
            if (!add(values, function.descriptor.value_count, limits.values) ||
                !add(locals, function.descriptor.local_count, limits.locals) ||
                !add(rows, function.value_type_roots.size(), limits.rows) ||
                !add(rows, function.local_type_roots.size(), limits.rows) ||
                !add(rows, function.parameters.size(), limits.rows) ||
                !add(rows, function.blocks.size(), limits.rows) ||
                !add(rows, function.instructions.size(), limits.rows) ||
                !add(rows, function.phi_inputs.size(), limits.rows) ||
                !add(rows, function.call_arguments.size(), limits.rows)) return false;
        return true;
    }
public:
    [[nodiscard]] static std::optional<CheckedProgramTables> decode(
        std::span<const std::uint8_t> data, const Limits& limits, std::string& error,
        VjCppStartupTraceEventFn trace = nullptr, void* trace_context = nullptr,
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        const auto emit = [&](const char* phase, const auto started) noexcept {
            if (trace) trace(trace_context, phase, std::chrono::duration<double, std::milli>(
                std::chrono::steady_clock::now() - started).count());
        };
        // Parse once. Reader::count, Reader::string, and the per-field
        // decoders enforce byte, row, string, value, local, and type limits
        // before each allocation or append. A second full parse used to
        // repeat all wire decoding solely as a preflight and made every
        // artifact launch pay the same cost twice.
        const auto decode_started = std::chrono::steady_clock::now();
        CheckedProgramTables result{memory};
        if (!parse(data, limits, &result, error, memory)) return std::nullopt;
        emit("artifact.tables-decode", decode_started);
        // Semantic CFG admission belongs to CheckedSourceProgram publication.
        // Keeping it at that boundary avoids admitting every decoded table and
        // then immediately admitting the same immutable graph a second time.
        // This codec still performs complete bounded wire and type validation.
        return result;
    }
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> encode(
        const CheckedProgramTables& tables, const Limits& limits, std::string& error) {
        return encode_impl(tables, limits, error, true, true);
    }
    // Library storage need not contain a zero-argument product entry. Keep all
    // body/type/CFG checks while leaving launch ABI admission to its product.
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> encode_unit(
        const CheckedProgramTables& tables, const Limits& limits, std::string& error) {
        return encode_impl(tables, limits, error, false, true);
    }
private:
    [[nodiscard]] static std::optional<std::pmr::vector<std::uint8_t>> encode_unit_scratch(
        const CheckedProgramTables& tables, const Limits& limits, std::string& error,
        std::pmr::memory_resource* scratch, bool validate = true, bool verify_wire = true) {
        return encode_impl<std::pmr::vector<std::uint8_t>>(
            tables, limits, error, false, validate, verify_wire, 0, scratch);
    }
    // Re-encode an already admitted immutable layout for an exact wire
    // comparison without rebuilding its admission rows.
    [[nodiscard]] static std::optional<bool> matches_admitted(
        const CheckedProgramTables& tables, const Limits& limits, std::string& error,
        std::span<const std::uint8_t> expected) {
        bool matches = true;
        auto encoded = encode_impl(tables, limits, error, true, false, false, 0,
            std::pmr::new_delete_resource(), &expected, &matches);
        if (!encoded) return std::nullopt;
        return matches;
    }
    [[nodiscard]] static std::optional<bool> matches_unit(
        const CheckedProgramTables& tables, const Limits& limits, std::string& error,
        std::span<const std::uint8_t> expected,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) {
        bool matches = true;
        auto encoded = encode_impl(tables, limits, error, false, false, false, 0,
            scratch, &expected, &matches);
        if (!encoded) return std::nullopt;
        return matches;
    }
private:
    template<class ByteVector = std::vector<std::uint8_t>>
    static std::optional<ByteVector> encode_impl(
        const CheckedProgramTables& tables, const Limits& limits, std::string& error,
        bool product_entry, bool validate, bool verify_wire = true,
        std::size_t reserve_bytes = 0,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
        const std::span<const std::uint8_t>* expected = nullptr, bool* matches = nullptr) {
        error.clear();
        if (!within_limits(tables, limits)) { error = "checked program tables exceed construction limits"; return std::nullopt; }
        if (validate) {
            if (!(product_entry ? admit_program_cfg(tables, error) : admit_program_functions(tables, error)))
                return std::nullopt;
        }
        const auto types = CheckedTypeGraphCodec::encode_scratch(
            tables.checked_types_, limits.types, error, scratch, verify_wire);
        if (!types) return std::nullopt;
        ByteVector bytes = [&] {
            if constexpr (std::is_same_v<ByteVector, std::pmr::vector<std::uint8_t>>) return ByteVector{scratch};
            else return ByteVector{};
        }();
        if (reserve_bytes) bytes.reserve(std::min(reserve_bytes, limits.bytes));
        bool valid = true;
        std::size_t position = 0;
        const auto size = [&] { return expected ? position : bytes.size(); };
        const auto number = [&](auto value) {
            using T = decltype(value); constexpr unsigned width = sizeof(T);
            static_assert(width == 4 || width == 8);
            if (!valid || size() > limits.bytes || width > limits.bytes - size()) { valid = false; return false; }
            const auto bits = static_cast<std::make_unsigned_t<T>>(value);
            if (expected) {
                if (position > expected->size() || width > expected->size() - position) {
                    *matches = false;
                } else if constexpr (std::endian::native == std::endian::little) {
                    std::make_unsigned_t<T> wire{};
                    std::memcpy(&wire, expected->data() + position, width);
                    if (wire != bits) *matches = false;
                } else {
                    for (unsigned i = 0; i < width; ++i)
                        if ((*expected)[position + i] != static_cast<std::uint8_t>(bits >> (8 * i)))
                            *matches = false;
                }
                position += width;
            } else {
                const auto offset = bytes.size();
                bytes.resize(offset + width);
                for (unsigned i = 0; i < width; ++i)
                    bytes[offset + i] = static_cast<std::uint8_t>(bits >> (8 * i));
            }
            return true;
        };
        const auto raw = [&](auto data) {
            if (!valid || size() > limits.bytes || data.size() > limits.bytes - size()) { valid = false; return; }
            if (expected) {
                if (position > expected->size() || data.size() > expected->size() - position ||
                    !std::equal(data.begin(), data.end(), expected->begin() + position,
                        [](auto a, auto b) { return static_cast<std::uint8_t>(a) == b; })) *matches = false;
                position += data.size();
            } else bytes.insert(bytes.end(), data.begin(), data.end());
        };
        const auto string = [&](const auto& value) {
            if (value.size() > UINT32_MAX) { valid = false; return; }
            number(static_cast<std::uint32_t>(value.size())); raw(value);
        };
        const auto vector = [&](const auto& values) {
            if (values.size() > UINT32_MAX) { valid = false; return; }
            number(static_cast<std::uint32_t>(values.size()));
            for (auto value : values) fields(value, number);
        };
        const auto map = [&](const auto& values) {
            std::pmr::vector<std::pair<std::uint32_t, std::uint32_t>> sorted{
                values.begin(), values.end(), scratch};
            std::sort(sorted.begin(), sorted.end());
            if (sorted.size() > UINT32_MAX) { valid = false; return; }
            number(static_cast<std::uint32_t>(sorted.size()));
            for (const auto& [key, value] : sorted) { number(key); number(value); }
        };
        number(std::uint32_t{0x31545056}); number(std::uint32_t{8});
        if (types->size() > UINT32_MAX) { error = "checked type section exceeds wire bounds"; return std::nullopt; }
        number(static_cast<std::uint32_t>(types->size())); raw(*types); number(tables.entry_);
        map(tables.host_nominals_); map(tables.host_signatures_);
        vector(tables.globals_); vector(tables.global_types_); vector(tables.global_bindings_); vector(tables.initializers_);
        vector(tables.captures_); vector(tables.capture_types_);
        vector(tables.function_signatures_); vector(tables.function_results_);
        number(static_cast<std::uint32_t>(tables.literals_.strings().size()));
        for (const auto& value : tables.literals_.strings()) string(value);
        number(static_cast<std::uint32_t>(tables.functions_.size()));
        for (std::size_t i = 0; i < tables.functions_.size(); ++i) {
            string(tables.function_names_[i]);
            number(tables.function_source_offsets_.empty() ? UINT64_MAX : tables.function_source_offsets_[i]);
            string(tables.function_source_paths_.empty() ? std::string_view{} : std::string_view{tables.function_source_paths_[i]});
            auto descriptor = tables.functions_[i].descriptor;
            fields(descriptor, number); const auto& function = tables.functions_[i];
            vector(function.value_type_roots); vector(function.local_type_roots);
            vector(function.parameters); vector(function.blocks); vector(function.instructions);
            vector(function.phi_inputs); vector(function.call_arguments);
        }
        if (!valid || (verify_wire && !parse(bytes, limits, nullptr, error))) {
            if (error.empty()) error = "checked program tables exceed encoding limits";
            return std::nullopt;
        }
        if (expected && position != expected->size()) *matches = false;
        return bytes;
    }
};
} // namespace vj::engine::cpp
#endif
