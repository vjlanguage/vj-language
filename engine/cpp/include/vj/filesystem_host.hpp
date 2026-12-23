#pragma once
#include "vj/checked_host_record.hpp"
#include "vj/native_filesystem.hpp"
#include <bit>

namespace vj::engine::cpp {
// One execution owns its captured directories and canonical metadata layout.
// Synchronous operations follow std.fs; they do not use the legacy VM bridge.
class FilesystemHost final {
public:
    static std::optional<FilesystemHost> create(ValueStore& values, std::string_view entry,
        const IRModule& module, const CheckedTypeGraph& graph,
        const CheckedAggregateLayouts& layouts, bool needs_metadata, std::string& error) {
        error.clear();
        std::optional<CheckedHostRecordBinding<5>> metadata;
        if (needs_metadata) {
            const auto* anchor = checked_host_nominal_anchor(module, VJCompilerHostType::FsMetadata, error);
            if (!anchor) return std::nullopt;
            metadata = CheckedHostRecordBinding<5>::bind(*anchor, graph, layouts, values,
                {"isFile", "isDirectory", "length", "modifiedUnixSeconds", "modifiedUnixMilliseconds"},
                {IR_TYPE_I1, IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE}, error);
            if (!metadata) return std::nullopt;
        }
        return create_bound(values, entry, graph, std::move(metadata), error);
    }
    // A present node must be a compiler-authenticated FileMetadata declaration.
    // Absence selects filesystem operations that do not need metadata records.
    static std::optional<FilesystemHost> create_checked(ValueStore& values, std::string_view entry,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        std::optional<uint32_t> metadata_node, std::string& error) {
        error.clear();
        std::optional<CheckedHostRecordBinding<5>> metadata;
        if (metadata_node) {
            metadata = CheckedHostRecordBinding<5>::bind_node(*metadata_node, graph, layouts, values,
                {"isFile", "isDirectory", "length", "modifiedUnixSeconds", "modifiedUnixMilliseconds"},
                {IR_TYPE_I1, IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE}, error);
            if (!metadata) return std::nullopt;
        }
        return create_bound(values, entry, graph, std::move(metadata), error);
    }
    using MetadataBinding = CheckedHostRecordBinding<5>;
    [[nodiscard]] std::optional<std::uint32_t> metadata_layout() const noexcept {
        return metadata_ ? std::optional<std::uint32_t>(metadata_->layout) : std::nullopt;
    }
    static std::optional<MetadataBinding> prepare_metadata(const CheckedTypeGraph& graph,
        const SessionAggregateLayouts& owner, const SessionAggregateLayouts::Prepared& layouts,
        std::uint32_t node, std::string& error) {
        auto result = MetadataBinding::bind_prepared_node(node, graph, owner, layouts,
            {"isFile", "isDirectory", "length", "modifiedUnixSeconds", "modifiedUnixMilliseconds"},
            {IR_TYPE_I1, IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE}, error);
        if (!result || !valid_metadata(graph, *result, error)) return std::nullopt;
        return result;
    }
    // Called only by the enclosing resource publication after layout commit.
    void publish_metadata(const MetadataBinding& binding) noexcept { metadata_ = binding; }
private:
    static bool valid_metadata(const CheckedTypeGraph& graph, const MetadataBinding& metadata,
        std::string& error) {
        const auto nodes = graph.nodes();
        for (const auto index : {3u, 4u}) {
            const auto nullable = nodes[metadata.node].children[metadata.fields[index]];
            if (nodes[nullable].children.size() != 1 || nodes[nullable].children[0] >= nodes.size() ||
                nodes[nodes[nullable].children[0]].kind != IR_TYPE_I64) {
                error = "Filesystem timestamp must be a checked nullable integer"; return false;
            }
        }
        return true;
    }
    static std::optional<FilesystemHost> create_bound(ValueStore& values, std::string_view entry,
        const CheckedTypeGraph& graph, std::optional<CheckedHostRecordBinding<5>> metadata,
        std::string& error) {
        if (entry.empty() || entry.find('\0') != std::string_view::npos) {
            error = "Filesystem entry source path is invalid"; return std::nullopt;
        }
        if (metadata && !valid_metadata(graph, *metadata, error)) return std::nullopt;
        std::error_code failure;
        auto cwd = std::filesystem::current_path(failure);
        if (failure) { error = failure.message(); return std::nullopt; }
        std::filesystem::path source{entry};
        if (source.is_relative()) source = cwd / source;
        FilesystemHost host(values, std::move(cwd), source.lexically_normal().parent_path());
        host.metadata_ = std::move(metadata);
        return host;
    }
public:
    VjStatus call(VJCompilerHostIdentity identity, std::uint32_t result_type,
        std::span<const VjValue> arguments, VjValue& output, std::string& error) {
        error.clear();
        const auto* contract = vj_compiler_host_contract(identity);
        if (!contract || contract->module != vj_fs_host_module || arguments.size() != contract->arity ||
            result_type != (identity == VJCompilerHostIdentity::FsMetadata && metadata_
                ? metadata_->layout : static_cast<std::uint32_t>(contract->result))) {
            error = "Filesystem host identity, arguments, or result layout mismatch"; return VJ_STATUS_FAILED;
        }
        using I = VJCompilerHostIdentity;
        if (identity == I::FsEntryDirectory || identity == I::FsCurrentDirectory)
            return text((identity == I::FsEntryDirectory ? entry_ : cwd_).string(), output, error);
        auto raw = values_->string_view(arguments[0], error);
        if (!raw) return VJ_STATUS_FAILED;
        if (raw->empty() || raw->find('\0') != std::string_view::npos) {
            error = "Filesystem path is empty or contains NUL"; return VJ_STATUS_FAILED;
        }
        using O = NativeFilesystemOperation;
        O operation;
        switch (identity) {
        case I::FsAbsolutePath: operation = O::AbsolutePath; break;
        case I::FsCanonicalize: operation = O::Canonicalize; break;
        case I::FsExists: operation = O::Exists; break;
        case I::FsMetadata: operation = O::Metadata; break;
        case I::FsIsFile: operation = O::IsFile; break;
        case I::FsIsDirectory: operation = O::IsDirectory; break;
        case I::FsCreateDirectory: operation = O::CreateDirectory; break;
        case I::FsWriteBytes: operation = O::WriteBytes; break;
        case I::FsWriteBytesNew: operation = O::WriteBytesNew; break;
        case I::FsRemoveFile: operation = O::RemoveFile; break;
        case I::FsReadText: operation = O::ReadText; break;
        case I::FsReadBytes: operation = O::ReadBytes; break;
        default: error = "Filesystem operation is unsupported"; return VJ_STATUS_FAILED;
        }
        std::span<const std::uint8_t> contents;
        if (identity == I::FsWriteBytes || identity == I::FsWriteBytesNew) {
            auto bytes = values_->bytes_view(arguments[1], error);
            if (!bytes) return VJ_STATUS_FAILED;
            contents = *bytes;
        }
        std::size_t read_limit = 0;
        if (identity == I::FsReadBytes) {
            if (arguments[1].tag != VJ_VALUE_INT || arguments[1].auxiliary != 0 ||
                std::bit_cast<std::int64_t>(arguments[1].payload) <= 0 ||
                arguments[1].payload > 64 * 1024 * 1024) {
                error = "Filesystem read limit must be between 1 and 67108864 bytes";
                return VJ_STATUS_FAILED;
            }
            read_limit = static_cast<std::size_t>(arguments[1].payload);
        }
        auto native = native_filesystem_call(operation, cwd_, *raw, contents, read_limit);
        if (const auto* failure = std::get_if<std::error_code>(&native)) {
            error = failure->message(); return VJ_STATUS_FAILED;
        }
        if (const auto* value = std::get_if<bool>(&native)) return boolean(*value, output);
        if (const auto* value = std::get_if<std::string>(&native)) return text(*value, output, error);
        if (const auto* value = std::get_if<std::vector<std::uint8_t>>(&native)) {
            auto bytes = values_->make_bytes(*value, error);
            if (!bytes) return VJ_STATUS_FAILED;
            output = *bytes;
            return VJ_STATUS_OK;
        }
        if (const auto* value = std::get_if<NativeFileMetadata>(&native); value && metadata_) {
            std::array<VjValue,5> fields{};
            fields[metadata_->fields[0]] = {VJ_VALUE_BOOL,0,value->is_file ? 1u : 0u};
            fields[metadata_->fields[1]] = {VJ_VALUE_BOOL,0,value->is_directory ? 1u : 0u};
            fields[metadata_->fields[2]] = {VJ_VALUE_INT,0,static_cast<std::uint64_t>(value->length)};
            const auto timestamp = values_->make_optional_scalar(ValueKind::Int,
                {VJ_VALUE_INT,0,static_cast<std::uint64_t>(value->modified_unix_seconds)}, error);
            if (!timestamp) return VJ_STATUS_FAILED;
            fields[metadata_->fields[3]] = *timestamp;
            const auto timestamp_milliseconds = values_->make_optional_scalar(ValueKind::Int,
                {VJ_VALUE_INT,0,static_cast<std::uint64_t>(value->modified_unix_milliseconds)}, error);
            if (!timestamp_milliseconds) return VJ_STATUS_FAILED;
            fields[metadata_->fields[4]] = *timestamp_milliseconds;
            auto record = values_->make_record(metadata_->layout, fields, error);
            if (!record) return VJ_STATUS_FAILED;
            output = *record; return VJ_STATUS_OK;
        }
        error = "Filesystem operation lacks its checked metadata";
        return VJ_STATUS_FAILED;
    }
private:
    FilesystemHost(ValueStore& values, std::filesystem::path cwd, std::filesystem::path entry)
        : values_(&values), cwd_(std::move(cwd)), entry_(std::move(entry)) {}
    VjStatus text(std::string_view value, VjValue& output, std::string& error) {
        auto text = values_->make_string(value, error);
        if (!text) return VJ_STATUS_FAILED;
        output = *text; return VJ_STATUS_OK;
    }
    static VjStatus boolean(bool value, VjValue& output) {
        output = {VJ_VALUE_BOOL,0,value ? 1u : 0u}; return VJ_STATUS_OK;
    }
    ValueStore* values_;
    std::filesystem::path cwd_, entry_;
    std::optional<CheckedHostRecordBinding<5>> metadata_;
};
} // namespace vj::engine::cpp
