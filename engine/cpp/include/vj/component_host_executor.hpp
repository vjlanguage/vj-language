#pragma once
#include "vj/component_process_environment.hpp"
#include "vj/component_timer_service.hpp"
#include "vj/native_clock.hpp"

#include "vj/component_string.hpp"
#include "vj/bytes_runtime.hpp"
#include "vj/component_native_callable.hpp"
#include "vj/url_runtime.hpp"

#include "vj/component_json.hpp"
#include "vj/component_value_access.hpp"
#include "vj/component_filesystem_service.hpp"
#include "vj/native_filesystem.hpp"
#include "vj/crypto_primitives.hpp"
#include "vj/crypto_host.hpp"
#include "vj/http_rate_limit.hpp"
#include "vj/http_route_index_values.hpp"
#include "vj/component_database_service.hpp"
#include "vj/component_bcrypt_service.hpp"
#include "vj/integer_runtime.hpp"
#include "vj/native_host_wake.hpp"
#include "vj/native_stdout.hpp"
#include "vj/component_inline_host.hpp"
#include <bit>
#include <filesystem>
#include <array>
#include <ctime>
#include <map>
#include "cmark-gfm.h"
#include "cmark-gfm-core-extensions.h"
#include "cmark-gfm-extension_api.h"
#include <mutex>

namespace vj::engine::cpp {

// Replacement host boundary. Every handler consumes admitted typed operands;
// unsupported hosts fail explicitly, without a scalar/boxed execution fallback.
class ComponentHostExecutor final : public ComponentInlineHost {
    struct Binding { std::vector<std::uint32_t> parameters; std::uint32_t result_word, module; bool may_allocate; };
    std::shared_ptr<const CheckedComponentProgram> program_;
    HttpRouteIndex::Scratch route_scratch_;
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    // Direct call-site tables retain pointers into this directory. A node
    // based container keeps those addresses stable if a dynamic environment
    // binding is materialized later during execution.
    std::map<std::uint64_t, Binding> bindings_;
    static constexpr std::uint64_t binding_key(std::uint32_t module, std::uint32_t ordinal) noexcept {
        return (static_cast<std::uint64_t>(module) << 32) | ordinal;
    }
    // Most admitted functions have no String operation. Keep the function
    // index stable, but materialize an operation table only for functions that
    // actually contain one; this keeps binding startup proportional to demand.
    std::vector<std::unique_ptr<std::vector<const Binding*>>> string_operations_;
    // Direct host call sites are immutable after checked-program admission.
    // Resolve their binding once so ordinary execution does not repeat the
    // global binding lookup and signature walk on every activation. Indirect
    // calls and dynamically materialized environment bindings intentionally
    // remain on the validating path below.
    std::vector<std::unique_ptr<std::vector<const Binding*>>> direct_operations_;
    std::unique_ptr<ComponentJson> json_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    std::unique_ptr<ComponentFilesystemService> filesystem_;
    std::shared_ptr<NativeHostWake> wake_=std::make_shared<NativeHostWake>();
    std::unique_ptr<ComponentDatabaseService> database_;
    std::unique_ptr<ComponentBcryptService> bcrypt_;
    std::unique_ptr<ComponentProcessEnvironment> environment_;
    std::unique_ptr<ComponentTimerService> timers_;
    HttpRateLimitStore rate_limits_;
    std::uint32_t rate_limit_result_word_=0;
    std::optional<std::string> process_current_directory_;
    std::optional<std::pair<std::string,std::string>> directories_;
    std::FILE* output_ = nullptr; // Borrowed for the executor lifetime.
    std::uint32_t filesystem_task_word_ = 0;
    const std::thread::id thread_ = std::this_thread::get_id();
    bool busy_ = false;
    struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
    bool idle(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id() || busy_) { error = "native host driving requires its idle execution owner"; return false; }
        return true;
    }
    const std::string* current_directory(std::string& error) {
        if (!process_current_directory_) { error = "process working directory was not captured at host binding"; return nullptr; }
        return &*process_current_directory_;
    }
    ComponentHostExecutor(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots)
        : program_(std::move(program)), heap_(std::move(heap)), references_(std::move(references)), roots_(std::move(roots)) {}
public:
    bool may_execute_inline(std::uint32_t module, std::uint32_t function) const noexcept override {
        const auto identity = static_cast<VJCompilerHostIdentity>(function);
        if (module == vj_fs_host_module)
            return identity == VJCompilerHostIdentity::FsExists ||
                identity == VJCompilerHostIdentity::FsIsFile ||
                identity == VJCompilerHostIdentity::FsIsDirectory;
        if (module == vj_clock_host_module)
            return identity != VJCompilerHostIdentity::ClockSleep;
        if (module == vj_string_host_module)
            return ComponentStringContract::supports(identity) &&
                (!ComponentStringContract::allocates(identity) ||
                 ComponentStringContract::baseline_safe(identity));
        if (module == vj_bytes_host_module)
            return identity == VJCompilerHostIdentity::BytesLength ||
                identity == VJCompilerHostIdentity::BytesStartsWith ||
                identity == VJCompilerHostIdentity::BytesContains ||
                identity == VJCompilerHostIdentity::BytesContainsAsciiIgnoreCase;
        if (module == integer_runtime_module)
            return function == static_cast<std::uint32_t>(IntegerOperation::Divide) ||
                function == static_cast<std::uint32_t>(IntegerOperation::Remainder);
        if (module == vj_crypto_host_module)
            return identity == VJCompilerHostIdentity::CryptoVerifyEd25519 ||
                identity == VJCompilerHostIdentity::CryptoUuid;
        if (module == vj_json_host_module)
            return identity == VJCompilerHostIdentity::JsonStringifyValue ||
                identity == VJCompilerHostIdentity::JsonIsValid ||
                identity == VJCompilerHostIdentity::JsonParseValue;
        if (module == vj_http_host_module)
            return identity == VJCompilerHostIdentity::HttpRateLimitConsume;
        if (module == vj_db_host_module)
            return identity == VJCompilerHostIdentity::DbQuery ||
                identity == VJCompilerHostIdentity::DbQuerySync;
        if (module == vj_url_host_module)
            return identity == VJCompilerHostIdentity::UrlParseQueryPairs ||
                identity == VJCompilerHostIdentity::UrlDecodePathSegment;
        return module == vj_http_router_host_module &&
            identity == VJCompilerHostIdentity::HttpRouteMatch;
    }
    bool cancel_scope(const ComponentTaskStore::Scope& scope, std::string& error) override {
        error.clear();
        if (!idle(error)) return false;
        return !filesystem_ || filesystem_->cancel_scope(scope, error);
    }
    void retire_scope(const ComponentTaskStore::Scope& scope) noexcept override {
        if (filesystem_) filesystem_->retire_scope(scope);
    }
    ComponentInlineHostResult try_execute_inline(
        std::uint32_t function, const VjCppScalarCfgInstruction& instruction,
        const CheckedFunctionTables& body, ComponentValueAccess& frame,
        std::string& error) override {
        if (instruction.opcode != VJ_CPP_OPCODE_CALL_HOST && instruction.opcode != VJ_CPP_OPCODE_CALL_INDIRECT)
            return ComponentInlineHostResult::Unsupported;
        std::uint32_t host_module = instruction.host_module_index;
        std::uint32_t host_function = instruction.host_function_ordinal;
        if (instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT) {
            if (instruction.left == UINT32_MAX) return ComponentInlineHostResult::Unsupported;
            const auto callable = frame.read(instruction.left, error);
            if (!error.empty() || callable.size() != 1) return ComponentInlineHostResult::Unsupported;
            const auto native = ComponentNativeCallable::lookup(*program_, callable[0], error);
            if (!native) { error.clear(); return ComponentInlineHostResult::Unsupported; }
            host_module = native->function.module_index;
            host_function = native->function.function_ordinal;
        }
        const auto identity = static_cast<VJCompilerHostIdentity>(host_function);
        const bool supported_module = host_module == vj_fs_host_module ||
            host_module == vj_clock_host_module || host_module == vj_string_host_module ||
            host_module == vj_bytes_host_module || host_module == integer_runtime_module ||
            host_module == vj_crypto_host_module || host_module == vj_json_host_module ||
            host_module == vj_http_host_module || host_module == vj_db_host_module ||
            host_module == vj_url_host_module || host_module == vj_gc_host_module ||
            host_module == vj_http_router_host_module;
        if (!supported_module) return ComponentInlineHostResult::Unsupported;
        const bool filesystem = host_module == vj_fs_host_module &&
            (identity == VJCompilerHostIdentity::FsExists ||
             identity == VJCompilerHostIdentity::FsIsFile ||
             identity == VJCompilerHostIdentity::FsIsDirectory);
        const bool clock = host_module == vj_clock_host_module &&
            identity != VJCompilerHostIdentity::ClockSleep;
        const bool scalar_string = host_module == vj_string_host_module &&
            ComponentStringContract::supports(identity) && !ComponentStringContract::allocates(identity);
        const bool bounded_string = host_module == vj_string_host_module &&
            ComponentStringContract::baseline_safe(identity);
        const bool scalar_bytes = host_module == vj_bytes_host_module &&
            (identity == VJCompilerHostIdentity::BytesLength ||
             identity == VJCompilerHostIdentity::BytesStartsWith ||
             identity == VJCompilerHostIdentity::BytesContains ||
             identity == VJCompilerHostIdentity::BytesContainsAsciiIgnoreCase);
        const bool scalar_integer = host_module == integer_runtime_module &&
            (host_function == static_cast<std::uint32_t>(IntegerOperation::Divide) ||
             host_function == static_cast<std::uint32_t>(IntegerOperation::Remainder));
        const bool scalar_crypto = host_module == vj_crypto_host_module &&
            (identity == VJCompilerHostIdentity::CryptoVerifyEd25519 ||
             identity == VJCompilerHostIdentity::CryptoUuid);
        const bool json_stringify = host_module == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonStringifyValue;
        const bool json_is_valid = host_module == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonIsValid;
        const bool json_parse_value = host_module == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonParseValue;
        const bool rate_limit = host_module == vj_http_host_module &&
            identity == VJCompilerHostIdentity::HttpRateLimitConsume;
        // Inline only Task admission. ComponentDatabaseService still executes
        // SQLite on its worker and publishes completion through the wake/drain
        // owner; this removes the duplicate native-to-scheduler admission hop.
        const bool database_query = host_module == vj_db_host_module &&
            identity == VJCompilerHostIdentity::DbQuery;
        const bool database_query_sync = host_module == vj_db_host_module &&
            identity == VJCompilerHostIdentity::DbQuerySync;
        const bool url_query = host_module == vj_url_host_module &&
            identity == VJCompilerHostIdentity::UrlParseQueryPairs;
        const bool url_decode = host_module == vj_url_host_module &&
            identity == VJCompilerHostIdentity::UrlDecodePathSegment;
        const bool route_match = host_module == vj_http_router_host_module &&
            identity == VJCompilerHostIdentity::HttpRouteMatch;
        if (!filesystem && !clock && !scalar_string && !bounded_string && !scalar_bytes && !scalar_integer && !scalar_crypto &&
            !json_stringify && !json_is_valid && !json_parse_value && !rate_limit && !database_query && !database_query_sync && !url_query && !url_decode && !route_match)
            return ComponentInlineHostResult::Unsupported;
        if (route_match) {
            if (instruction.call_argument_count != 3 || instruction.result == UINT32_MAX) {
                error = "inline route matching requires an index, method, path and result";
                return ComponentInlineHostResult::Failed;
            }
            const auto binding = bindings_.find(binding_key(vj_http_router_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::HttpRouteMatch)));
            if (binding == bindings_.end() || binding->second.parameters.size() != 3) {
                error = "inline route matching lacks its admitted binding";
                return ComponentInlineHostResult::Failed;
            }
            const auto read_handle = [&](std::size_t index) -> std::optional<VjValue> {
                const auto words = frame.read(body.call_arguments[instruction.first_call_argument + index].value, error);
                if (!error.empty() || words.size() != 1) return {};
                return VjValue{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]};
            };
            const auto index_value = read_handle(0);
            if (!index_value) return ComponentInlineHostResult::Failed;
            const auto native = heap_->resource(*index_value, binding->second.parameters[0], error);
            if (!native) return ComponentInlineHostResult::Failed;
            const auto resource = std::dynamic_pointer_cast<HttpRouteIndexResource>(native);
            if (!resource) {
                error = "inline route matching resource has the wrong native kind";
                return ComponentInlineHostResult::Failed;
            }
            const auto method_value = read_handle(1);
            if (!method_value) return ComponentInlineHostResult::Failed;
            const auto path_value = read_handle(2);
            if (!path_value) return ComponentInlineHostResult::Failed;
            const auto method = heap_->string(*method_value, error);
            if (!method) return ComponentInlineHostResult::Failed;
            const auto path = heap_->string(*path_value, error);
            if (!path) return ComponentInlineHostResult::Failed;
            const auto selected = resource->index().match(*method, *path, route_scratch_);
            const auto result = selected ? static_cast<std::int64_t>(*selected) : std::int64_t{-1};
            if (!frame.publish_scalar(instruction.result, std::bit_cast<std::uint64_t>(result), error))
                return ComponentInlineHostResult::Failed;
            return ComponentInlineHostResult::Completed;
        }
        if (bounded_string && ComponentStringContract::allocates(identity)) {
            const auto available=heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            if (*available < 1) { error.clear(); return ComponentInlineHostResult::Unsupported; }
        }
        if (rate_limit && instruction.call_argument_count != 4) {
            error = "HTTP rate-limit host requires four arguments";
            return ComponentInlineHostResult::Failed;
        }
        if ((database_query || database_query_sync) && instruction.call_argument_count != 3) {
            error = "database query host requires three arguments";
            return ComponentInlineHostResult::Failed;
        }
        if (identity == VJCompilerHostIdentity::CryptoUuid) {
            if (instruction.call_argument_count != 0) {
                error = "UUID host requires no arguments";
                return ComponentInlineHostResult::Failed;
            }
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // UUID formatting has a fixed 36-byte String result and one
            // managed entry. Randomness is synchronous; defer collection to
            // the scheduler if the entry cannot be admitted.
            if (*available < 1) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
        }
        if (json_stringify) {
            if (instruction.call_argument_count != 1) {
                error = "JSON stringify host requires one argument";
                return ComponentInlineHostResult::Failed;
            }
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // ComponentJson allocates temporary serialization bytes outside the
            // managed heap and publishes exactly one managed String result.
            if (*available < 1) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
        }
        if (json_is_valid) {
            if (instruction.call_argument_count != 1 || instruction.result == UINT32_MAX) {
                error = "JSON validation host requires one admitted argument";
                return ComponentInlineHostResult::Failed;
            }
            const auto input = frame.read(body.call_arguments[instruction.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return ComponentInlineHostResult::Failed;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error);
            if (!text) return ComponentInlineHostResult::Failed;
            bool valid = false;
            if (!ComponentJson::is_valid(*text, valid, error)) return ComponentInlineHostResult::Failed;
            return frame.publish(instruction.result, std::array<std::uint64_t, 1>{valid ? 1U : 0U}, error)
                ? ComponentInlineHostResult::Completed : ComponentInlineHostResult::Failed;
        }
        if (json_parse_value) {
            if (!json_ || instruction.call_argument_count != 1 || instruction.result == UINT32_MAX) {
                error = "JSON parse host requires its bound unary codec";
                return ComponentInlineHostResult::Failed;
            }
            const auto input = frame.read(body.call_arguments[instruction.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return ComponentInlineHostResult::Failed;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error);
            if (!text) return ComponentInlineHostResult::Failed;
            const auto& ranges = frame.layout()->ranges().values;
            if (instruction.result >= ranges.size() ||
                (!program_->shapes()->graph().equivalent(ranges[instruction.result].shape,
                                                         json_->value_word()-1) &&
                 !program_->shapes()->graph().relocatable_equivalent(ranges[instruction.result].shape,
                                                                      json_->value_word()-1))) {
                error = "JSON parse result differs from its admitted JsonValue shape";
                return ComponentInlineHostResult::Failed;
            }
            auto output = ValueConstruction::create(program_->shapes(), roots_, json_->value_word(), error);
            if (!output) return ComponentInlineHostResult::Failed;
            const auto status = json_->parse_bounded(*text, *output, error);
            if (status == ComponentJson::BoundedParseResult::InsufficientCapacity) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
            if (status != ComponentJson::BoundedParseResult::Completed)
                return ComponentInlineHostResult::Failed;
            return output->borrow([&](auto words, std::string& detail) {
                return frame.publish(instruction.result, words, detail);
            }, error) ? ComponentInlineHostResult::Completed : ComponentInlineHostResult::Failed;
        }
        if (url_query) {
            if (instruction.call_argument_count != 1) {
                error = "URL query host requires one admitted argument";
                return ComponentInlineHostResult::Failed;
            }
            const auto input = frame.read(body.call_arguments[instruction.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return ComponentInlineHostResult::Failed;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error);
            if (!text) return ComponentInlineHostResult::Failed;
            std::string_view query = *text;
            if (query.starts_with('?')) query.remove_prefix(1);
            std::size_t pairs = 0;
            while (!query.empty()) {
                const auto ampersand = query.find('&');
                const auto item = query.substr(0, ampersand);
                if (!item.empty()) {
                    if (pairs > (SIZE_MAX - 1) / 3) {
                        error = "URL query allocation demand overflows";
                        return ComponentInlineHostResult::Failed;
                    }
                    ++pairs;
                }
                if (ampersand == std::string_view::npos) break;
                query.remove_prefix(ampersand + 1);
            }
            if (pairs > (SIZE_MAX - 1) / 3) {
                error = "URL query allocation demand overflows";
                return ComponentInlineHostResult::Failed;
            }
            const auto demand = pairs * 3 + 1;
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // URL decoding is synchronous and all allocations are bounded by
            // the preflight count. Defer collection to the scheduler boundary;
            // fall back only when actual heap capacity cannot admit the result.
            if (demand > *available) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
        }
        if (url_decode) {
            if (instruction.call_argument_count != 1) {
                error = "URL path decode host requires one admitted argument";
                return ComponentInlineHostResult::Failed;
            }
            const auto input = frame.read(body.call_arguments[instruction.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return ComponentInlineHostResult::Failed;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error);
            if (!text) return ComponentInlineHostResult::Failed;
            const auto decoded = url_detail::percent_decode(*text, false);
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // A valid decoded string publishes one bounded heap entry. An
            // invalid escape/UTF-8 produces the nullable empty value and does
            // not allocate.
            if (decoded && valid_utf8(*decoded) && *available < 1) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
        }
        const bool completed = complete_job_effect(function, instruction, body, frame,
            [&](std::uint32_t result, std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(result, words, detail);
            },
            [&](auto, std::string& detail) {
                detail = "admitted inline host operation attempted to suspend";
                return false;
            }, error);
        return completed ? ComponentInlineHostResult::Completed : ComponentInlineHostResult::Failed;
    }

    ComponentHostExecutor(const ComponentHostExecutor&) = delete;
    ComponentHostExecutor& operator=(const ComponentHostExecutor&) = delete;
    ~ComponentHostExecutor() {
        if (thread_ != std::this_thread::get_id() || busy_) std::terminate();
        std::string error; if (!close_native(error)) std::terminate();
    }
    static std::unique_ptr<ComponentHostExecutor> bind(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots, std::string& error,
        std::shared_ptr<ComponentTaskStore> tasks = {},
        std::unique_ptr<ComponentDatabaseCapabilities> capabilities = {},SqliteStorageConfig storage = {}, std::FILE* output = stdout, std::string_view entry_path = {}) {
        error.clear();
        if (!sqlite_storage_policy(storage.profile) || storage.busy_timeout_milliseconds<0 || !output || !program || !heap || !references || !roots || heap->shapes().get() != program->shapes().get() ||
            references->value_arena != heap->arena_id() || !references->context || !references->validate || !references->task_arena) {
            error = "component host binding requires its admitted program and retained value owners"; return {};
        }
        auto owner = std::unique_ptr<ComponentHostExecutor>(new ComponentHostExecutor(std::move(program),
            std::move(heap), std::move(references), std::move(roots)));
        {
            std::error_code failure;
            const auto cwd = std::filesystem::current_path(failure);
            if (failure) { error = failure.message(); return {}; }
            owner->process_current_directory_ = cwd.string();
        }
        owner->tasks_ = std::move(tasks);
        owner->output_ = output;
        const auto& source = *owner->program_->source();
        const auto& graph = owner->program_->shapes()->graph();
        std::vector<ComponentDatabaseService::Signature> database_signatures;
        for(const auto& contract:vj_compiler_host_contracts())if(contract.module==vj_db_host_module){
            const auto signature=source.host_signature({contract.module,static_cast<unsigned>(contract.identity)});
            if(signature)database_signatures.push_back({contract.identity,*graph.identity(*signature)});
        }
        if(!database_signatures.empty()){
            const auto anchor=[&](VJCompilerHostType type){
                if (auto node=source.host_nominal_node(type)) return graph.identity(*node).value_or(0u);
                const auto* contract=vj_compiler_host_type_node(type);
                if (!contract || !contract->nominal_name) return 0u;
                for (std::uint32_t index=0; index<graph.nodes().size(); ++index) {
                    const auto& candidate=graph.nodes()[index];
                    if (candidate.kind==IR_TYPE_STRUCT && candidate.is_variant==(contract->kind==VJCompilerHostTypeKind::Enum) &&
                        candidate.name==contract->nominal_name)
                        return graph.identity(index).value_or(0u);
                }
                return 0u;
            };
            owner->database_=ComponentDatabaseService::bind(owner->heap_,owner->references_,owner->roots_,owner->tasks_,std::move(capabilities),
                // Asynchronous SQL always enters the native execution queue.
                // Owner-thread drains publish checked Task results; request
                // count and execution tier do not change that boundary.
                {anchor(VJCompilerHostType::DbDatabase),anchor(VJCompilerHostType::DbTransaction),anchor(VJCompilerHostType::DbSqlValue)},database_signatures,error,256,128*1024*1024,storage);
            if(!owner->database_ || !owner->database_->set_wakeup(owner->wake_,error))return {};
            for(const auto& signature:database_signatures){const auto& binding=*owner->database_->binding(signature.identity);
                owner->bindings_.emplace(binding_key(vj_db_host_module, static_cast<unsigned>(signature.identity)),Binding{binding.parameters,binding.task,vj_db_host_module,true});}
        }
        if (const auto signature=source.host_signature({vj_stdout_host_module,static_cast<unsigned>(VJCompilerHostIdentity::WriteStdout)})) {
            const auto& type=graph.nodes()[*signature];
            if (type.kind!=IR_TYPE_FUNCTION || type.children.size()!=2 ||
                graph.nodes()[type.children[0]].kind!=IR_TYPE_VOID || graph.nodes()[type.children[1]].kind!=IR_TYPE_STRING) {
                error="stdout binding requires its exact String -> Void signature";return {};
            }
            owner->bindings_.emplace(binding_key(vj_stdout_host_module, static_cast<unsigned>(VJCompilerHostIdentity::WriteStdout)),
                Binding{{*graph.identity(type.children[1])},*graph.identity(type.children[0]),vj_stdout_host_module,false});
        }
        for (auto identity : {VJCompilerHostIdentity::GcMetric, VJCompilerHostIdentity::GcExportReport}) {
            const auto ordinal = static_cast<unsigned>(identity);
            const auto signature = source.host_signature({vj_gc_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const bool metric = identity == VJCompilerHostIdentity::GcMetric;
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != (metric ? 2u : 1u) ||
                (metric && (graph.nodes()[type.children[0]].kind != IR_TYPE_I64 ||
                            graph.nodes()[type.children[1]].kind != IR_TYPE_I64)) ||
                (!metric && graph.nodes()[type.children[0]].kind != IR_TYPE_STRING)) {
                error = "component GC host requires its exact Int -> Int or () -> String signature";
                return {};
            }
            std::vector<std::uint32_t> parameters;
            if (metric) parameters.push_back(*graph.identity(type.children[1]));
            owner->bindings_.emplace(binding_key(vj_gc_host_module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]), vj_gc_host_module, !metric});
        }
        for(auto identity:{VJCompilerHostIdentity::FsEntryDirectory,VJCompilerHostIdentity::FsCurrentDirectory}){
            const auto ordinal=static_cast<unsigned>(identity);auto signature=source.host_signature({vj_fs_host_module,ordinal});if(!signature)continue;
            const auto& type=graph.nodes()[*signature];
            if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=1 || graph.nodes()[type.children[0]].kind!=IR_TYPE_STRING){
                error="filesystem directory binding requires its exact String signature";return {};
            }
            if(!owner->directories_){
                if(entry_path.empty() || entry_path.find('\0')!=std::string_view::npos){error="filesystem directory binding requires its entry source path";return {};}
                const auto& cwd=*owner->process_current_directory_;
                auto entry=std::filesystem::path(entry_path);if(entry.is_relative())entry=cwd/entry;
                owner->directories_=std::pair{entry.lexically_normal().parent_path().string(),cwd};
            }
            owner->bindings_.emplace(binding_key(vj_fs_host_module, ordinal),Binding{{},*graph.identity(type.children[0]),vj_fs_host_module,true});
        }
        for(auto identity:{VJCompilerHostIdentity::FsAbsolutePath,VJCompilerHostIdentity::FsCanonicalize,
                           VJCompilerHostIdentity::FsExists,VJCompilerHostIdentity::FsIsFile,
                           VJCompilerHostIdentity::FsIsDirectory,VJCompilerHostIdentity::FsCreateDirectory,
                           VJCompilerHostIdentity::FsRemoveFile}){
            const auto ordinal=static_cast<unsigned>(identity);auto signature=source.host_signature({vj_fs_host_module,ordinal});if(!signature)continue;
            const auto& type=graph.nodes()[*signature];
            if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=2 ||
                graph.nodes()[type.children[1]].kind!=IR_TYPE_STRING){
                error="filesystem operation binding requires a String path argument";return {};
            }
            owner->bindings_.emplace(binding_key(vj_fs_host_module, ordinal),Binding{{*graph.identity(type.children[1])},*graph.identity(type.children[0]),vj_fs_host_module,true});
        }
        for(auto identity:{VJCompilerHostIdentity::UrlDecodePathSegment,VJCompilerHostIdentity::UrlParseQueryPairs}){
            const auto ordinal=static_cast<unsigned>(identity);
            const auto signature=source.host_signature({vj_url_host_module,ordinal});
            if(!signature)continue;
            const auto& type=graph.nodes()[*signature];
            const bool query=identity==VJCompilerHostIdentity::UrlParseQueryPairs;
            if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=2 ||
                graph.nodes()[type.children[1]].kind!=IR_TYPE_STRING ||
                (query ? graph.nodes()[type.children[0]].kind!=IR_TYPE_ARRAY :
                    graph.nodes()[type.children[0]].kind!=IR_TYPE_NULLABLE)){
                error=query ? "URL query binding requires String -> String-pair array" :
                    "URL path decode binding requires String -> Nullable String";return {};
            }
            owner->bindings_.emplace(binding_key(vj_url_host_module, ordinal),Binding{{*graph.identity(type.children[1])},
                *graph.identity(type.children[0]),vj_url_host_module,true});
        }
        for (auto operation : {IntegerOperation::Divide, IntegerOperation::Remainder}) {
            const auto ordinal = static_cast<unsigned>(operation);
            const auto signature = source.host_signature({integer_runtime_module, ordinal});
            if (signature) {
                const auto& type = graph.nodes()[*signature];
                if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 3 ||
                    graph.nodes()[type.children[0]].kind != IR_TYPE_I64 ||
                    graph.nodes()[type.children[1]].kind != IR_TYPE_I64 ||
                    graph.nodes()[type.children[2]].kind != IR_TYPE_I64) {
                    error = "component integer host requires its exact Int -> Int signature";
                    return {};
                }
                owner->bindings_.emplace(binding_key(integer_runtime_module, ordinal), Binding{{*graph.identity(type.children[1]), *graph.identity(type.children[2])},
                    *graph.identity(type.children[0]), integer_runtime_module, false});
            } else {
                std::optional<std::uint32_t> int_word;
                for (std::uint32_t i = 0; i < graph.nodes().size(); ++i)
                    if (graph.nodes()[i].kind == IR_TYPE_I64) { int_word = graph.identity(i); break; }
                if (!int_word) { error = "component integer host lacks its admitted Int type"; return {}; }
                owner->bindings_.emplace(binding_key(integer_runtime_module, ordinal), Binding{{*int_word, *int_word}, *int_word, integer_runtime_module, false});
            }
        }
        bool typed_json = false;
        for (auto identity : {VJCompilerHostIdentity::JsonParseValue, VJCompilerHostIdentity::JsonStringifyValue,
                VJCompilerHostIdentity::JsonIsValid}) {
            const auto ordinal = static_cast<std::uint32_t>(identity);
            const auto signature = source.host_signature({vj_json_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 2) {
                error = "component JSON host requires its admitted unary signature"; return {};
            }
            owner->bindings_.emplace(binding_key(vj_json_host_module, ordinal), Binding{{*graph.identity(type.children[1])}, *graph.identity(type.children[0]),
                vj_json_host_module, identity != VJCompilerHostIdentity::JsonIsValid});
            typed_json = typed_json || identity != VJCompilerHostIdentity::JsonIsValid;
        }
        if (typed_json) {
            const auto value = source.host_nominal_node(VJCompilerHostType::JsonValue);
            const auto field = source.host_nominal_node(VJCompilerHostType::JsonField);
            if (!value || !field) { error = "component JSON host lacks compiler-selected nominal anchors"; return {}; }
            owner->json_ = ComponentJson::bind(owner->heap_, owner->references_, *graph.identity(*value), *graph.identity(*field), error);
            if (!owner->json_) return {};
        }
        if (const auto signature=source.host_signature({vj_http_host_module,
            static_cast<unsigned>(VJCompilerHostIdentity::HttpRateLimitConsume)})) {
            const auto& type=graph.nodes()[*signature];
            const auto nominal=source.host_nominal_node(VJCompilerHostType::HttpRateLimitDecision);
            if (!nominal || type.kind!=IR_TYPE_FUNCTION || type.children.size()!=5 ||
                !graph.structurally_equivalent(type.children[0],*nominal)) {
                error="component rate-limit host requires its exact admitted decision record";return {};
            }
            std::vector<std::uint32_t> parameters;
            for(std::size_t i=1;i<type.children.size();++i)parameters.push_back(*graph.identity(type.children[i]));
            owner->rate_limit_result_word_=*graph.identity(type.children[0]);
            owner->bindings_.emplace(binding_key(vj_http_host_module, static_cast<unsigned>(VJCompilerHostIdentity::HttpRateLimitConsume)),
                Binding{std::move(parameters),owner->rate_limit_result_word_,vj_http_host_module,false});
        }
        for (const auto identity : {VJCompilerHostIdentity::HttpRouteCompile,
                VJCompilerHostIdentity::HttpRouteMatch}) {
            const auto ordinal = static_cast<unsigned>(identity);
            const auto signature = source.host_signature({vj_http_router_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const auto* contract = vj_compiler_host_contract(identity);
            if (!contract || type.kind != IR_TYPE_FUNCTION ||
                type.children.size() != contract->arity + 1) {
                error = "component route host requires its exact admitted signature";
                return {};
            }
            std::vector<std::uint32_t> parameters;
            for (std::size_t i = 1; i < type.children.size(); ++i)
                parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(vj_http_router_host_module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]),
                    vj_http_router_host_module, identity == VJCompilerHostIdentity::HttpRouteCompile});
        }
        for (auto identity : {VJCompilerHostIdentity::FsExistsAsync, VJCompilerHostIdentity::FsIsFileAsync,
                VJCompilerHostIdentity::FsIsDirectoryAsync, VJCompilerHostIdentity::FsCreateDirectoryAsync,
                VJCompilerHostIdentity::FsWriteBytesAsync, VJCompilerHostIdentity::FsWriteBytesNewAsync,
                VJCompilerHostIdentity::FsRemoveFileAsync, VJCompilerHostIdentity::FsCommitFileAsync}) {
            const auto ordinal = static_cast<std::uint32_t>(identity);
            const auto signature = source.host_signature({vj_fs_async_host_module, ordinal}); if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const auto* contract = vj_compiler_host_contract(identity);
            if (!owner->tasks_ || !owner->tasks_->belongs_to(*owner->program_->shapes(), *owner->references_) ||
                type.kind != IR_TYPE_FUNCTION || type.children.size() != contract->arity + 1 ||
                graph.nodes()[type.children[0]].kind != IR_TYPE_TASK ||
                graph.nodes()[graph.nodes()[type.children[0]].children[0]].kind != IR_TYPE_I1 ||
                graph.nodes()[type.children[1]].kind != IR_TYPE_STRING ||
                (contract->arity == 2 && graph.nodes()[type.children[2]].kind != IR_TYPE_BYTES)) {
                error = "component filesystem host requires its exact native Task/bool/path/bytes signature"; return {};
            }
            const auto result = *graph.identity(type.children[0]);
            if (owner->filesystem_task_word_ && owner->filesystem_task_word_ != result) {
                error = "filesystem Task identities differ in the admitted catalogue"; return {};
            }
            owner->filesystem_task_word_ = result;
            std::vector<std::uint32_t> parameters;
            for (std::size_t i = 1; i < type.children.size(); ++i) parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(vj_fs_async_host_module, ordinal), Binding{std::move(parameters), result, vj_fs_async_host_module, false});
        }
        for(auto identity:{VJCompilerHostIdentity::ClockUnixSeconds,VJCompilerHostIdentity::ClockUnixMilliseconds,VJCompilerHostIdentity::ClockMonotonicMilliseconds,VJCompilerHostIdentity::ClockSleep}){
            const auto ordinal=static_cast<unsigned>(identity);auto signature=source.host_signature({vj_clock_host_module,ordinal});if(!signature)continue;
            const bool sleep=identity==VJCompilerHostIdentity::ClockSleep;const auto& type=graph.nodes()[*signature];
            if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=(sleep?2u:1u) ||
                (sleep && (graph.nodes()[type.children[1]].kind!=IR_TYPE_I64 || graph.nodes()[type.children[0]].kind!=IR_TYPE_TASK || graph.nodes()[graph.nodes()[type.children[0]].children[0]].kind!=IR_TYPE_VOID)) ||
                (!sleep && graph.nodes()[type.children[0]].kind!=IR_TYPE_I64)){
                error="clock binding requires exact Int or Int -> Task<void> signature";return {};
            }
            const auto result=*graph.identity(type.children[0]);std::vector<unsigned> parameters;if(sleep)parameters.push_back(*graph.identity(type.children[1]));
            owner->bindings_.emplace(binding_key(vj_clock_host_module, ordinal),Binding{std::move(parameters),result,vj_clock_host_module,false});
            if(sleep){owner->timers_=ComponentTimerService::create(owner->program_->shapes(),owner->references_,owner->roots_,owner->tasks_,result,256,error);if(!owner->timers_)return {};}
        }
        bool environment=false;
        for(const auto& contract:vj_compiler_host_contracts())if(ComponentProcessEnvironment::supports(contract.identity)){
            const auto ordinal=static_cast<unsigned>(contract.identity);auto signature=source.host_signature({contract.module,ordinal});if(!signature)continue;
            const auto& type=graph.nodes()[*signature];Binding binding{{},*graph.identity(type.children[0]),contract.module,
                contract.identity==VJCompilerHostIdentity::EnvironmentGet || contract.identity==VJCompilerHostIdentity::EnvironmentLookup};
            for(std::size_t i=1;i<type.children.size();++i)binding.parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(contract.module, ordinal),std::move(binding));environment=true;
        }
        if(environment){
            auto snapshot=process_environment::capture_process(error);if(!snapshot)return {};
            owner->environment_=ComponentProcessEnvironment::create(owner->heap_,owner->references_,owner->roots_,*snapshot,error);if(!owner->environment_)return {};
        }
        const auto primitive_word=[&](VJCompilerHostType type)->std::optional<std::uint32_t>{
            const auto kind=type==VJCompilerHostType::String?IR_TYPE_STRING:type==VJCompilerHostType::Bool?IR_TYPE_I1:IR_TYPE_I64;
            for(std::uint32_t i=0;i<graph.nodes().size();++i)if(graph.nodes()[i].kind==kind)return graph.identity(i);return {};
        };
        for(const auto& contract:vj_compiler_host_contracts())if(ComponentString::supports(contract.identity)){
            const auto ordinal=static_cast<std::uint32_t>(contract.identity);const auto signature=source.host_signature({contract.module,ordinal});
            Binding binding{{},0,contract.module,ComponentString::allocates(contract.identity)};
            if(signature){
                const auto& type=graph.nodes()[*signature];
                if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=contract.arity+1){error="String host has an invalid admitted signature";return {};}
                for(std::size_t i=1;i<type.children.size();++i)binding.parameters.push_back(*graph.identity(type.children[i]));
                binding.result_word=*graph.identity(type.children[0]);
            }else if(contract.publication != VJCompilerHostPublication::SourceIntrinsic){
                bool complete=true;for(const auto parameter:contract.parameters){const auto word=primitive_word(parameter);if(!word){complete=false;break;}binding.parameters.push_back(*word);}
                const auto result=primitive_word(contract.result);if(!complete || !result)continue;binding.result_word=*result;
            }else continue;
            owner->bindings_.emplace(binding_key(contract.module, ordinal),std::move(binding));
        }
        // Bytes is an owned component value, so it must be admitted with the
        // exact compiler-published signature before any product call can reach
        // the heap.  Do not fall back to the legacy ValueStore handler here.
        for (const auto& contract : vj_compiler_host_contracts())
            if (contract.module == vj_bytes_host_module) {
                const auto ordinal = static_cast<std::uint32_t>(contract.identity);
                const auto signature = source.host_signature({contract.module, ordinal});
                Binding binding{{}, 0, contract.module, true};
                if (signature) {
                    const auto& type = graph.nodes()[*signature];
                    if (type.kind != IR_TYPE_FUNCTION || type.children.size() != contract.arity + 1) {
                        error = "Bytes host has an invalid admitted signature";
                        return {};
                    }
                    binding.result_word = *graph.identity(type.children[0]);
                    for (std::size_t i = 1; i < type.children.size(); ++i)
                        binding.parameters.push_back(*graph.identity(type.children[i]));
                } else {
                    const auto nominal_word = [&](VJCompilerHostType type) -> std::optional<std::uint32_t> {
                        const auto node = source.host_nominal_node(type);
                        return node ? graph.identity(*node) : std::optional<std::uint32_t>{};
                    };
                    const auto result = nominal_word(contract.result);
                    if (!result) continue;
                    binding.result_word = *result;
                    bool complete = true;
                    for (const auto parameter : contract.parameters) {
                        const auto word = nominal_word(parameter);
                        if (!word) { complete = false; break; }
                        binding.parameters.push_back(*word);
                    }
                    if (!complete) continue;
                }
                owner->bindings_.emplace(binding_key(contract.module, ordinal), std::move(binding));
            }
        for(const auto identity:{VJCompilerHostIdentity::CryptoLoadSigningKey,VJCompilerHostIdentity::CryptoLoadVerificationKey,
                                 VJCompilerHostIdentity::CryptoUuid,VJCompilerHostIdentity::CryptoEd25519KeypairHex}){
            const auto ordinal=static_cast<unsigned>(identity);const auto signature=source.host_signature({vj_crypto_host_module,ordinal});
            if(!signature)continue;
            const auto& type=graph.nodes()[*signature];
            const auto expected_arity=identity==VJCompilerHostIdentity::CryptoLoadSigningKey?2u:identity==VJCompilerHostIdentity::CryptoLoadVerificationKey?1u:0u;
            if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=expected_arity+1 ||
                (identity==VJCompilerHostIdentity::CryptoEd25519KeypairHex && graph.nodes()[type.children[0]].kind!=IR_TYPE_STRING)){
                error="crypto key binding requires its exact admitted signature";return {};
            }
            std::vector<unsigned> parameters;for(std::size_t i=1;i<type.children.size();++i)parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(vj_crypto_host_module, ordinal),Binding{std::move(parameters),*graph.identity(type.children[0]),vj_crypto_host_module,true});
        }
        if (const auto signature = source.host_signature({vj_crypto_host_module, static_cast<unsigned>(VJCompilerHostIdentity::CryptoBcryptVerify)})) {
            const auto& type = graph.nodes()[*signature];
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 3 ||
                graph.nodes()[type.children[0]].kind != IR_TYPE_TASK ||
                graph.nodes()[graph.nodes()[type.children[0]].children[0]].kind != IR_TYPE_I1 ||
                graph.nodes()[type.children[1]].kind != IR_TYPE_STRING || graph.nodes()[type.children[2]].kind != IR_TYPE_STRING) {
                error = "bcrypt host requires its exact String, String -> Task<bool> signature"; return {};
            }
            const auto task_word = *graph.identity(type.children[0]);
            owner->bcrypt_ = ComponentBcryptService::create(owner->program_->shapes(), owner->references_, owner->roots_, owner->tasks_, task_word, error);
            if (!owner->bcrypt_ || !owner->bcrypt_->set_wakeup(owner->wake_, error)) return {};
            owner->bindings_.emplace(binding_key(vj_crypto_host_module, static_cast<unsigned>(VJCompilerHostIdentity::CryptoBcryptVerify)),
                Binding{{*graph.identity(type.children[1]), *graph.identity(type.children[2])}, task_word, vj_crypto_host_module, false});
        }
        for (auto identity : {VJCompilerHostIdentity::CryptoSignEd25519, VJCompilerHostIdentity::CryptoVerifyEd25519,
                              VJCompilerHostIdentity::CryptoSha256Hex, VJCompilerHostIdentity::CryptoRandomToken,
                              VJCompilerHostIdentity::CryptoBase64UrlEncode, VJCompilerHostIdentity::CryptoBase64UrlDecode}) {
            const auto ordinal = static_cast<unsigned>(identity);
            const auto signature = source.host_signature({vj_crypto_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const auto expected = identity == VJCompilerHostIdentity::CryptoSignEd25519 ? 3u :
                identity == VJCompilerHostIdentity::CryptoVerifyEd25519 ? 4u : 2u;
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != expected) { error = "crypto scalar host requires its exact admitted signature"; return {}; }
            std::vector<unsigned> parameters; for (std::size_t i = 1; i < type.children.size(); ++i) parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(vj_crypto_host_module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]), vj_crypto_host_module, true});
        }
        for (auto identity : {VJCompilerHostIdentity::DatetimeFormatUtc, VJCompilerHostIdentity::DatetimeParseUtc}) {
            const auto ordinal = static_cast<unsigned>(identity); const auto signature = source.host_signature({vj_datetime_host_module, ordinal});
            if (!signature) continue; const auto& type = graph.nodes()[*signature];
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 3) { error = "date-time host requires its exact binary signature"; return {}; }
            std::vector<unsigned> parameters; for (std::size_t i = 1; i < type.children.size(); ++i) parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(vj_datetime_host_module, ordinal), Binding{std::move(parameters), *graph.identity(type.children[0]), vj_datetime_host_module, true});
        }
        if (const auto signature = source.host_signature({vj_markdown_host_module, static_cast<unsigned>(VJCompilerHostIdentity::MarkdownRenderHtml)})) {
            const auto& type = graph.nodes()[*signature]; if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 2) { error = "Markdown host requires its exact String -> String signature"; return {}; }
            owner->bindings_.emplace(binding_key(vj_markdown_host_module, static_cast<unsigned>(VJCompilerHostIdentity::MarkdownRenderHtml)),
                Binding{{*graph.identity(type.children[1])}, *graph.identity(type.children[0]), vj_markdown_host_module, true});
        }
        owner->string_operations_.resize(owner->program_->functions().size());
        // String capability identity is already part of the admitted source
        // instruction. Do not materialize every artifact operation just to
        // build this auxiliary table; the exact plan is validated when the
        // string instruction is first executed.
        for (std::size_t function = 0; function < owner->program_->functions().size(); ++function) {
            const auto& body = source.functions()[function];
            std::unique_ptr<std::vector<const Binding*>> table;
            for (std::size_t instruction = 0; instruction < body.instructions.size(); ++instruction) {
                const auto& op = body.instructions[instruction];
                const auto identity = static_cast<VJCompilerHostIdentity>(op.host_function_ordinal);
                const auto* contract = vj_compiler_host_contract(identity);
                const bool string_operation = ComponentStringContract::supports(identity) &&
                    ((contract && contract->module == op.host_module_index) ||
                     op.host_module_index == language_value_module);
                if (op.opcode != VJ_CPP_OPCODE_CALL_HOST || !string_operation)
                    continue;
                if (!table) table = std::make_unique<std::vector<const Binding*>>(body.instructions.size());
                const auto found = owner->bindings_.find(binding_key(op.host_module_index, op.host_function_ordinal));
                if (found == owner->bindings_.end() || found->second.module != op.host_module_index) {
                    error = "String operation has no exact implemented binding";
                    return {};
                }
                (*table)[instruction] = &found->second;
            }
            owner->string_operations_[function] = std::move(table);
        }
        owner->direct_operations_.resize(owner->program_->functions().size());
        for(std::size_t function=0;function<owner->program_->functions().size();++function){
            const auto& body=source.functions()[function];
            auto table=std::make_unique<std::vector<const Binding*>>(body.instructions.size());
            for(std::size_t instruction=0;instruction<body.instructions.size();++instruction){
                const auto& op=body.instructions[instruction];
                if(op.opcode!=VJ_CPP_OPCODE_CALL_HOST)continue;
                const auto found=owner->bindings_.find(binding_key(op.host_module_index,op.host_function_ordinal));
                if(found!=owner->bindings_.end())(*table)[instruction]=&found->second;
            }
            owner->direct_operations_[function]=std::move(table);
        }
        return owner;
    }
    // Native allocation effects are bound with the handler, not inferred from
    // workload input. Unknown/unimplemented handlers publish no managed entries.
    bool may_allocate(VjHostFunctionId function) const noexcept {
        const auto found=bindings_.find(binding_key(function.module_index, function.function_ordinal));
        return found!=bindings_.end() && found->second.may_allocate;
    }
    bool may_create_task(VjHostFunctionId function) const noexcept {
        const auto found=bindings_.find(binding_key(function.module_index, function.function_ordinal));
        return (function.module_index==vj_fs_async_host_module || function.module_index==vj_db_host_module ||
            (function.module_index==vj_crypto_host_module && function.function_ordinal==static_cast<unsigned>(VJCompilerHostIdentity::CryptoBcryptVerify)) ||
            function.function_ordinal==static_cast<unsigned>(VJCompilerHostIdentity::ClockSleep)) && found!=bindings_.end();
    }
    bool may_allocate(const VjCppScalarCfgInstruction& op) const noexcept {return may_allocate(VjHostFunctionId{op.host_module_index,op.host_function_ordinal});}
    bool may_create_task(const VjCppScalarCfgInstruction& op) const noexcept {return may_create_task(VjHostFunctionId{op.host_module_index,op.host_function_ordinal});}
    ComponentNativeHelperStatus admitted_ready(const ComponentOperationPlan& plan,std::string& error) const {
        error.clear();
        if (plan.kind()!=ComponentOperationPlan::Kind::String ||
            !ComponentStringContract::baseline_safe(plan.string_identity()))
            return ComponentNativeHelperStatus::Success;
        const bool due=heap_->collection_due(error);
        if(!error.empty())return ComponentNativeHelperStatus::Rejected;
        const auto available=heap_->available_entries(error);
        if(!available)return ComponentNativeHelperStatus::Rejected;
        if(due || *available==0)return ComponentNativeHelperStatus::Handoff;
        return ComponentNativeHelperStatus::Success;
    }
    bool set_native_wakeup(std::shared_ptr<NativeCompletionWake> wake,std::string& error){
        if(!idle(error))return false;wake_->set_target(std::move(wake));return true;
    }
    bool drain_native(std::string& error) {
        if(!idle(error))return false;wake_->begin_drain();
        return (!timers_ || timers_->drain(error)) && (!filesystem_ || filesystem_->drain(error)) && (!database_ || database_->drain(error)) && (!bcrypt_ || bcrypt_->drain(error));
    }
    std::optional<bool> native_pending(std::string& error) const {
        if(!idle(error))return {};auto pending=filesystem_?filesystem_->pending(error):std::optional(false);if(!pending)return {};
        auto bcrypt_pending=bcrypt_?bcrypt_->pending(error):std::optional(false);if(!bcrypt_pending)return {};
        return *pending || *bcrypt_pending || (timers_ && timers_->pending()) || (database_ && database_->pending());
    }
    std::optional<ComponentTimerService::Clock::time_point> deadline(std::string& error) const {
        if(!idle(error))return {};auto next=timers_?timers_->deadline():std::nullopt;
        if(database_){auto retry=database_->deadline();if(retry && (!next || *retry<*next))next=retry;}return next;
    }
    bool wait_native(std::string& error) {
        auto pending=native_pending(error);if(!pending)return false;
        if(!*pending){error="native wait has no pending producer or timer";return false;}
        auto next=deadline(error);if(!error.empty())return false;wake_->wait(next);return true;
    }
    bool close_native(std::string& error) {
        if(!idle(error) || (timers_ && !timers_->close(error)) || (filesystem_ && !filesystem_->close(error)) || (bcrypt_ && !bcrypt_->close(error)))return false;
        if(database_)database_->close();wake_->close();return true;
    }
    bool execute_string(const ComponentOperationPlan& plan,ComponentValueAccess& frame,std::string& error){
        error.clear();if(thread_!=std::this_thread::get_id() || busy_ || plan.function()>=program_->functions().size() ||
            plan.instruction()>=program_->functions()[plan.function()].executable->operations.size() ||
            &program_->functions()[plan.function()].executable->operations[plan.instruction()]!=&plan ||
            frame.layout().get()!=plan.frame() || frame.references().get()!=references_.get() ||
            plan.kind()!=ComponentOperationPlan::Kind::String ||
            (!plan.nonallocating() && !ComponentStringContract::baseline_safe(plan.string_identity()))){
            error="synchronous String execution requires its exact borrowed frame owner";return false;
        }
        const auto& table=string_operations_[plan.function()];
        if(!table || plan.instruction()>=table->size()){
            error="synchronous String plan lacks its exact bound handler";return false;
        }
        const auto* binding=(*table)[plan.instruction()];
        if(!binding){error="synchronous String plan lacks its exact bound handler";return false;}
        if (!ComponentString::validate_plan(*program_, plan, error)) return false;
        Busy guard(busy_);
        std::array<std::span<const std::uint64_t>,3> arguments;
        for(std::size_t i=0;i<plan.operands().size();++i){
            arguments[i]=frame.read(plan.operands()[i].value,error);if(!error.empty())return false;
        }
        std::uint64_t word=0;
        if(!ComponentString::compute(*heap_,plan.string_identity(),
            std::span(arguments).first(plan.operands().size()),binding->result_word,word,error)){
            error += " [function=" + std::to_string(plan.function()) + ", instruction=" + std::to_string(plan.instruction()) + "]";
            return false;
        }
        const std::uint64_t output[]{word};return frame.publish(plan.result(),output,error);
    }
private:
    bool validate_binding(const VjCppScalarCfgInstruction& operation,const CheckedFunctionTables& body,
        const ComponentFrameLayout& frame,const Binding& binding,std::string& error)const{
        const auto* op=&operation;const auto& ranges=frame.ranges().values;
        const auto& graph = program_->shapes()->graph();
        const bool void_result=graph.nodes()[binding.result_word-1].kind==IR_TYPE_VOID;
        const bool result_matches=void_result?op->result==UINT32_MAX:
            op->result<ranges.size() &&
                (graph.equivalent(ranges[op->result].shape,binding.result_word-1) ||
                 graph.relocatable_equivalent(ranges[op->result].shape,binding.result_word-1));
        if(op->call_argument_count!=binding.parameters.size() || !result_matches){
            error="component host operand/result differs from its frozen exact signature";return false;
        }
        for (std::size_t i = 0; i < binding.parameters.size(); ++i) {
            const auto value = body.call_arguments[op->first_call_argument + i].value;
            if (!graph.equivalent(ranges[value].shape,binding.parameters[i]-1) &&
                !graph.relocatable_equivalent(ranges[value].shape,binding.parameters[i]-1)) {
                error = "component host argument differs from its admitted shape"; return false;
            }
        }
        return true;
    }
    template<class Frame,class Publish>
    bool compute_string(const VjCppScalarCfgInstruction& op,const CheckedFunctionTables& body,const Frame& frame,
        const Binding& binding,std::string& error,Publish publish){
        std::array<std::span<const std::uint64_t>,3> arguments;
        if(binding.parameters.size()>arguments.size()){error="String host argument count is invalid";return false;}
        for(std::size_t i=0;i<binding.parameters.size();++i){arguments[i]=frame.read(body.call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;}
        std::uint64_t word=0;
        if(!ComponentString::execute(*heap_,static_cast<VJCompilerHostIdentity>(op.host_function_ordinal),
            std::span(arguments).first(binding.parameters.size()),binding.result_word,word,*references_,error))return false;
        const std::uint64_t output[]{word};return publish(std::span<const std::uint64_t>(output),error);
    }
public:
    // Owner-neutral completion for the job-owned execution path. The caller
    // has already authenticated the pending Effect and supplies the exact
    // lexical borrow. This method deliberately covers only synchronous host
    // contracts whose result can be published through that borrow; asynchronous
    // services remain explicit scheduler boundaries.
    template<class Publish,class CompleteEffect>
    bool complete_job_effect(std::uint32_t function,const VjCppScalarCfgInstruction& op,
        const CheckedFunctionTables& body,ComponentValueAccess& frame,Publish publish,
        CompleteEffect complete_effect,std::string& error){
        error.clear();
        const auto expected_body=(program_ && function<program_->functions().size())
            ? program_->executable_body(function) : nullptr;
        if(thread_!=std::this_thread::get_id() || busy_ || !program_ || !references_ ||
            function>=program_->functions().size() || !expected_body || &body!=expected_body.get() ||
            frame.layout().get()!=program_->functions()[function].executable->frame.get() ||
            frame.references().get()!=references_.get()){
            error="job host completion requires its exact admitted program, body and lexical borrow";return false;
        }
        if(op.opcode==VJ_CPP_OPCODE_HOST_FUNCTION_ID){
            if(op.result==UINT32_MAX || op.result>=frame.layout()->ranges().values.size()){
                error="job native function literal has no admitted result slot";return false;
            }
            const auto identity=ComponentNativeCallable::lookup(*program_,
                ComponentNativeCallable::encode(op.host_function_ordinal),error);
            if(!identity || identity->function.module_index!=op.host_module_index){
                if(error.empty())error="job native function literal has no admitted host identity";
                return false;
            }
            const auto shape=frame.layout()->ranges().values[op.result].shape;
            if(!program_->shapes()->graph().identity(shape) ||
                *program_->shapes()->graph().identity(shape)!=identity->signature){
                error="job native function literal differs from its admitted signature";return false;
            }
            const std::uint64_t words[]{ComponentNativeCallable::encode(op.host_function_ordinal)};
            return publish(op.result,words,error);
        }
        VjHostFunctionId host{op.host_module_index,op.host_function_ordinal};
        const Binding* admitted_binding=nullptr;
        const auto instruction=static_cast<std::size_t>(&op-body.instructions.data());
        if(op.opcode==VJ_CPP_OPCODE_CALL_HOST && function<direct_operations_.size() &&
            direct_operations_[function] && instruction<direct_operations_[function]->size())
            admitted_binding=(*direct_operations_[function])[instruction];
        if(op.opcode==VJ_CPP_OPCODE_CALL_INDIRECT){
            if(op.left==UINT32_MAX){error="job indirect host call has no callable operand";return false;}
            const auto words=frame.read(op.left,error);if(!error.empty() || words.size()!=1)return false;
            const auto native=ComponentNativeCallable::lookup(*program_,words[0],error);
            if(!native)return false;
            host=native->function;
        }else if(op.opcode!=VJ_CPP_OPCODE_CALL_HOST){
            error="job host completion requires a direct or indirect host call";return false;
        }
        auto found=bindings_.find(binding_key(host.module_index, host.function_ordinal));
        if (admitted_binding) found=bindings_.end();
        if (!admitted_binding && found == bindings_.end() && host.module_index == 1 &&
            host.function_ordinal >= static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentGet) &&
            host.function_ordinal <= static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentRemove)) {
            const auto& ranges = frame.layout()->ranges().values;
            Binding binding;
            binding.module = host.module_index;
            binding.may_allocate = host.function_ordinal != static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentSet) &&
                host.function_ordinal != static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentRemove);
            for (std::size_t i = 0; i < op.call_argument_count; ++i) {
                const auto value = body.call_arguments[op.first_call_argument + i].value;
                binding.parameters.push_back(*program_->shapes()->graph().identity(ranges[value].shape));
            }
            if (op.result != UINT32_MAX) binding.result_word = *program_->shapes()->graph().identity(ranges[op.result].shape);
            else {
                for (std::uint32_t i = 0; i < program_->shapes()->graph().nodes().size(); ++i)
                    if (program_->shapes()->graph().nodes()[i].kind == IR_TYPE_VOID) { binding.result_word = *program_->shapes()->graph().identity(i); break; }
            }
            found = bindings_.emplace(binding_key(host.module_index, host.function_ordinal), std::move(binding)).first;
        }
        if (!admitted_binding && found == bindings_.end() && host.module_index == vj_core_host_module &&
            host.function_ordinal == static_cast<unsigned>(VJCompilerHostIdentity::Assert)) {
            const auto& ranges = frame.layout()->ranges().values;
            Binding binding;
            binding.module = host.module_index;
            for (std::size_t i = 0; i < op.call_argument_count; ++i) {
                const auto value = body.call_arguments[op.first_call_argument + i].value;
                binding.parameters.push_back(*program_->shapes()->graph().identity(ranges[value].shape));
            }
            for (std::uint32_t i = 0; i < program_->shapes()->graph().nodes().size(); ++i)
                if (program_->shapes()->graph().nodes()[i].kind == IR_TYPE_VOID) {
                    binding.result_word = *program_->shapes()->graph().identity(i);
                    break;
                }
            found = bindings_.emplace(binding_key(host.module_index, host.function_ordinal), std::move(binding)).first;
        }
        if(!admitted_binding && found==bindings_.end()){
            error="job host operation has no implemented admitted handler (module="+
                std::to_string(host.module_index)+", ordinal="+std::to_string(host.function_ordinal)+")";
            return false;
        }
        if(!admitted_binding){
            if(!validate_binding(op,body,*frame.layout(),found->second,error))return false;
            admitted_binding=&found->second;
        }
        const auto& binding=*admitted_binding;
        Busy guard(busy_);
        const auto identity=static_cast<VJCompilerHostIdentity>(host.function_ordinal);
        if (host.module_index == vj_core_host_module && identity == VJCompilerHostIdentity::Assert) {
            const auto condition = frame.read(body.call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || condition.size() != 1) return false;
            if (std::bit_cast<std::int64_t>(condition[0]) == 0) {
                const auto message = frame.read(body.call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || message.size() != 1) return false;
                const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), message[0]}, error);
                if (!text) return false;
                error = text->empty() ? "assertion failed" : std::string(*text);
                return false;
            }
            return publish(op.result, std::span<const std::uint64_t>{}, error);
        }
        if (host.module_index == vj_bytes_host_module) {
            const auto read_bytes = [&](std::size_t index) -> std::optional<std::span<const std::uint8_t>> {
                const auto words = frame.read(body.call_arguments[op.first_call_argument + index].value, error);
                if (!error.empty() || words.size() != 1) return {};
                return heap_->bytes({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, error);
            };
            const auto read_string = [&](std::size_t index) -> std::optional<std::string_view> {
                const auto words = frame.read(body.call_arguments[op.first_call_argument + index].value, error);
                if (!error.empty() || words.size() != 1) return {};
                return heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, error);
            };
            if (identity == VJCompilerHostIdentity::BytesFromString) {
                const auto text = read_string(0);
                if (!text || !valid_utf8(*text)) {
                    if (error.empty()) error = "Bytes encoding requires valid UTF-8 String";
                    return false;
                }
                const auto value = heap_->make_bytes(binding.result_word,
                    {reinterpret_cast<const std::uint8_t*>(text->data()), text->size()}, error);
                return value && publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
            }
            const auto input = read_bytes(0);
            if (!input) return false;
            if (identity == VJCompilerHostIdentity::BytesLength) {
                if (input->size() > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max())) {
                    error = "Bytes length exceeds the integer range";
                    return false;
                }
                return publish(op.result, std::array<std::uint64_t, 1>{
                    std::bit_cast<std::uint64_t>(static_cast<std::int64_t>(input->size()))}, error);
            }
            if (identity == VJCompilerHostIdentity::BytesByteAt) {
                const auto index_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || index_words.size() != 1) return false;
                const auto index = std::bit_cast<std::int64_t>(index_words[0]);
                auto output = ValueConstruction::create(program_->shapes(), roots_, binding.result_word, error);
                if (!output) return false;
                const auto shape = binding.result_word - 1;
                const auto optional = component_optional_layout(*program_->shapes(), shape, error);
                if (!optional) return false;
                std::vector<std::uint64_t> words(program_->shapes()->layouts()[shape].words, 0);
                if (index >= 0 && static_cast<std::uint64_t>(index) < input->size()) {
                    words[0] = optional->present;
                    words[optional->payload_offset] = static_cast<std::uint64_t>((*input)[static_cast<std::size_t>(index)]);
                }
                if (!output->write({}, words, error)) return false;
                return output->borrow([&](auto result_words, std::string& detail) {
                    return publish(op.result, result_words, detail);
                }, error);
            }
            if (identity == VJCompilerHostIdentity::BytesSlice) {
                const auto start_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || start_words.size() != 1) return false;
                const auto end_words = frame.read(body.call_arguments[op.first_call_argument + 2].value, error);
                if (!error.empty() || end_words.size() != 1) return false;
                const auto start = std::bit_cast<std::int64_t>(start_words[0]);
                const auto end = std::bit_cast<std::int64_t>(end_words[0]);
                if (start < 0 || end < start || static_cast<std::uint64_t>(end) > input->size()) {
                    error = "Bytes slice requires a valid half-open integer range";
                    return false;
                }
                const auto value = heap_->make_bytes(binding.result_word,
                    input->subspan(static_cast<std::size_t>(start), static_cast<std::size_t>(end - start)), error);
                return value && publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
            }
            const auto second_bytes = identity == VJCompilerHostIdentity::BytesContainsAsciiIgnoreCase
                ? std::optional<std::span<const std::uint8_t>>{}
                : read_bytes(1);
            std::span<const std::uint8_t> needle;
            bool ignore_case = false;
            if (identity == VJCompilerHostIdentity::BytesContainsAsciiIgnoreCase) {
                const auto text = read_string(1);
                if (!text) return false;
                needle = {reinterpret_cast<const std::uint8_t*>(text->data()), text->size()};
                if (std::any_of(needle.begin(), needle.end(), [](std::uint8_t byte) { return byte > 127; })) {
                    error = "Bytes ASCII search requires an ASCII needle";
                    return false;
                }
                ignore_case = true;
            } else {
                if (!second_bytes) return false;
                needle = *second_bytes;
            }
            const bool result = identity == VJCompilerHostIdentity::BytesStartsWith
                ? needle.size() <= input->size() && std::equal(needle.begin(), needle.end(), input->begin())
                : bytes_contains(*input, needle, ignore_case);
            return publish(op.result, std::array<std::uint64_t, 1>{result ? 1U : 0U}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoRandomToken) {
            const auto input = frame.read(body.call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1 || binding.parameters.size() != 1) return false;
            const auto size = std::bit_cast<std::int64_t>(input[0]);
            if (size < 0 || size > 1024 * 1024) { error = "Random token entropy must be between 0 and 1048576 bytes"; return false; }
            static const int initialized = sodium_init(); if (initialized < 0) { error = "libsodium initialization failed"; return false; }
            std::vector<unsigned char> bytes(static_cast<std::size_t>(size)); if (!bytes.empty()) randombytes_buf(bytes.data(), bytes.size());
            const auto length = sodium_base64_encoded_len(bytes.size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            std::string encoded(length, '\0'); sodium_bin2base64(encoded.data(), encoded.size(), bytes.data(), bytes.size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            auto value = heap_->make_string(binding.result_word, std::string_view(encoded.data(), encoded.size() - 1), error);
            if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoSha256Hex) {
            const auto input = frame.read(body.call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return false;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error); if (!text) return false;
            static const int initialized = sodium_init(); if (initialized < 0) { error = "libsodium initialization failed"; return false; }
            std::array<unsigned char, crypto_hash_sha256_BYTES> digest{}; crypto_hash_sha256(digest.data(), reinterpret_cast<const unsigned char*>(text->data()), text->size());
            std::array<char, crypto_hash_sha256_BYTES * 2 + 1> hex{}; sodium_bin2hex(hex.data(), hex.size(), digest.data(), digest.size());
            auto value = heap_->make_string(binding.result_word, std::string_view(hex.data(), hex.size() - 1), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoBase64UrlEncode) {
            const auto input = frame.read(body.call_arguments[op.first_call_argument].value, error); if (!error.empty() || input.size() != 1) return false;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error); if (!text) return false;
            static const int initialized = sodium_init(); if (initialized < 0) { error = "libsodium initialization failed"; return false; }
            const auto length = sodium_base64_encoded_len(text->size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING); std::string encoded(length, '\0');
            sodium_bin2base64(encoded.data(), encoded.size(), reinterpret_cast<const unsigned char*>(text->data()), text->size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            auto value = heap_->make_string(binding.result_word, std::string_view(encoded.data(), encoded.size() - 1), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoSignEd25519) {
            const auto key_words = frame.read(body.call_arguments[op.first_call_argument].value, error); if (!error.empty() || key_words.empty()) return false;
            const auto message_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error); if (!error.empty() || message_words.size() != 1) return false;
            const auto key_shape = binding.parameters[0]; auto resource = heap_->resource({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, key_shape, error); if (!resource) return false;
            auto key = std::dynamic_pointer_cast<Ed25519KeyResource>(resource); if (!key) { error = "Ed25519 signing key resource is invalid"; return false; }
            const auto message = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), message_words[0]}, error); if (!message) return false;
            std::array<unsigned char, crypto_sign_BYTES> signature{}; if (crypto_sign_detached(signature.data(), nullptr, reinterpret_cast<const unsigned char*>(message->data()), message->size(), key->secret_key.bytes.data()) != 0) { error = "Ed25519 signing failed"; return false; }
            std::array<char, 87> encoded{}; sodium_bin2base64(encoded.data(), encoded.size(), signature.data(), signature.size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            auto value = heap_->make_string(binding.result_word, std::string_view(encoded.data(), 86), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoBase64UrlDecode) {
            const auto input = frame.read(body.call_arguments[op.first_call_argument].value, error); if (!error.empty() || input.size() != 1) return false;
            const auto encoded = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error); if (!encoded) return false;
            const auto shape = binding.result_word - 1; const auto optional = component_optional_layout(*program_->shapes(), shape, error); if (!optional) return false;
            std::vector<std::uint64_t> words(program_->shapes()->layouts()[shape].words, 0); std::string decoded(encoded->size(), '\0'); std::size_t length = 0; const char* end = nullptr;
            const auto status = sodium_base642bin(reinterpret_cast<unsigned char*>(decoded.data()), decoded.size(), encoded->data(), encoded->size(), nullptr, &length, &end, sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            if (status == 0 && end == encoded->data() + encoded->size() && valid_utf8(std::string_view(decoded.data(), length))) {
                const auto child_word = program_->shapes()->graph().identity(program_->shapes()->graph().nodes()[shape].children[optional->child]);
                auto value = heap_->make_string(*child_word, std::string_view(decoded.data(), length), error); if (!value) return false;
                words[0] = optional->present; words[optional->payload_offset] = value->payload;
            }
            auto output = ValueConstruction::create(program_->shapes(), roots_, binding.result_word, error); if (!output || !output->write({}, words, error)) return false;
            return output->borrow([&](auto result_words, std::string& detail) { return publish(op.result, result_words, detail); }, error);
        }
        if (host.module_index == vj_markdown_host_module && identity == VJCompilerHostIdentity::MarkdownRenderHtml) {
            const auto input = frame.read(body.call_arguments[op.first_call_argument].value, error); if (!error.empty() || input.size() != 1) return false;
            const auto source = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error); if (!source) return false;
            static std::once_flag registration; std::call_once(registration, [] { cmark_gfm_core_extensions_ensure_registered(); });
            constexpr auto options = CMARK_OPT_DEFAULT | CMARK_OPT_VALIDATE_UTF8;
            std::unique_ptr<cmark_parser, decltype(&cmark_parser_free)> parser(cmark_parser_new(options), cmark_parser_free); if (!parser) { error = "Cannot allocate Markdown parser"; return false; }
            for (const auto* name : {"table", "strikethrough", "autolink", "tagfilter", "tasklist"}) { auto* extension = cmark_find_syntax_extension(name); if (!extension || !cmark_parser_attach_syntax_extension(parser.get(), extension)) { error = "Cannot attach required Markdown extension"; return false; } }
            cmark_parser_feed(parser.get(), source->data(), source->size()); std::unique_ptr<cmark_node, decltype(&cmark_node_free)> document(cmark_parser_finish(parser.get()), cmark_node_free); if (!document) { error = "Markdown parse failed"; return false; }
            auto* allocator = cmark_get_default_mem_allocator(); const auto release = [allocator](char* output) { if (output) allocator->free(output); };
            std::unique_ptr<char, decltype(release)> html(cmark_render_html_with_mem(document.get(), options, cmark_parser_get_syntax_extensions(parser.get()), allocator), release); if (!html) { error = "Markdown rendering failed"; return false; }
            auto value = heap_->make_string(binding.result_word, html.get(), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoVerifyEd25519) {
            const auto key_words = frame.read(body.call_arguments[op.first_call_argument].value, error); if (!error.empty() || key_words.empty()) return false;
            const auto message_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error); if (!error.empty() || message_words.size() != 1) return false;
            const auto encoded_words = frame.read(body.call_arguments[op.first_call_argument + 2].value, error); if (!error.empty() || encoded_words.size() != 1) return false;
            auto resource = heap_->resource({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, binding.parameters[0], error); if (!resource) return false;
            auto key = std::dynamic_pointer_cast<Ed25519KeyResource>(resource); if (!key) { error = "Ed25519 verification key resource is invalid"; return false; }
            const auto message = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), message_words[0]}, error); if (!message) return false;
            const auto encoded = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), encoded_words[0]}, error); if (!encoded) return false;
            std::array<unsigned char, crypto_sign_BYTES> signature{}; std::size_t written = 0; const char* end = nullptr;
            bool valid = encoded->size() == 86 && sodium_base642bin(signature.data(), signature.size(), encoded->data(), encoded->size(), nullptr, &written, &end, sodium_base64_VARIANT_URLSAFE_NO_PADDING) == 0 && written == signature.size() && end == encoded->data() + encoded->size();
            if (valid) valid = crypto_sign_verify_detached(signature.data(), reinterpret_cast<const unsigned char*>(message->data()), message->size(), key->public_key.data()) == 0;
            return publish(op.result, std::array<std::uint64_t, 1>{valid ? 1u : 0u}, error);
        }
        if (host.module_index == vj_datetime_host_module && identity == VJCompilerHostIdentity::DatetimeFormatUtc) {
            const auto timestamp = frame.read(body.call_arguments[op.first_call_argument].value, error); if (!error.empty() || timestamp.size() != 1) return false;
            const auto format_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error); if (!error.empty() || format_words.size() != 1) return false;
            const auto format = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), format_words[0]}, error); if (!format) return false;
            std::tm calendar{}; const auto seconds = std::bit_cast<std::int64_t>(timestamp[0]); const auto instant = static_cast<std::time_t>(seconds);
            if (!gmtime_r(&instant, &calendar)) { error = "UTC date-time conversion failed"; return false; }
            std::vector<char> buffer(128); std::size_t length = 0;
            for (;;) { length = std::strftime(buffer.data(), buffer.size(), std::string(*format).c_str(), &calendar); if (length || buffer.size() >= 65536) break; buffer.resize(buffer.size() * 2); }
            if (!length) { error = "UTC date-time format is invalid or exceeds the output limit"; return false; }
            auto value = heap_->make_string(binding.result_word, std::string_view(buffer.data(), length), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoBcryptVerify) {
            if (!bcrypt_ || binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "job bcrypt host has no admitted async owner"; return false;
            }
            const auto password_words = frame.read(body.call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || password_words.size() != 1) return false;
            const auto hash_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || hash_words.size() != 1) return false;
            const auto password = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), password_words[0]}, error);
            if (!password) return false;
            const auto hash = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), hash_words[0]}, error);
            if (!hash) return false;
            auto task = bcrypt_->submit(*password, *hash, error);
            if (!task) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{task->payload}, error);
        }
        if (host.module_index == integer_runtime_module) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "job integer host requires two admitted Int operands";
                return false;
            }
            const auto left_words = frame.read(body.call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || left_words.size() != 1) return false;
            const auto right_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || right_words.size() != 1) return false;
            const auto left = std::bit_cast<std::int64_t>(left_words[0]);
            const auto right = std::bit_cast<std::int64_t>(right_words[0]);
            if (right == 0) { error = "Division by zero"; return false; }
            const auto operation = static_cast<IntegerOperation>(host.function_ordinal);
            if (operation != IntegerOperation::Divide && operation != IntegerOperation::Remainder) {
                error = "unsupported integer host operation";
                return false;
            }
            const auto answer = left == std::numeric_limits<std::int64_t>::min() && right == -1
                ? (operation == IntegerOperation::Divide ? left : 0)
                : (operation == IntegerOperation::Divide ? left / right : left % right);
            return publish(op.result, std::array<std::uint64_t, 1>{std::bit_cast<std::uint64_t>(answer)}, error);
        }
        if(identity==VJCompilerHostIdentity::FsEntryDirectory ||
            identity==VJCompilerHostIdentity::FsCurrentDirectory){
            const auto& text=identity==VJCompilerHostIdentity::FsEntryDirectory
                ? directories_->first : directories_->second;
            auto value=heap_->make_string(binding.result_word,text,error);
            if(!value)return false;
            return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
        }
        if(host.module_index==vj_fs_host_module){
            const auto path_words=frame.read(body.call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            const auto path=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),path_words[0]},error);if(!path)return false;
            NativeFilesystemOperation operation;
            switch(identity){
            case VJCompilerHostIdentity::FsAbsolutePath: operation=NativeFilesystemOperation::AbsolutePath;break;
            case VJCompilerHostIdentity::FsCanonicalize: operation=NativeFilesystemOperation::Canonicalize;break;
            case VJCompilerHostIdentity::FsExists: operation=NativeFilesystemOperation::Exists;break;
            case VJCompilerHostIdentity::FsIsFile: operation=NativeFilesystemOperation::IsFile;break;
            case VJCompilerHostIdentity::FsIsDirectory: operation=NativeFilesystemOperation::IsDirectory;break;
            case VJCompilerHostIdentity::FsCreateDirectory: operation=NativeFilesystemOperation::CreateDirectory;break;
            case VJCompilerHostIdentity::FsRemoveFile: operation=NativeFilesystemOperation::RemoveFile;break;
            default: error="unsupported synchronous filesystem operation";return false;
            }
            const auto* cwd=current_directory(error);
            if(!cwd)return false;
            const auto native=native_filesystem_call(operation,std::filesystem::path(*cwd),*path);
            if(const auto* failure=std::get_if<std::error_code>(&native)){error=failure->message();return false;}
            if(const auto* text=std::get_if<std::string>(&native)){
                auto value=heap_->make_string(binding.result_word,*text,error);if(!value)return false;
                return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
            }
            if(const auto* boolean=std::get_if<bool>(&native))
                return publish(op.result,std::array<std::uint64_t,1>{static_cast<std::uint64_t>(*boolean)},error);
            error="filesystem operation returned an unsupported native result";return false;
        }
        if(host.module_index==vj_http_host_module && identity==VJCompilerHostIdentity::HttpRateLimitConsume){
            if(binding.parameters.size()!=4 || binding.result_word!=rate_limit_result_word_){
                error="job HTTP rate-limit host has an invalid admitted signature";return false;
            }
            const auto read_string=[&](std::size_t index)->std::optional<std::string_view>{
                const auto words=frame.read(body.call_arguments[op.first_call_argument+index].value,error);
                if(!error.empty() || words.size()!=1)return {};
                return heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),words[0]},error);
            };
            const auto scope=read_string(0);if(!scope)return false;
            const auto remote=read_string(1);if(!remote)return false;
            const auto window_words=frame.read(body.call_arguments[op.first_call_argument+2].value,error);
            if(!error.empty() || window_words.size()!=1)return false;
            const auto maximum_words=frame.read(body.call_arguments[op.first_call_argument+3].value,error);
            if(!error.empty() || maximum_words.size()!=1)return false;
            auto prepared=rate_limits_.prepare_consume(*scope,*remote,
                std::bit_cast<std::int64_t>(window_words[0]),
                std::bit_cast<std::int64_t>(maximum_words[0]),error);
            if(!prepared)return false;
            const auto shape=binding.result_word-1;
            const auto& node=program_->shapes()->graph().nodes()[shape];
            const auto& layout=program_->shapes()->layouts()[shape];
            if(layout.kind!=ValueLayoutKind::Record || node.children.size()!=3 || layout.words==0){
                error="job HTTP rate-limit host lacks its canonical decision layout";return false;
            }
            std::vector<std::uint64_t> words(layout.words,0);
            const auto& decision=prepared->decision();
            words[layout.child_offsets[0]]=decision.allowed?1u:0u;
            words[layout.child_offsets[1]]=std::bit_cast<std::uint64_t>(decision.remaining);
            words[layout.child_offsets[2]]=std::bit_cast<std::uint64_t>(decision.retry_after_milliseconds);
            if(!publish(op.result,words,error))return false;
            prepared->commit();return true;
        }
        if (host.module_index == vj_http_router_host_module &&
            identity == VJCompilerHostIdentity::HttpRouteCompile) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "job route compilation requires two admitted String arrays";
                return false;
            }
            const auto method_words = frame.read(body.call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || method_words.size() != 1) return false;
            const auto pattern_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || pattern_words.size() != 1) return false;
            const VjValue methods{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), method_words[0]};
            const VjValue patterns{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), pattern_words[0]};
            const auto method_count = heap_->array_count(methods, error);
            if (!method_count) return false;
            const auto pattern_count = heap_->array_count(patterns, error);
            if (!pattern_count || *method_count != *pattern_count) {
                if (error.empty()) error = "route method/pattern counts mismatch";
                return false;
            }
            std::vector<HttpRoutePattern> routes;
            routes.reserve(*method_count);
            for (std::size_t i = 0; i < *method_count; ++i) {
                const auto method_element = heap_->array_element(methods, i, error);
                if (!method_element || method_element->size() != 1) return false;
                const auto pattern_element = heap_->array_element(patterns, i, error);
                if (!pattern_element || pattern_element->size() != 1) return false;
                const auto method = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), (*method_element)[0]}, error);
                if (!method) return false;
                const auto pattern = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), (*pattern_element)[0]}, error);
                if (!pattern) return false;
                routes.push_back({std::string(*method), std::string(*pattern)});
            }
            auto resource = std::make_shared<HttpRouteIndexResource>(routes);
            const auto value = heap_->make_resource(binding.result_word, std::move(resource), error);
            if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_http_router_host_module &&
            identity == VJCompilerHostIdentity::HttpRouteMatch) {
            if (binding.parameters.size() != 3 || op.call_argument_count != 3) {
                error = "job route matching requires an index, method and path";
                return false;
            }
            const auto index_words = frame.read(body.call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || index_words.size() != 1) return false;
            const auto method_words = frame.read(body.call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || method_words.size() != 1) return false;
            const auto path_words = frame.read(body.call_arguments[op.first_call_argument + 2].value, error);
            if (!error.empty() || path_words.size() != 1) return false;
            const VjValue index_value{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), index_words[0]};
            const auto native = heap_->resource(index_value, binding.parameters[0], error);
            if (!native) return false;
            const auto resource = std::dynamic_pointer_cast<HttpRouteIndexResource>(native);
            if (!resource) { error = "route matching resource has the wrong native kind"; return false; }
            const auto method = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), method_words[0]}, error);
            if (!method) return false;
            const auto path = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), path_words[0]}, error);
            if (!path) return false;
            const auto selected = resource->index().match(*method, *path, route_scratch_);
            const auto result = selected ? static_cast<std::int64_t>(*selected) : std::int64_t{-1};
            return publish(op.result, std::array<std::uint64_t, 1>{std::bit_cast<std::uint64_t>(result)}, error);
        }
        if(host.module_index==vj_url_host_module && identity==VJCompilerHostIdentity::UrlParseQueryPairs){
            const auto input=frame.read(body.call_arguments[op.first_call_argument].value,error);
            if(!error.empty() || input.size()!=1)return false;
            const auto text=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),input[0]},error);if(!text)return false;
            if(!valid_utf8(*text)){error="job URL query input requires valid UTF-8";return false;}
            const auto outer=binding.result_word-1;
            const auto& outer_node=program_->shapes()->graph().nodes()[outer];
            if(outer_node.kind!=IR_TYPE_ARRAY || outer_node.children.size()!=1){error="job URL query result lacks its outer array shape";return false;}
            const auto pair=program_->shapes()->graph().identity(outer_node.children[0]);
            if(!pair){error="job URL query result lacks its pair shape";return false;}
            const auto& pair_node=program_->shapes()->graph().nodes()[*pair-1];
            if(pair_node.kind!=IR_TYPE_ARRAY || pair_node.children.size()!=1 ||
                program_->shapes()->graph().nodes()[pair_node.children[0]].kind!=IR_TYPE_STRING){
                error="job URL query result lacks its String-pair shape";return false;
            }
            const auto element=program_->shapes()->graph().identity(pair_node.children[0]);if(!element)return false;
            std::vector<std::uint64_t> pairs;
            std::string_view query=*text;if(query.starts_with('?'))query.remove_prefix(1);
            while(!query.empty()){
                const auto ampersand=query.find('&');const auto item=query.substr(0,ampersand);
                if(!item.empty()){
                    const auto equal=item.find('=');const auto name=item.substr(0,equal);
                    const auto content=equal==std::string_view::npos?std::string_view{}:item.substr(equal+1);
                    const auto decoded_name=url_detail::replacement_utf8(*url_detail::percent_decode(name,true));
                    const auto decoded_content=url_detail::replacement_utf8(*url_detail::percent_decode(content,true));
                    auto key=heap_->make_string(*element,decoded_name,error);if(!key)return false;
                    auto value=heap_->make_string(*element,decoded_content,error);if(!value)return false;
                    const std::uint64_t fields[]{key->payload,value->payload};
                    auto pair_value=heap_->make_array(*pair,2,fields,error);if(!pair_value)return false;
                    pairs.push_back(pair_value->payload);
                }
                if(ampersand==std::string_view::npos)break;query.remove_prefix(ampersand+1);
            }
            auto result=heap_->make_array_owned(binding.result_word,pairs.size(),std::move(pairs),error);if(!result)return false;
            return publish(op.result,std::array<std::uint64_t,1>{result->payload},error);
        }
        if(host.module_index==vj_url_host_module &&
            identity==VJCompilerHostIdentity::UrlDecodePathSegment){
            if(binding.parameters.size()!=1 || binding.result_word==0 ||
                program_->shapes()->graph().nodes()[binding.result_word-1].kind!=IR_TYPE_NULLABLE){
                error="job URL path decode has an invalid admitted nullable String contract";return false;
            }
            const auto input=frame.read(body.call_arguments[op.first_call_argument].value,error);
            if(!error.empty() || input.size()!=1)return false;
            const auto text=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),input[0]},error);
            if(!text)return false;
            const auto decoded=url_detail::percent_decode(*text,false);
            auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);
            if(!output)return false;
            const auto shape=binding.result_word-1;
            const auto optional=component_optional_layout(*program_->shapes(),shape,error);
            if(!optional)return false;
            std::vector<std::uint64_t> words(program_->shapes()->layouts()[shape].words,0);
            if(decoded && valid_utf8(*decoded)){
                const auto child_word=program_->shapes()->graph().identity(
                    program_->shapes()->graph().nodes()[shape].children[optional->child]);
                if(!child_word){error="job URL path decode lacks a canonical String child";return false;}
                const auto value=heap_->make_string(*child_word,*decoded,error);if(!value)return false;
                words[0]=optional->present;
                words[optional->payload_offset]=value->payload;
            }
            if(!output->write({},words,error))return false;
            return output->borrow([&](auto value_words,std::string& detail){
                return publish(op.result,value_words,detail);
            },error);
        }
        if(host.module_index==vj_crypto_host_module && identity==VJCompilerHostIdentity::CryptoEd25519KeypairHex){
            auto generated=ed25519_keypair_hex(error);if(!generated)return false;
            auto value=heap_->make_string(binding.result_word,*generated,error);if(!value)return false;
            sodium_memzero(generated->data(),generated->size());
            return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
        }
        if(host.module_index==vj_crypto_host_module && identity==VJCompilerHostIdentity::CryptoUuid){
            if(!binding.parameters.empty() ||
                program_->shapes()->graph().nodes()[binding.result_word-1].kind!=IR_TYPE_STRING){
                error="job crypto UUID host has an invalid admitted signature";return false;
            }
            static const int initialized=sodium_init();if(initialized<0){error="libsodium initialization failed";return false;}
            std::array<unsigned char,16> bytes{};randombytes_buf(bytes.data(),bytes.size());
            bytes[6]=static_cast<unsigned char>((bytes[6]&0x0f)|0x40);
            bytes[8]=static_cast<unsigned char>((bytes[8]&0x3f)|0x80);
            constexpr char hex[]="0123456789abcdef";std::array<char,36> text{};std::size_t output=0;
            for(std::size_t i=0;i<bytes.size();++i){
                if(i==4||i==6||i==8||i==10)text[output++]='-';
                text[output++]=hex[bytes[i]>>4];text[output++]=hex[bytes[i]&0x0f];
            }
            auto value=heap_->make_string(binding.result_word,std::string_view(text.data(),text.size()),error);
            if(!value)return false;
            return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
        }
        if(host.module_index==vj_crypto_host_module &&
            (identity==VJCompilerHostIdentity::CryptoLoadSigningKey || identity==VJCompilerHostIdentity::CryptoLoadVerificationKey)){
            const bool signing=identity==VJCompilerHostIdentity::CryptoLoadSigningKey;
            std::array<std::string_view,2> texts{};
            for(std::size_t i=0;i<(signing?2u:1u);++i){
                const auto words=frame.read(body.call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;
                const auto text=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),words[0]},error);if(!text)return false;texts[i]=*text;
            }
            static const int initialized=sodium_init();if(initialized<0){error="libsodium initialization failed";return false;}
            auto key=std::make_shared<Ed25519KeyResource>(signing);
            if(!decode_key_hex(texts[signing?1:0],key->public_key)){error="Invalid Ed25519 public key hex";return false;}
            if(signing){
                std::array<unsigned char,crypto_sign_PUBLICKEYBYTES> derived{};
                if (texts[0].size() == crypto_sign_SEEDBYTES * 2) {
                    std::array<unsigned char,crypto_sign_SEEDBYTES> seed{};
                    if (!decode_key_hex(texts[0],seed) || crypto_sign_seed_keypair(derived.data(),key->secret_key.bytes.data(),seed.data()) != 0) {
                        error="Invalid Ed25519 seed or public key mismatch"; return false;
                    }
                    sodium_memzero(seed.data(),seed.size());
                } else if (texts[0].size() == crypto_sign_SECRETKEYBYTES * 2) {
                    std::size_t written = 0; const char* end = nullptr;
                    if (sodium_hex2bin(key->secret_key.bytes.data(), key->secret_key.bytes.size(), texts[0].data(), texts[0].size(), nullptr, &written, &end) != 0 ||
                        written != key->secret_key.bytes.size() || end != texts[0].data() + texts[0].size()) {
                        error="Invalid Ed25519 secret key hex"; return false;
                    }
                    std::copy_n(key->secret_key.bytes.data() + crypto_sign_SEEDBYTES,
                        crypto_sign_PUBLICKEYBYTES, derived.data());
                } else {
                    error="Invalid Ed25519 seed or secret key length"; return false;
                }
                if (sodium_memcmp(derived.data(),key->public_key.data(),derived.size()) != 0) {
                    error="Invalid Ed25519 seed or public key mismatch"; return false;
                }
            }
            auto value=heap_->make_resource(binding.result_word,std::move(key),error);if(!value)return false;
            return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
        }
        if(identity==VJCompilerHostIdentity::WriteStdout){
            if(binding.parameters.size()!=1){error="job stdout host has an invalid admitted arity";return false;}
            const auto words=frame.read(body.call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            const auto bytes=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),words[0]},error);if(!bytes)return false;
            return complete_effect([&](std::string& detail){return native_write_stdout(output_,*bytes,detail);},error);
        }
        if(host.module_index==vj_clock_host_module){
            if(identity==VJCompilerHostIdentity::ClockSleep){
                if(!timers_ || !tasks_){error="job clock host has no admitted timer owner";return false;}
                const auto delay=frame.read(body.call_arguments[op.first_call_argument].value,error);
                if(!error.empty() || delay.size()!=1)return false;
                auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);
                if(!output)return false;
                if(!timers_->publish(std::bit_cast<std::int64_t>(delay[0]),*output,error))return false;
                return output->borrow([&](auto words,std::string& detail){return publish(op.result,words,detail);},error);
            }
            const auto value=native_clock_read(identity);if(!value){error="unimplemented clock read";return false;}
            const std::uint64_t words[]{std::bit_cast<std::uint64_t>(*value)};
            return publish(op.result,std::span<const std::uint64_t>(words),error);
        }
        if(host.module_index==vj_gc_host_module){
            if(identity==VJCompilerHostIdentity::GcMetric){
                if(op.call_argument_count!=1){error="GC metric requires one integer argument";return false;}
                const auto words=frame.read(body.call_arguments[op.first_call_argument].value,error);
                if(!error.empty() || words.size()!=1)return false;
                const auto metric=std::bit_cast<std::int64_t>(words[0]);
                const auto value=(metric>=1 && metric<=21) ? std::int64_t{0} : std::int64_t{-1};
                return publish(op.result,std::array<std::uint64_t,1>{std::bit_cast<std::uint64_t>(value)},error);
            }
            if(identity==VJCompilerHostIdentity::GcExportReport){
                if(op.call_argument_count!=0){error="GC export report takes no arguments";return false;}
                constexpr std::string_view report =
                    "{\"schema\":\"vj.gc.diagnostic.v1\",\"heapBytes\":0,\"peakHeapBytes\":0,\"liveObjects\":0,\"totalAllocatedBytes\":0,\"totalFreedBytes\":0,\"objectsAllocated\":0,\"objectsFreed\":0,\"gcCycles\":0,\"totalGcTimeUs\":0,\"lastGcTimeUs\":0,\"incrementalSteps\":0,\"incrementalCycles\":0,\"totalIncrementalTimeUs\":0,\"isCollecting\":false,\"allocationRateBytesPerSec\":0,\"rootCount\":0,\"rootStackCount\":0,\"rootGlobalCount\":0,\"rootTempCount\":0,\"rootReturnedCount\":0,\"finalizersInvoked\":0}";
                auto result=heap_->make_string(binding.result_word,report,error);
                if(!result)return false;
                return publish(op.result,std::array<std::uint64_t,1>{result->payload},error);
            }
        }
        if(host.module_index==vj_fs_async_host_module){
            if(!tasks_ || !filesystem_task_word_){error="job filesystem host has no admitted Task owner";return false;}
            const auto path_words=frame.read(body.call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            const auto path=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),path_words[0]},error);if(!path)return false;
            std::span<const std::uint8_t> bytes;
            if(binding.parameters.size()==2){
                const auto data=frame.read(body.call_arguments[op.first_call_argument+1].value,error);if(!error.empty())return false;
                const auto view=heap_->bytes({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),data[0]},error);if(!view)return false;bytes=*view;
            }
            if(!filesystem_){
                filesystem_=ComponentFilesystemService::create(program_->shapes(),references_,roots_,tasks_,filesystem_task_word_,error);
                if(!filesystem_ || !filesystem_->set_wakeup(wake_,error))return false;
            }
            const auto task=filesystem_->submit(identity,*path,bytes,error);if(!task)return false;
            return publish(op.result,std::array<std::uint64_t,1>{task->payload},error);
        }
        if(host.module_index==vj_db_host_module){
            if(!database_){error="job database host has no admitted database capability";return false;}
            std::array<std::span<const std::uint64_t>,3> arguments;
            if(binding.parameters.size()>arguments.size()){error="job database argument count is invalid";return false;}
            for(std::size_t i=0;i<binding.parameters.size();++i){
                arguments[i]=frame.read(body.call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;
            }
            auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);if(!output)return false;
            const auto& graph=program_->shapes()->graph();
            if(identity==VJCompilerHostIdentity::DbQuerySync){
                if(!database_->query_sync(identity,std::span(arguments).first(binding.parameters.size()),*output,error))return false;
            }else if(!database_->submit(identity,std::span(arguments).first(binding.parameters.size()),*output,error))return false;
            if(graph.nodes()[binding.result_word-1].kind==IR_TYPE_VOID)return true;
            return output->borrow([&](auto words,std::string& detail){return publish(op.result,words,detail);},error);
        }
        if(ComponentProcessEnvironment::supports(identity)){
            if(!environment_){error="job environment host has no captured process snapshot";return false;}
            std::array<std::span<const std::uint64_t>,3> arguments;
            if(binding.parameters.size()>arguments.size()){error="job environment argument count is invalid";return false;}
            for(std::size_t i=0;i<binding.parameters.size();++i){
                arguments[i]=frame.read(body.call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;
            }
            const auto& graph=program_->shapes()->graph();
            const bool void_result=graph.nodes()[binding.result_word-1].kind==IR_TYPE_VOID;
            auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);if(!output)return false;
            if(!environment_->execute(identity,std::span(arguments).first(binding.parameters.size()),binding.result_word,*output,error))return false;
            if(void_result)return true;
            return output->borrow([&](auto words,std::string& detail){return publish(op.result,words,detail);},error);
        }
        if(identity==VJCompilerHostIdentity::JsonStringifyValue ||
            identity==VJCompilerHostIdentity::JsonParseValue ||
            identity==VJCompilerHostIdentity::JsonIsValid){
            if(op.call_argument_count!=1 ||
                (identity!=VJCompilerHostIdentity::JsonIsValid && !json_)){
                error="job JSON host requires its bound unary codec";return false;
            }
            const auto input=frame.read(body.call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            if(identity==VJCompilerHostIdentity::JsonStringifyValue){
                std::string encoded;if(!json_->stringify(input,encoded,error))return false;
                auto value=heap_->make_string(binding.result_word,encoded,error);if(!value)return false;
                return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
            }
            const auto text=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),input[0]},error);if(!text)return false;
            if(identity==VJCompilerHostIdentity::JsonIsValid){
                bool valid=false;if(!ComponentJson::is_valid(*text,valid,error))return false;
                return publish(op.result,std::array<std::uint64_t,1>{static_cast<std::uint64_t>(valid)},error);
            }
            auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);if(!output)return false;
            if(!json_->parse(*text,*output,error))return false;
            return output->borrow([&](auto words,std::string& detail){return publish(op.result,words,detail);},error);
        }
        if(ComponentString::supports(identity)){
            return compute_string(op,body,frame,binding,error,
                [&](auto output,std::string& detail){return publish(op.result,output,detail);});
        }
        error="job host completion has no owner-neutral synchronous handler for host ordinal " +
            std::to_string(op.host_function_ordinal);
        return false;
    }
public:

};

} // namespace vj::engine::cpp
