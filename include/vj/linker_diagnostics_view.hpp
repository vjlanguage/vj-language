#pragma once
/**
 * @file linker_diagnostics_view.hpp
 * @brief C++20 diagnostic views and ownership for linker reporting records.
 */

#include "vj/linker_diagnostics.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class LinkerErrorKind : int {
    UndefinedSymbol = LINKER_ERROR_UNDEFINED_SYMBOL,
    DuplicateSymbol = LINKER_ERROR_DUPLICATE_SYMBOL,
    FileNotFound = LINKER_ERROR_FILE_NOT_FOUND,
    FormatMismatch = LINKER_ERROR_FORMAT_MISMATCH,
    ArchitectureMismatch = LINKER_ERROR_ARCH_MISMATCH,
    Relocation = LINKER_ERROR_RELOCATION_ERROR,
    CircularDependency = LINKER_ERROR_CIRCULAR_DEPENDENCY,
    LibraryNotFound = LINKER_ERROR_LIBRARY_NOT_FOUND,
    Unknown = LINKER_ERROR_UNKNOWN,
};

enum class SymbolSource : int {
    Object = SYMBOL_SOURCE_OBJECT,
    Archive = SYMBOL_SOURCE_ARCHIVE,
    SharedLibrary = SYMBOL_SOURCE_SHARED_LIB,
    WeakDefault = SYMBOL_SOURCE_WEAK_DEFAULT,
};

enum class LinkerWarningKind : int {
    DuplicateSymbol = LINKER_WARNING_DUPLICATE_SYMBOL,
    MissingLibraryPath = LINKER_WARNING_MISSING_LIBRARY_PATH,
    ArchitectureMismatch = LINKER_WARNING_ARCH_MISMATCH,
    ExcessiveSize = LINKER_WARNING_EXCESSIVE_SIZE,
    UnusedSymbol = LINKER_WARNING_UNUSED_SYMBOL,
    WeakOverride = LINKER_WARNING_WEAK_OVERRIDE,
    DeprecatedFlag = LINKER_WARNING_DEPRECATED_FLAG,
};

enum class VerboseLevelKind : int {
    Silent = VERBOSE_LEVEL_SILENT,
    Normal = VERBOSE_LEVEL_NORMAL,
    Verbose = VERBOSE_LEVEL_VERBOSE,
    Debug = VERBOSE_LEVEL_DEBUG,
};

class LinkerErrorView {
   public:
    explicit LinkerErrorView(const LinkerError* error) noexcept : error_(error) {}

    [[nodiscard]] explicit operator bool() const noexcept { return error_ != nullptr; }
    [[nodiscard]] const LinkerError* raw() const noexcept { return error_; }
    [[nodiscard]] LinkerErrorKind kind() const noexcept {
        return error_ ? static_cast<LinkerErrorKind>(error_->type) : LinkerErrorKind::Unknown;
    }
    [[nodiscard]] std::string_view message() const noexcept { return text(error_ ? error_->message : nullptr); }
    [[nodiscard]] std::string_view symbol_name() const noexcept {
        return text(error_ ? error_->symbol_name : nullptr);
    }
    [[nodiscard]] std::string_view file_name() const noexcept {
        return text(error_ ? error_->file_name : nullptr);
    }
    [[nodiscard]] int line_number() const noexcept { return error_ ? error_->line_number : 0; }
    [[nodiscard]] std::size_t suggestion_count() const noexcept {
        return error_ ? error_->suggestion_count : 0;
    }
    [[nodiscard]] std::size_t related_count() const noexcept {
        return error_ ? error_->related_count : 0;
    }

   private:
    static std::string_view text(const char* value) noexcept {
        return value ? std::string_view(value) : std::string_view{};
    }
    const LinkerError* error_;
};

class SymbolResolutionReportView {
   public:
    explicit SymbolResolutionReportView(const SymbolResolutionReport* report) noexcept
        : report_(report) {}

    [[nodiscard]] explicit operator bool() const noexcept { return report_ != nullptr; }
    [[nodiscard]] const SymbolResolutionReport* raw() const noexcept { return report_; }
    [[nodiscard]] std::size_t symbol_count() const noexcept {
        return report_ ? report_->symbol_count : 0;
    }
    [[nodiscard]] std::size_t capacity() const noexcept { return report_ ? report_->capacity : 0; }
    [[nodiscard]] const SymbolInfo* symbols() const noexcept {
        return report_ ? report_->symbols : nullptr;
    }

   private:
    const SymbolResolutionReport* report_;
};

class LinkMapView {
   public:
    explicit LinkMapView(const LinkMap* map) noexcept : map_(map) {}

    [[nodiscard]] explicit operator bool() const noexcept { return map_ != nullptr; }
    [[nodiscard]] const LinkMap* raw() const noexcept { return map_; }
    [[nodiscard]] std::string_view output_file() const noexcept {
        return map_ && map_->output_file ? std::string_view(map_->output_file)
                                         : std::string_view{};
    }
    [[nodiscard]] std::size_t section_count() const noexcept {
        return map_ ? map_->section_count : 0;
    }
    [[nodiscard]] std::size_t symbol_count() const noexcept {
        return map_ ? map_->symbol_count : 0;
    }
    [[nodiscard]] std::uint64_t total_size() const noexcept { return map_ ? map_->total_size : 0; }
    [[nodiscard]] const LinkMapSection* sections() const noexcept {
        return map_ ? map_->sections : nullptr;
    }
    [[nodiscard]] const LinkMapSymbol* symbols() const noexcept {
        return map_ ? map_->symbols : nullptr;
    }

   private:
    const LinkMap* map_;
};

class LinkerStatisticsView {
   public:
    explicit LinkerStatisticsView(const LinkerStatistics* stats) noexcept : stats_(stats) {}

    [[nodiscard]] explicit operator bool() const noexcept { return stats_ != nullptr; }
    [[nodiscard]] const LinkerStatistics* raw() const noexcept { return stats_; }
    [[nodiscard]] std::size_t object_count() const noexcept { return stats_ ? stats_->object_count : 0; }
    [[nodiscard]] std::size_t total_symbols() const noexcept {
        return stats_ ? stats_->total_symbols : 0;
    }
    [[nodiscard]] std::size_t undefined_symbols() const noexcept {
        return stats_ ? stats_->undefined_symbols : 0;
    }
    [[nodiscard]] std::uint64_t input_size() const noexcept { return stats_ ? stats_->input_size : 0; }
    [[nodiscard]] std::uint64_t output_size() const noexcept {
        return stats_ ? stats_->output_size : 0;
    }
    [[nodiscard]] std::size_t peak_memory() const noexcept { return stats_ ? stats_->peak_memory : 0; }

   private:
    const LinkerStatistics* stats_;
};

class LinkerWarningSystemView {
   public:
    explicit LinkerWarningSystemView(const LinkerWarningSystem* system) noexcept : system_(system) {}

    [[nodiscard]] explicit operator bool() const noexcept { return system_ != nullptr; }
    [[nodiscard]] const LinkerWarningSystem* raw() const noexcept { return system_; }
    [[nodiscard]] std::size_t warning_count() const noexcept {
        return system_ ? system_->warning_count : 0;
    }
    [[nodiscard]] bool warnings_as_errors() const noexcept {
        return system_ && system_->warnings_as_errors;
    }

   private:
    const LinkerWarningSystem* system_;
};

template <typename Handle, void (*Destroy)(Handle*)>
class LinkerDiagnosticGuard {
   public:
    explicit LinkerDiagnosticGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~LinkerDiagnosticGuard() noexcept { reset(); }

    LinkerDiagnosticGuard(const LinkerDiagnosticGuard&) = delete;
    LinkerDiagnosticGuard& operator=(const LinkerDiagnosticGuard&) = delete;
    LinkerDiagnosticGuard(LinkerDiagnosticGuard&& other) noexcept : handle_(other.release()) {}
    LinkerDiagnosticGuard& operator=(LinkerDiagnosticGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] Handle* raw() const noexcept { return handle_; }
    [[nodiscard]] Handle* release() noexcept {
        Handle* result = handle_;
        handle_ = nullptr;
        return result;
    }
    void reset(Handle* handle = nullptr) noexcept {
        if (handle_) Destroy(handle_);
        handle_ = handle;
    }

   private:
    Handle* handle_;
};

using LinkerErrorGuard = LinkerDiagnosticGuard<LinkerError, linker_error_free>;
using SymbolReportGuard = LinkerDiagnosticGuard<SymbolResolutionReport, symbol_report_free>;
using LinkMapGuard = LinkerDiagnosticGuard<LinkMap, link_map_free>;
using LinkerStatsGuard = LinkerDiagnosticGuard<LinkerStatistics, linker_stats_free>;
using LinkerWarningsGuard = LinkerDiagnosticGuard<LinkerWarningSystem, linker_warnings_free>;

static_assert(!std::is_copy_constructible_v<LinkerErrorGuard>);
static_assert(std::is_move_constructible_v<LinkerErrorGuard>);
static_assert(!std::is_copy_constructible_v<SymbolReportGuard>);
static_assert(std::is_move_constructible_v<SymbolReportGuard>);
static_assert(!std::is_copy_constructible_v<LinkMapGuard>);
static_assert(std::is_move_constructible_v<LinkMapGuard>);

}  // namespace vj
