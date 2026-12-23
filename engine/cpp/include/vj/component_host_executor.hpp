#pragma once
#include "vj/thread_identity.hpp"
#include "vj/component_process_environment.hpp"
#include "vj/component_timer_service.hpp"
#include "vj/native_clock.hpp"
#include "vj/datetime_host.hpp"

#include "vj/component_string.hpp"
#include "vj/component_callable_name.hpp"
#include "vj/bytes_runtime.hpp"
#include "vj/component_native_callable.hpp"
#include "vj/url_runtime.hpp"

#include "vj/component_json.hpp"
#include "vj/component_json_object.hpp"
#include "yyjson.h"
#include "vj/component_regexp.hpp"
#include "vj/component_value_access.hpp"
#include "vj/component_filesystem_service.hpp"
#include "vj/component_child_process_task_bridge.hpp"
#include "vj/native_filesystem.hpp"
#include "vj/crypto_primitives.hpp"
#include "vj/crypto_sodium_init.hpp"
#include "vj/crypto_host.hpp"
#include "vj/crypto_scalar_host.hpp"
#include "vj/entity_decoding.hpp"
#include "vj/text_decoding.hpp"
#include "vj/crypto_uuid.hpp"
#include "vj/http_rate_limit.hpp"
#include "vj/component_http_server_registry.hpp"
#include "vj/http_route_index_values.hpp"
#include "vj/component_database_service.hpp"
#include "vj/component_bcrypt_service.hpp"
#include "vj/integer_runtime.hpp"
#include "vj/native_host_wake.hpp"
#include "vj/native_stdout.hpp"
#include "vj/component_inline_host.hpp"
#include "vj/checked_optimized_generation.hpp"
#include "vj/component_candidate_cancellation.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include <bit>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <array>
#include <ctime>
#include <map>
#include "cmark-gfm.h"
#include "cmark-gfm-core-extensions.h"
#include "cmark-gfm-extension_api.h"
#include <mutex>
#include <stop_token>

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
    // Instruction-indexed bindings must retain the checked program whose
    // function and instruction offsets they describe. Service state remains
    // owned by this executor and is not duplicated with this metadata.
    struct ProgramBindings final {
        struct DirectBinding final {
            std::uint64_t identity = 0;
            const Binding* binding = nullptr;
        };
        std::shared_ptr<const CheckedComponentProgram> program;
        std::vector<std::unique_ptr<std::vector<DirectBinding>>> direct_operations;
    };
    std::unique_ptr<ProgramBindings> program_bindings_;
    std::unique_ptr<ComponentJson> json_;
    std::unique_ptr<ComponentJson> json_dynamic_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    std::shared_ptr<ComponentFilesystemOwnership> filesystem_ownership_ =
        std::make_shared<ComponentFilesystemOwnership>();
    std::unique_ptr<ComponentFilesystemService> filesystem_;
    std::unique_ptr<ComponentFilesystemService> https_;
    std::unique_ptr<ComponentChildProcessTaskBridge> child_process_;
    std::shared_ptr<NativeHostWake> wake_=std::make_shared<NativeHostWake>();
    std::unique_ptr<ComponentDatabaseService> database_;
    std::unique_ptr<ComponentBcryptService> bcrypt_;
    std::unique_ptr<ComponentProcessEnvironment> environment_;
    std::unique_ptr<ComponentTimerService> timers_;
    std::shared_ptr<ComponentHttpServerRegistry> http_servers_;
    HttpRateLimitStore rate_limits_;
    std::shared_ptr<SharedHttpRateLimits> shared_rate_limits_;
    const bool profile_rate_limit_ = vj::runtime::runtime_diagnostic_config().http_profile_set;
    std::uint64_t rate_limit_samples_ = 0;
    std::chrono::nanoseconds rate_limit_wait_sum_{}, rate_limit_wait_max_{};
    std::chrono::nanoseconds rate_limit_hold_sum_{}, rate_limit_hold_max_{};
    std::uint32_t rate_limit_result_word_=0;
    std::optional<std::string> process_current_directory_;
    std::optional<std::pair<std::string,std::string>> directories_;
    std::FILE* output_ = nullptr; // Borrowed for the executor lifetime.
    std::uint32_t filesystem_task_word_ = 0;
    const std::thread::id thread_ = current_thread_id();
    bool busy_ = false;
    std::uint64_t diagnostic_request_id_ = 0;
    struct Busy { bool& flag; explicit Busy(bool& value) : flag(value) { flag = true; } ~Busy() { flag = false; } };
    bool idle(std::string& error) const {
        error.clear();
        if (thread_ != current_thread_id() || busy_) { error = "native host driving requires its idle execution owner"; return false; }
        return true;
    }
    const std::string* current_directory(std::string& error) {
        if (!process_current_directory_) { error = "process working directory was not captured at host binding"; return nullptr; }
        return &*process_current_directory_;
    }
    std::unique_ptr<ProgramBindings> build_program_bindings(
        std::shared_ptr<const CheckedComponentProgram> program, std::string& error) const {
        // Until candidate host signatures and effects have their own
        // admission certificate, only the executor's original program may
        // construct an instruction-indexed binding table.
        if (!program || program.get()!=program_.get() || !program->source()) {
            error="host bindings require the executor's exact checked program";return {};
        }
        auto result=std::make_unique<ProgramBindings>();
        result->program=std::move(program);
        const auto publication=result->program->source()->publication_view();
        const auto bodies=result->program->source()->functions();
        if(bodies.size()!=result->program->functions().size()) {
            error="host binding body count differs from its checked program";return {};
        }
        result->direct_operations.resize(bodies.size());
        for(std::size_t function=0;function<bodies.size();++function){
            const auto& body=bodies[function];
            std::unique_ptr<std::vector<ProgramBindings::DirectBinding>> direct;
            for(std::size_t instruction=0;instruction<body.instructions.size();++instruction){
                const auto& op=body.instructions[instruction];
                if(op.opcode!=VJ_CPP_OPCODE_CALL_HOST)continue;
                const auto identity=static_cast<VJCompilerHostIdentity>(op.host_function_ordinal);
                const auto* contract=vj_compiler_host_contract(identity);
                const bool string_operation=ComponentStringContract::supports(identity) &&
                    ((contract && contract->module==op.host_module_index) || op.host_module_index==language_value_module);
                const auto key=binding_key(op.host_module_index,op.host_function_ordinal);
                const auto found=bindings_.find(key);
                if(string_operation && (found==bindings_.end() || found->second.module!=op.host_module_index)){
                    error="String operation has no exact implemented binding";return {};
                }
                if(found==bindings_.end())continue;
                if(!direct)direct=std::make_unique<std::vector<ProgramBindings::DirectBinding>>(body.instructions.size());
                (*direct)[instruction]={key,&found->second};
            }
            result->direct_operations[function]=std::move(direct);
        }
        return result;
    }
    ComponentHostExecutor(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots)
        : program_(std::move(program)), heap_(std::move(heap)), references_(std::move(references)), roots_(std::move(roots)) {}
public:
    std::shared_ptr<ComponentHttpServerRegistry> http_servers() {
        if (!http_servers_) http_servers_ = std::make_shared<ComponentHttpServerRegistry>(program_, heap_, references_, roots_, tasks_);
        return http_servers_;
    }
    std::vector<ComponentProcessEnvironment::UncaughtExceptionListener>
    uncaught_exception_listeners() const {
        return environment_ ? environment_->uncaught_exception_listeners()
                            : std::vector<ComponentProcessEnvironment::UncaughtExceptionListener>{};
    }
    void set_request_diagnostic_id(std::uint64_t request) noexcept override {
        if (thread_ != current_thread_id() || busy_) std::terminate();
        diagnostic_request_id_ = request;
    }
    bool set_request_tier_ledger(ComponentRequestTierLedger<256>* ledger, std::string& error) {
        if (!idle(error)) return false;
        return !database_ || database_->set_request_tier_ledger(ledger, error);
    }
    bool cancel_scope(const ComponentTaskStore::Scope& scope, std::string& error) override {
        error.clear();
        if (!idle(error)) return false;
        return (!filesystem_ || filesystem_->cancel_scope(scope, error)) &&
            (!https_ || https_->cancel_scope(scope, error)) &&
            (!child_process_ || child_process_->cancel_scope(scope, error));
    }
    void retire_scope(const ComponentTaskStore::Scope& scope) noexcept override {
        if (filesystem_) filesystem_->retire_scope(scope);
        if (https_) https_->retire_scope(scope);
        if (child_process_) child_process_->retire_scope(scope);
    }
    ComponentInlineHostResult try_execute_inline(
        std::uint32_t function, const VjCppScalarCfgInstruction& instruction,
        const CheckedFunctionTables& body, const ComponentOperationPlan& operation,
        const CheckedComponentProgram::FunctionPlan& active_plan, ComponentValueAccess& frame,
        std::string& error) override {
        if (instruction.opcode != VJ_CPP_OPCODE_CALL_HOST && instruction.opcode != VJ_CPP_OPCODE_CALL_INDIRECT)
            return ComponentInlineHostResult::Unsupported;
        // Direct CALL_HOST operations already carry an authenticated immutable
        // plan.  Re-reading the owning body here was pure repeated work on
        // every invocation.  Keep the identity/operand checks on the plan and
        // use the supplied body only for indirect calls, whose host identity is
        // resolved dynamically from the callable value.
        const CheckedFunctionTables* admitted_body = &body;
        const VjCppScalarCfgInstruction* admitted_instruction = &instruction;
        const bool direct_host = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST;
        if (active_plan.body_owner.get()!=&body || !active_plan.frame ||
            active_plan.frame.get()!=frame.layout().get() || active_plan.frame->owner().get()!=program_->shapes().get() ||
            operation.instruction()>=active_plan.operations.size() ||
            &active_plan.operations[operation.instruction()]!=&operation ||
            operation.function() != function || operation.instruction() == UINT32_MAX ||
            operation.module() != instruction.host_module_index ||
            operation.host_function() != instruction.host_function_ordinal ||
            operation.operands().size() != instruction.call_argument_count) {
            error = "inline host operation differs from its authenticated operation plan";
            return ComponentInlineHostResult::Failed;
        }
        if (!direct_host) {
            if (operation.instruction() >= body.instructions.size()) {
                error = "inline host operation has no canonical instruction owner";
                return ComponentInlineHostResult::Failed;
            }
            admitted_instruction = &admitted_body->instructions[operation.instruction()];
            if (admitted_instruction->call_argument_count != instruction.call_argument_count ||
                admitted_instruction->opcode != instruction.opcode) {
                error = "inline host operation differs from its canonical instruction owner";
                return ComponentInlineHostResult::Failed;
            }
        }
        const auto argument_slot = [&](std::size_t index) -> std::optional<std::uint32_t> {
            if (index >= instruction.call_argument_count) return {};
            if (direct_host) return operation.operands()[index].value;
            if (admitted_instruction->first_call_argument > admitted_body->call_arguments.size() ||
                index >= admitted_body->call_arguments.size() - admitted_instruction->first_call_argument)
                return {};
            return admitted_body->call_arguments[admitted_instruction->first_call_argument + index].value;
        };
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
        if (!component_inline_host_operation_supported(host_module, host_function, instruction.opcode))
            return ComponentInlineHostResult::Unsupported;
        const bool filesystem = host_module == vj_fs_host_module &&
            (identity == VJCompilerHostIdentity::FsEntryDirectory ||
             identity == VJCompilerHostIdentity::FsCurrentDirectory ||
             identity == VJCompilerHostIdentity::FsAbsolutePath ||
             identity == VJCompilerHostIdentity::FsCanonicalize ||
             identity == VJCompilerHostIdentity::FsExists ||
             identity == VJCompilerHostIdentity::FsIsFile ||
             identity == VJCompilerHostIdentity::FsIsDirectory ||
             identity == VJCompilerHostIdentity::FsCreateDirectory);
        const bool clock = host_module == vj_clock_host_module &&
            identity != VJCompilerHostIdentity::ClockSleep;
        const bool scalar_string = host_module == vj_string_host_module &&
            ComponentStringContract::supports(identity) && !ComponentStringContract::allocates(identity);
        const bool bounded_string = host_module == vj_string_host_module &&
            ComponentStringContract::baseline_safe(identity);
        const bool inline_bytes = host_module == vj_bytes_host_module &&
            (identity == VJCompilerHostIdentity::BytesFromString ||
             identity == VJCompilerHostIdentity::BytesLength ||
             identity == VJCompilerHostIdentity::TemplateBytesLength ||
             identity == VJCompilerHostIdentity::BytesSlice ||
             identity == VJCompilerHostIdentity::BytesStartsWith ||
             identity == VJCompilerHostIdentity::BytesContains ||
             identity == VJCompilerHostIdentity::BytesContainsAsciiIgnoreCase ||
             identity == VJCompilerHostIdentity::BytesConcat);
        const bool scalar_integer = host_module == integer_runtime_module &&
            host_function >= static_cast<std::uint32_t>(IntegerOperation::Divide) &&
            host_function <= static_cast<std::uint32_t>(IntegerOperation::FloatRemainder);
        const bool scalar_crypto = host_module == vj_crypto_host_module &&
            (identity == VJCompilerHostIdentity::CryptoVerifyEd25519 ||
             identity == VJCompilerHostIdentity::CryptoUuid ||
             identity == VJCompilerHostIdentity::CryptoSignEd25519 ||
             identity == VJCompilerHostIdentity::CryptoHmacSha256 ||
             identity == VJCompilerHostIdentity::CryptoSha256Hex ||
             identity == VJCompilerHostIdentity::CryptoSha1Base64 ||
             identity == VJCompilerHostIdentity::CryptoSha1Base64Bytes ||
             identity == VJCompilerHostIdentity::CryptoRandomToken ||
             identity == VJCompilerHostIdentity::CryptoBase64UrlEncode ||
             identity == VJCompilerHostIdentity::CryptoBase64UrlDecode ||
             identity == VJCompilerHostIdentity::CryptoEd25519KeypairHex);
        const bool crypto_base64_decode = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_crypto_host_module &&
            identity == VJCompilerHostIdentity::CryptoBase64UrlDecode;
        const bool json_stringify = host_module == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonStringify ||
             identity == VJCompilerHostIdentity::JsonStringifyValue);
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
            (identity == VJCompilerHostIdentity::DbQuerySync ||
             identity == VJCompilerHostIdentity::DbObserveRevision);
        const bool database_submit = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_db_host_module &&
            ((host_function >= static_cast<std::uint32_t>(VJCompilerHostIdentity::DbOpen) &&
              host_function <= static_cast<std::uint32_t>(VJCompilerHostIdentity::DbRollback)) ||
             identity == VJCompilerHostIdentity::DbExecuteBatchOrNull ||
             host_function == static_cast<std::uint32_t>(VJCompilerHostIdentity::DbQueryTransactionOrNull));
        const bool url_query = host_module == vj_url_host_module &&
            identity == VJCompilerHostIdentity::UrlParseQueryPairs;
        const bool url_decode = host_module == vj_url_host_module &&
            identity == VJCompilerHostIdentity::UrlDecodePathSegment;
        const bool route_match = host_module == vj_http_router_host_module &&
            (identity == VJCompilerHostIdentity::HttpRouteMatch ||
             identity == VJCompilerHostIdentity::HttpRouteResolve);
        const bool route_compile = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_http_router_host_module &&
            identity == VJCompilerHostIdentity::HttpRouteCompile;
        const bool timer_submit = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_clock_host_module &&
            identity == VJCompilerHostIdentity::ClockSleep;
        const bool stdout_write = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_stdout_host_module &&
            (identity == VJCompilerHostIdentity::WriteStdout || identity == VJCompilerHostIdentity::WriteStderr);
        const bool markdown_render = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_markdown_host_module &&
            identity == VJCompilerHostIdentity::MarkdownRenderHtml;
        const bool datetime_format = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_datetime_host_module &&
            identity == VJCompilerHostIdentity::DatetimeFormatUtc;
        const bool environment_get = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_environment_host_module &&
            identity == VJCompilerHostIdentity::EnvironmentGet;
        const bool bcrypt_submit = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            host_module == vj_crypto_host_module &&
            identity == VJCompilerHostIdentity::CryptoBcryptVerify;
        const bool filesystem_submit = instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            ((host_module == vj_fs_async_host_module &&
            (identity == VJCompilerHostIdentity::FsExistsAsync ||
             identity == VJCompilerHostIdentity::FsIsFileAsync ||
             identity == VJCompilerHostIdentity::FsIsDirectoryAsync ||
             identity == VJCompilerHostIdentity::FsCreateDirectoryAsync ||
             identity == VJCompilerHostIdentity::FsWriteBytesAsync ||
             identity == VJCompilerHostIdentity::FsWritePrivateBytesAsync ||
             identity == VJCompilerHostIdentity::FsWriteBytesNewAsync ||
             identity == VJCompilerHostIdentity::FsRemoveFileAsync ||
             identity == VJCompilerHostIdentity::FsTryLockAsync ||
             identity == VJCompilerHostIdentity::FsUnlockAsync ||
             identity == VJCompilerHostIdentity::FsCommitFileAsync)) ||
             (host_module == vj_https_host_module && identity == VJCompilerHostIdentity::HttpsTransfer));
        if (!filesystem && !clock && !scalar_string && !bounded_string && !inline_bytes && !scalar_integer && !scalar_crypto &&
            !json_stringify && !json_is_valid && !json_parse_value && !rate_limit && !database_query && !database_query_sync && !database_submit && !url_query && !url_decode && !route_match && !route_compile && !timer_submit && !stdout_write && !markdown_render && !datetime_format && !crypto_base64_decode && !environment_get && !bcrypt_submit && !filesystem_submit)
            return ComponentInlineHostResult::Unsupported;
        if (scalar_integer && !floating_numeric_operation(static_cast<IntegerOperation>(host_function))) {
            const auto slot = argument_slot(1);
            if (!slot) { error = "numeric operation lacks its right operand"; return ComponentInlineHostResult::Failed; }
            const auto words = frame.read(*slot, error);
            if (!error.empty() || words.size() != 1) return ComponentInlineHostResult::Failed;
            if (const auto* problem = integer_domain_error(static_cast<IntegerOperation>(host_function),
                    std::bit_cast<std::int64_t>(words[0]))) {
                error = problem;
                return ComponentInlineHostResult::Raised;
            }
        }
        if (filesystem_submit) {
            const auto& service = host_module == vj_https_host_module ? https_ : filesystem_;
            if (!service) return ComponentInlineHostResult::Unsupported;
            const auto available = service->admission_available(error);
            if (!available) return ComponentInlineHostResult::Failed;
            if (!*available) { error.clear(); return ComponentInlineHostResult::Unsupported; }
            const auto publish = [&frame](std::uint32_t slot, std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&& effect, std::string& detail) { return effect(detail); };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed : ComponentInlineHostResult::Failed;
        }
        if (stdout_write) {
            if (admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline stdout operation differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            // stdout is a synchronous, flushed effect owned by this execution
            // thread. Reuse its existing host implementation and preserve
            // source order; only omit the redundant scheduler transition.
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&& effect, std::string& detail) {
                return effect(detail);
            };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
        }
        if (markdown_render) {
            if (admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline Markdown operation differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            // Markdown rendering is synchronous and side-effect-free. Keep
            // the checked CALL_HOST, host binding, allocation root and result
            // publication in complete_job_effect; elide only its scheduler
            // round trip, using the exact existing Markdown implementation.
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&&, std::string&) { return true; };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
        }
        if (datetime_format) {
            if (admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline UTC date-time operation differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            // UTC formatting is synchronous and has no external side effect.
            // Keep host signature checks, temporary roots and String result
            // publication in the existing job-effect owner.
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&&, std::string&) { return true; };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
        }
        if (crypto_base64_decode) {
            if (admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline Base64 URL decode differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            // Keep decoding, optional-value construction and precise roots in
            // complete_job_effect; only the redundant scheduler transition
            // around this exact synchronous host call is removed.
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&&, std::string&) { return true; };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
        }
        if (timer_submit) {
            if (admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline timer submission differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            if (!timers_ || !tasks_) {
                error = "inline timer submission lacks its admitted Task owner";
                return ComponentInlineHostResult::Failed;
            }
            const auto available = timers_->admission_available(error);
            if (!available) return ComponentInlineHostResult::Failed;
            if (!*available) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
            // Keep timer scheduling, Task ownership, cancellation, and
            // shutdown in ComponentTimerService; avoid only the duplicate
            // native-to-scheduler admission hop.
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&& effect, std::string& detail) {
                return effect(detail);
            };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
        }
        if (bcrypt_submit) {
            if (admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline bcrypt submission differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            // Preserve bcrypt's worker, task publication, cancellation ticket,
            // wakeup and shutdown owner. Only remove the redundant scheduler
            // round trip around that existing asynchronous submission.
            if (!bcrypt_) {
                error = "inline bcrypt submission lacks its admitted async owner";
                return ComponentInlineHostResult::Failed;
            }
            const auto available = bcrypt_->admission_available(error);
            if (!available) return ComponentInlineHostResult::Failed;
            if (!*available) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&& effect, std::string& detail) {
                return effect(detail);
            };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
        }
        if (database_submit) {
            if (admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline database submission differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            if (!database_) {
                error = "inline database submission lacks its admitted async owner";
                return ComponentInlineHostResult::Failed;
            }
            const auto available = database_->admission_available(identity, error);
            if (!available) return ComponentInlineHostResult::Failed;
            if (!*available) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
            // Reuse the admitted database submitter. SQLite remains on its
            // worker and completion still uses the same Task/scheduler owner.
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&& effect, std::string& detail) {
                return effect(detail);
            };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
        }
        if (environment_get) {
            if (instruction.call_argument_count != 1 || instruction.result == UINT32_MAX) {
                error = "inline environment lookup requires one key and a result";
                return ComponentInlineHostResult::Failed;
            }
            if (instruction.opcode != VJ_CPP_OPCODE_CALL_HOST ||
                admitted_instruction->host_module_index != host_module ||
                admitted_instruction->host_function_ordinal != host_function) {
                error = "inline environment lookup differs from its admitted host identity";
                return ComponentInlineHostResult::Failed;
            }
            const auto binding = bindings_.find(binding_key(host_module, host_function));
            if (binding == bindings_.end() || binding->second.parameters.size() != 1 || !environment_) {
                error = "inline environment lookup lacks its admitted snapshot binding";
                return ComponentInlineHostResult::Failed;
            }
            const auto slot = argument_slot(0);
            if (!slot) {
                error = "inline environment key is outside its canonical call table";
                return ComponentInlineHostResult::Failed;
            }
            const auto key = frame.read(*slot, error);
            if (!error.empty() || key.size() != 1) return ComponentInlineHostResult::Failed;
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // EnvironmentGet always publishes one managed String, including
            // the empty value for a missing key. Leave collection and retry
            // to the ordinary scheduler path when the current root domain
            // cannot admit that entry.
            if (*available < 1) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
            auto output = ValueConstruction::create(program_->shapes(), roots_,
                binding->second.result_word, error);
            if (!output) return ComponentInlineHostResult::Failed;
            const std::span<const std::uint64_t> arguments[]{key};
            if (!environment_->execute(identity, arguments, binding->second.result_word,
                    *output, error)) return ComponentInlineHostResult::Failed;
            return output->borrow([&](auto words, std::string& detail) {
                return frame.publish(instruction.result, words, detail);
            }, error) ? ComponentInlineHostResult::Completed : ComponentInlineHostResult::Failed;
        }
        if (route_match) {
            if (instruction.call_argument_count != 3 || instruction.result == UINT32_MAX) {
                error = "inline route matching requires an index, method, path and result";
                return ComponentInlineHostResult::Failed;
            }
            const auto binding = bindings_.find(binding_key(vj_http_router_host_module,
                static_cast<unsigned>(identity)));
            if (binding == bindings_.end() || binding->second.parameters.size() != 3) {
                error = "inline route matching lacks its admitted binding";
                return ComponentInlineHostResult::Failed;
            }
            const auto read_handle = [&](std::size_t index) -> std::optional<VjValue> {
                const auto slot = argument_slot(index);
                if (!slot) { error = "inline host argument is outside its canonical call table"; return {}; }
                const auto words = frame.read(*slot, error);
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
            const auto result = resource->index().resolve(*method, *path, route_scratch_)
                .encoded(identity == VJCompilerHostIdentity::HttpRouteResolve);
            if (!frame.publish_scalar(instruction.result, std::bit_cast<std::uint64_t>(result), error))
                return ComponentInlineHostResult::Failed;
            return ComponentInlineHostResult::Completed;
        }
        if (route_compile) {
            if (instruction.call_argument_count != 2 || instruction.result == UINT32_MAX) {
                error = "inline route compilation requires two route arrays and a result";
                return ComponentInlineHostResult::Failed;
            }
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // Route compilation publishes one managed resource. If collection
            // is needed, leave the checked cursor untouched for the existing
            // scheduler effect and retry path.
            if (*available < 1) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
            const auto publish = [&frame](std::uint32_t slot,
                std::span<const std::uint64_t> words, std::string& detail) {
                return frame.publish(slot, words, detail);
            };
            const auto complete_effect = [](auto&& effect, std::string& detail) {
                return effect(detail);
            };
            return complete_job_effect(function, *admitted_instruction, *admitted_body,
                active_plan, frame, publish, complete_effect, error)
                ? ComponentInlineHostResult::Completed
                : ComponentInlineHostResult::Failed;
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
        if ((database_query || identity == VJCompilerHostIdentity::DbQuerySync) && instruction.call_argument_count != 3) {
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
            const auto slot = argument_slot(0);
            if (!slot) { error = "inline host argument is outside its canonical call table"; return ComponentInlineHostResult::Failed; }
            const auto input = frame.read(*slot, error);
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
            const auto slot = argument_slot(0);
            if (!slot) { error = "inline host argument is outside its canonical call table"; return ComponentInlineHostResult::Failed; }
            const auto input = frame.read(*slot, error);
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
            const auto slot = argument_slot(0);
            if (!slot) { error = "inline host argument is outside its canonical call table"; return ComponentInlineHostResult::Failed; }
            const auto input = frame.read(*slot, error);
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
            const auto slot = argument_slot(0);
            if (!slot) { error = "inline host argument is outside its canonical call table"; return ComponentInlineHostResult::Failed; }
            const auto input = frame.read(*slot, error);
            if (!error.empty() || input.size() != 1) return ComponentInlineHostResult::Failed;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error);
            if (!text) return ComponentInlineHostResult::Failed;
            const auto decoded = url_detail::decode_path_segment(*text);
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // A valid decoded string publishes one bounded heap entry. An
            // invalid escape/UTF-8 produces the nullable empty value and does
            // not allocate.
            if (decoded && *available < 1) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
        }
        const bool filesystem_string_result = filesystem &&
            (identity == VJCompilerHostIdentity::FsEntryDirectory ||
             identity == VJCompilerHostIdentity::FsCurrentDirectory ||
             identity == VJCompilerHostIdentity::FsAbsolutePath ||
             identity == VJCompilerHostIdentity::FsCanonicalize);
        if (filesystem_string_result) {
            const auto available = heap_->available_entries(error);
            if (!available) return ComponentInlineHostResult::Failed;
            // These synchronous filesystem operations publish one managed
            // String. Capacity pressure is retryable: leave the checked
            // cursor authoritative so the scheduler can collect and retry.
            if (*available < 1) {
                error.clear();
                return ComponentInlineHostResult::Unsupported;
            }
        }
        const bool completed = complete_job_effect(function, instruction, body, active_plan, frame,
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
        if (thread_ != current_thread_id() || busy_) std::terminate();
        std::string error; if (!close_native(error)) std::terminate();
        if (rate_limit_samples_) {
            std::fprintf(stderr,
                "[VJ_HTTP_PROFILE] owner=rate-limit samples=%llu wait_sum_ns=%lld wait_max_ns=%lld "
                "hold_sum_ns=%lld hold_max_ns=%lld\n",
                static_cast<unsigned long long>(rate_limit_samples_),
                static_cast<long long>(rate_limit_wait_sum_.count()),
                static_cast<long long>(rate_limit_wait_max_.count()),
                static_cast<long long>(rate_limit_hold_sum_.count()),
                static_cast<long long>(rate_limit_hold_max_.count()));
        }
    }
    static std::unique_ptr<ComponentHostExecutor> bind(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<ComponentHeap> heap, std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots, std::string& error,
        std::shared_ptr<ComponentTaskStore> tasks = {},
        std::unique_ptr<ComponentDatabaseCapabilities> capabilities = {},SqliteStorageConfig storage = {}, std::FILE* output = stdout, std::string_view entry_path = {},
        std::shared_ptr<SharedHttpRateLimits> shared_rate_limits = {},
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool> sqlite_executor={}) {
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
        owner->shared_rate_limits_ = std::move(shared_rate_limits);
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
                {anchor(VJCompilerHostType::DbDatabase),anchor(VJCompilerHostType::DbTransaction),anchor(VJCompilerHostType::DbSqlValue)},database_signatures,error,256,128*1024*1024,storage,std::move(sqlite_executor));
            if(!owner->database_ || !owner->database_->set_wakeup(owner->wake_,error))return {};
            for(const auto& signature:database_signatures){const auto& binding=*owner->database_->binding(signature.identity);
                owner->bindings_.emplace(binding_key(vj_db_host_module, static_cast<unsigned>(signature.identity)),Binding{binding.parameters,binding.task,vj_db_host_module,true});}
        }
        for (auto stream : {VJCompilerHostIdentity::WriteStdout, VJCompilerHostIdentity::WriteStderr}) {
            const auto signature=source.host_signature({vj_stdout_host_module,static_cast<unsigned>(stream)});
            if (!signature) continue;
            const auto& type=graph.nodes()[*signature];
            if (type.kind!=IR_TYPE_FUNCTION || type.children.size()!=2 ||
                graph.nodes()[type.children[0]].kind!=IR_TYPE_VOID || graph.nodes()[type.children[1]].kind!=IR_TYPE_STRING) {
                error="stdout binding requires its exact String -> Void signature";return {};
            }
            owner->bindings_.emplace(binding_key(vj_stdout_host_module, static_cast<unsigned>(stream)),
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
                           VJCompilerHostIdentity::FsRemoveFile,VJCompilerHostIdentity::FsReadText}){
            const auto ordinal=static_cast<unsigned>(identity);auto signature=source.host_signature({vj_fs_host_module,ordinal});if(!signature)continue;
            const auto& type=graph.nodes()[*signature];
            if(type.kind!=IR_TYPE_FUNCTION || type.children.size()!=2 ||
                graph.nodes()[type.children[1]].kind!=IR_TYPE_STRING){
                error="filesystem operation binding requires a String path argument";return {};
            }
            owner->bindings_.emplace(binding_key(vj_fs_host_module, ordinal),Binding{{*graph.identity(type.children[1])},*graph.identity(type.children[0]),vj_fs_host_module,identity != VJCompilerHostIdentity::FsReadText});
        }
        if (const auto signature = source.host_signature({vj_fs_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::FsReadBytes)})) {
            const auto& type = graph.nodes()[*signature];
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 3 ||
                graph.nodes()[type.children[0]].kind != IR_TYPE_BYTES ||
                graph.nodes()[type.children[1]].kind != IR_TYPE_STRING ||
                graph.nodes()[type.children[2]].kind != IR_TYPE_I64) {
                error = "filesystem byte-read binding requires String, Int -> Bytes";
                return {};
            }
            owner->bindings_.emplace(binding_key(vj_fs_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::FsReadBytes)),
                Binding{{*graph.identity(type.children[1]), *graph.identity(type.children[2])},
                    *graph.identity(type.children[0]), vj_fs_host_module, false});
        }
        for (const auto identity : {VJCompilerHostIdentity::FsMetadata,
                 VJCompilerHostIdentity::FsWriteBytes, VJCompilerHostIdentity::FsWriteBytesNew}) {
            const auto ordinal = static_cast<unsigned>(identity);
            const auto signature = source.host_signature({vj_fs_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const bool metadata = identity == VJCompilerHostIdentity::FsMetadata;
            const auto nominal = source.host_nominal_node(VJCompilerHostType::FsMetadata);
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != (metadata ? 2u : 3u) ||
                graph.nodes()[type.children[1]].kind != IR_TYPE_STRING ||
                (metadata && (!nominal || !graph.structurally_equivalent(type.children[0], *nominal))) ||
                (!metadata && (graph.nodes()[type.children[0]].kind != IR_TYPE_I1 ||
                    graph.nodes()[type.children[2]].kind != IR_TYPE_BYTES))) {
                error = "component filesystem host requires its exact admitted signature";
                return {};
            }
            std::vector<std::uint32_t> parameters;
            for (std::size_t index = 1; index < type.children.size(); ++index)
                parameters.push_back(*graph.identity(type.children[index]));
            owner->bindings_.emplace(binding_key(vj_fs_host_module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]), vj_fs_host_module, false});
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
        for (auto operation : {IntegerOperation::Divide, IntegerOperation::Remainder,
                IntegerOperation::BitAnd, IntegerOperation::BitOr, IntegerOperation::BitXor,
                IntegerOperation::ShiftLeft, IntegerOperation::ShiftRight, IntegerOperation::Power,
                IntegerOperation::FloatPower, IntegerOperation::FloatRemainder}) {
            const auto ordinal = static_cast<unsigned>(operation);
            const auto kind = floating_numeric_operation(operation) ? IR_TYPE_F64 : IR_TYPE_I64;
            const auto signature = source.host_signature({integer_runtime_module, ordinal});
            if (signature) {
                const auto& type = graph.nodes()[*signature];
                if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 3 ||
                    graph.nodes()[type.children[0]].kind != kind ||
                    graph.nodes()[type.children[1]].kind != kind ||
                    graph.nodes()[type.children[2]].kind != kind) {
                    error = "component numeric host requires its exact scalar signature";
                    return {};
                }
                owner->bindings_.emplace(binding_key(integer_runtime_module, ordinal), Binding{{*graph.identity(type.children[1]), *graph.identity(type.children[2])},
                    *graph.identity(type.children[0]), integer_runtime_module, false});
            } else {
                std::optional<std::uint32_t> scalar_word;
                for (std::uint32_t i = 0; i < graph.nodes().size(); ++i)
                    if (graph.nodes()[i].kind == kind) { scalar_word = graph.identity(i); break; }
                // A minimal checked program need not contain unused primitive types.
                if (!scalar_word) continue;
                owner->bindings_.emplace(binding_key(integer_runtime_module, ordinal), Binding{{*scalar_word, *scalar_word}, *scalar_word, integer_runtime_module, false});
            }
        }
        bool typed_json = false;
        for (auto identity : {VJCompilerHostIdentity::JsonParseValue, VJCompilerHostIdentity::JsonStringifyValue,
                VJCompilerHostIdentity::JsonIsValid, VJCompilerHostIdentity::JsonLegacyParseValue,
                VJCompilerHostIdentity::JsonLegacyMergeValue}) {
            const auto ordinal = static_cast<std::uint32_t>(identity);
            const auto signature = source.host_signature({vj_json_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const auto* contract = vj_compiler_host_contract(identity);
            if (!contract || type.kind != IR_TYPE_FUNCTION || type.children.size() != contract->arity + 1) {
                error = "component JSON host requires its admitted signature"; return {};
            }
            std::vector<std::uint32_t> parameters;
            for (std::size_t index = 1; index < type.children.size(); ++index)
                parameters.push_back(*graph.identity(type.children[index]));
            owner->bindings_.emplace(binding_key(vj_json_host_module, ordinal), Binding{
                std::move(parameters), *graph.identity(type.children[0]), vj_json_host_module,
                identity != VJCompilerHostIdentity::JsonIsValid});
            typed_json = typed_json || identity != VJCompilerHostIdentity::JsonIsValid;
        }
        if (typed_json) {
            const auto value = source.host_nominal_node(VJCompilerHostType::JsonValue);
            const auto field = source.host_nominal_node(VJCompilerHostType::JsonField);
            if (!value || !field) { error = "component JSON host lacks compiler-selected nominal anchors"; return {}; }
            owner->json_ = ComponentJson::bind(owner->heap_, owner->references_, *graph.identity(*value), *graph.identity(*field), error);
            if (!owner->json_) return {};
        }
        if (const auto signature = source.host_signature({vj_json_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::JsonStringify)})) {
            const auto& type = graph.nodes()[*signature];
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 2 ||
                graph.nodes()[type.children[0]].kind != IR_TYPE_STRING ||
                graph.nodes()[type.children[1]].kind != IR_TYPE_ANY) {
                error = "component dynamic JSON host requires its exact Any -> String signature";
                return {};
            }
            owner->bindings_.emplace(binding_key(vj_json_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::JsonStringify)),
                Binding{{*graph.identity(type.children[1])}, *graph.identity(type.children[0]),
                    vj_json_host_module, true});
            const auto value = source.host_nominal_node(VJCompilerHostType::JsonValue);
            const auto field = source.host_nominal_node(VJCompilerHostType::JsonField);
            if (!value || !field) {
                error = "component dynamic JSON host lacks compiler-selected JsonValue anchors";
                return {};
            }
            owner->json_dynamic_ = ComponentJson::bind_dynamic(owner->heap_, owner->references_,
                *graph.identity(*value), *graph.identity(*field), error);
            if (!owner->json_dynamic_) return {};
        }
        if (!owner->json_dynamic_ &&
            (source.host_signature({vj_json_host_module,
                 static_cast<unsigned>(VJCompilerHostIdentity::JsonLegacyMergeValue)}) ||
             source.host_signature({vj_json_host_module,
                 static_cast<unsigned>(VJCompilerHostIdentity::JsonAsObject)}) ||
             source.host_signature({vj_json_host_module,
                 static_cast<unsigned>(VJCompilerHostIdentity::JsonNodeType)}) ||
             source.host_signature({vj_json_host_module,
                 static_cast<unsigned>(VJCompilerHostIdentity::JsonTextValue)}))) {
            const auto value = source.host_nominal_node(VJCompilerHostType::JsonValue);
            const auto field = source.host_nominal_node(VJCompilerHostType::JsonField);
            if (!value || !field) {
                error = "component dynamic JSON operation lacks compiler-selected JsonValue anchors";
                return {};
            }
            owner->json_dynamic_ = ComponentJson::bind_dynamic(owner->heap_, owner->references_,
                *graph.identity(*value), *graph.identity(*field), error);
            if (!owner->json_dynamic_) return {};
        }
        for (const auto identity : {VJCompilerHostIdentity::JsonObjectCreate,
                VJCompilerHostIdentity::JsonObjectSet, VJCompilerHostIdentity::JsonObjectRemove, VJCompilerHostIdentity::JsonArrayGetInt, VJCompilerHostIdentity::JsonArrayGetString, VJCompilerHostIdentity::JsonArrayGetBool,
                VJCompilerHostIdentity::JsonArraySetValue, VJCompilerHostIdentity::JsonArrayPushValue, VJCompilerHostIdentity::JsonArrayCreate,
                VJCompilerHostIdentity::JsonLegacyArrayGet,
                VJCompilerHostIdentity::JsonObjectKeys, VJCompilerHostIdentity::JsonObjectKeyCount,
                VJCompilerHostIdentity::JsonLegacyGet, VJCompilerHostIdentity::JsonLegacyHas, VJCompilerHostIdentity::JsonPretty, VJCompilerHostIdentity::JsonArrayGetValue,
                VJCompilerHostIdentity::JsonGetArrayPath,
                VJCompilerHostIdentity::JsonObjectGetTextInsensitive,
                VJCompilerHostIdentity::JsonObjectGetArray,
                VJCompilerHostIdentity::JsonGetBoolPath, VJCompilerHostIdentity::JsonGetIntPath, VJCompilerHostIdentity::JsonGetStringPath, VJCompilerHostIdentity::JsonGetValuePath, VJCompilerHostIdentity::JsonLegacyGetInt,
                VJCompilerHostIdentity::JsonNodeType, VJCompilerHostIdentity::JsonTextValue, VJCompilerHostIdentity::JsonValueType, VJCompilerHostIdentity::JsonLegacyValues,
                VJCompilerHostIdentity::JsonObjectGetStringDefault,
                VJCompilerHostIdentity::JsonLegacyArraySet,
                VJCompilerHostIdentity::JsonAsObject,
                VJCompilerHostIdentity::JsonObjectGetIntPairDefault,
                VJCompilerHostIdentity::JsonDynamicLength,
                VJCompilerHostIdentity::JsonCloneValue,
                VJCompilerHostIdentity::JsonObjectGetValue, VJCompilerHostIdentity::JsonObjectGetBool,
                VJCompilerHostIdentity::JsonObjectGetInt, VJCompilerHostIdentity::JsonObjectHas}) {
            const auto signature = source.host_signature({vj_json_host_module, static_cast<unsigned>(identity)});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const auto* contract = vj_compiler_host_contract(identity);
            if (!contract || type.kind != IR_TYPE_FUNCTION || type.children.size() != contract->arity + 1) {
                error = "component JSON object host requires its admitted signature"; return {};
            }
            std::vector<std::uint32_t> parameters;
            for (std::size_t index = 1; index < type.children.size(); ++index)
                parameters.push_back(*graph.identity(type.children[index]));
            owner->bindings_.emplace(binding_key(vj_json_host_module, static_cast<unsigned>(identity)),
                Binding{std::move(parameters), *graph.identity(type.children[0]),
                    vj_json_host_module, identity == VJCompilerHostIdentity::JsonObjectCreate || identity == VJCompilerHostIdentity::JsonArrayCreate ||
                        identity == VJCompilerHostIdentity::JsonCloneValue ||
                        identity == VJCompilerHostIdentity::JsonAsObject ||
                        identity == VJCompilerHostIdentity::JsonObjectGetValue || identity == VJCompilerHostIdentity::JsonGetValuePath});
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
        if (const auto signature = source.host_signature({vj_http_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::HttpServerAddress)})) {
            const auto& type = graph.nodes()[*signature];
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != 2) {
                error = "HTTP address requires its admitted capability signature"; return {};
            }
            owner->bindings_.emplace(binding_key(vj_http_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::HttpServerAddress)),
                Binding{{*graph.identity(type.children[1])}, *graph.identity(type.children[0]), vj_http_host_module, true});
        }
        if (const auto signature = source.host_signature({vj_http_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::HttpRequestBodyTrailers)})) {
            const auto& type = graph.nodes()[*signature];
            const auto* contract = vj_compiler_host_contract(VJCompilerHostIdentity::HttpRequestBodyTrailers);
            const auto stream_nominal = source.host_nominal_node(VJCompilerHostType::HttpRequestBodyStream);
            if (!contract || type.kind != IR_TYPE_FUNCTION || type.children.size() != contract->arity + 1) {
                error = "HTTP request trailers require the admitted RequestBodyStream -> [string] signature";
                return {};
            }
            const auto& result = graph.nodes()[type.children[0]];
            if (!stream_nominal || result.kind != IR_TYPE_ARRAY || result.children.size() != 1 ||
                graph.nodes()[result.children[0]].kind != IR_TYPE_STRING ||
                !graph.structurally_equivalent(type.children[1], *stream_nominal)) {
                error = "HTTP request trailers require the admitted RequestBodyStream -> [string] signature";
                return {};
            }
            const auto result_word = graph.identity(type.children[0]);
            const auto stream_word = graph.identity(type.children[1]);
            if (!result_word || !stream_word) {
                error = "HTTP request trailers signature lacks checked shape identities";
                return {};
            }
            owner->bindings_.emplace(binding_key(vj_http_host_module,
                static_cast<unsigned>(VJCompilerHostIdentity::HttpRequestBodyTrailers)),
                Binding{{*stream_word}, *result_word, vj_http_host_module, true});
        }
        for (const auto identity : {VJCompilerHostIdentity::HttpRouteCompile,
                VJCompilerHostIdentity::HttpRouteMatch, VJCompilerHostIdentity::HttpRouteResolve}) {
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
        for (const auto identity : {VJCompilerHostIdentity::RegExpCompile, VJCompilerHostIdentity::RegExpExec,
                VJCompilerHostIdentity::RegExpLastIndex, VJCompilerHostIdentity::RegExpSetLastIndex,
                VJCompilerHostIdentity::RegExpSource, VJCompilerHostIdentity::RegExpFlags}) {
            const auto ordinal = static_cast<unsigned>(identity);
            const auto signature = source.host_signature({vj_regexp_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const auto* contract = vj_compiler_host_contract(identity);
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != contract->arity + 1) {
                error = "RegExp host requires its admitted signature";
                return {};
            }
            std::vector<std::uint32_t> parameters;
            for (std::size_t i = 1; i < type.children.size(); ++i)
                parameters.push_back(*graph.identity(type.children[i]));
            const bool allocates = identity != VJCompilerHostIdentity::RegExpLastIndex &&
                identity != VJCompilerHostIdentity::RegExpSetLastIndex;
            owner->bindings_.emplace(binding_key(vj_regexp_host_module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]), vj_regexp_host_module, allocates});
        }
        for (auto identity : {VJCompilerHostIdentity::FsExistsAsync, VJCompilerHostIdentity::FsIsFileAsync,
                VJCompilerHostIdentity::FsIsDirectoryAsync, VJCompilerHostIdentity::FsCreateDirectoryAsync,
                VJCompilerHostIdentity::FsWriteBytesAsync, VJCompilerHostIdentity::FsWritePrivateBytesAsync,
                VJCompilerHostIdentity::FsWriteBytesNewAsync,
                VJCompilerHostIdentity::FsRemoveFileAsync, VJCompilerHostIdentity::FsCommitFileAsync,
                VJCompilerHostIdentity::FsTryLockAsync, VJCompilerHostIdentity::FsUnlockAsync,
                VJCompilerHostIdentity::HttpsTransfer}) {
            const auto ordinal = static_cast<std::uint32_t>(identity);
            const auto* contract = vj_compiler_host_contract(identity);
            const auto module = contract->module;
            const auto signature = source.host_signature({module, ordinal}); if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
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
            owner->bindings_.emplace(binding_key(module, ordinal), Binding{std::move(parameters), result, module, false});
        }
        bool process_child_binding = false;
        for (auto identity : {VJCompilerHostIdentity::ProcessSpawn,
                VJCompilerHostIdentity::ProcessReadStdout, VJCompilerHostIdentity::ProcessReadStderr,
                VJCompilerHostIdentity::ProcessWriteStdin, VJCompilerHostIdentity::ProcessCloseStdin,
                VJCompilerHostIdentity::ProcessWait, VJCompilerHostIdentity::ProcessClose}) {
            const auto ordinal = static_cast<std::uint32_t>(identity);
            const auto signature = source.host_signature({vj_process_host_module, ordinal});
            if (!signature) continue;
            const auto* contract = vj_compiler_host_contract(identity);
            const auto& type = graph.nodes()[*signature];
            if (!owner->tasks_ || !contract || type.kind != IR_TYPE_FUNCTION ||
                type.children.size() != contract->arity + 1) {
                error = "child process binding requires its admitted signature and Task owner";
                return {};
            }
            std::vector<std::uint32_t> parameters;
            for (std::size_t i = 1; i < type.children.size(); ++i)
                parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(vj_process_host_module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]),
                    vj_process_host_module, false});
            process_child_binding = true;
        }
        if (process_child_binding) {
            owner->child_process_ = ComponentChildProcessTaskBridge::create(
                owner->program_->shapes(), owner->heap_, owner->references_,
                owner->roots_, owner->tasks_, error);
            if (!owner->child_process_ || !owner->child_process_->set_wakeup(owner->wake_, error)) return {};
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
        bool environment_snapshot=false;
        for(const auto& contract:vj_compiler_host_contracts())if(ComponentProcessEnvironment::supports(contract.identity)){
            const auto ordinal=static_cast<unsigned>(contract.identity);auto signature=source.host_signature({contract.module,ordinal});if(!signature)continue;
            const auto& type=graph.nodes()[*signature];Binding binding{{},*graph.identity(type.children[0]),contract.module,
                contract.identity==VJCompilerHostIdentity::EnvironmentGet || contract.identity==VJCompilerHostIdentity::EnvironmentLookup || contract.identity==VJCompilerHostIdentity::ArgsSnapshot};
            for(std::size_t i=1;i<type.children.size();++i)binding.parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(contract.module, ordinal),std::move(binding));
            environment=true;
            environment_snapshot = environment_snapshot || contract.identity!=VJCompilerHostIdentity::ProcessOnUncaughtException;
        }
        if(environment){
            std::vector<process_environment::Entry> empty_snapshot;
            auto snapshot=environment_snapshot ? process_environment::capture_process(error)
                : std::optional<std::vector<process_environment::Entry>>(std::move(empty_snapshot));
            if(!snapshot)return {};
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
                              VJCompilerHostIdentity::CryptoHmacSha256, VJCompilerHostIdentity::CryptoSha256Hex, VJCompilerHostIdentity::CryptoRandomToken,
                              VJCompilerHostIdentity::CryptoBase64UrlEncode, VJCompilerHostIdentity::CryptoBase64UrlDecode,
                              VJCompilerHostIdentity::CryptoSha1Base64, VJCompilerHostIdentity::CryptoSha1Base64Bytes}) {
            const auto ordinal = static_cast<unsigned>(identity);
            const auto signature = source.host_signature({vj_crypto_host_module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            const auto expected = (identity == VJCompilerHostIdentity::CryptoSignEd25519 ||
                identity == VJCompilerHostIdentity::CryptoHmacSha256) ? 3u :
                identity == VJCompilerHostIdentity::CryptoVerifyEd25519 ? 4u : 2u;
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != expected) { error = "crypto scalar host requires its exact admitted signature"; return {}; }
            std::vector<unsigned> parameters; for (std::size_t i = 1; i < type.children.size(); ++i) parameters.push_back(*graph.identity(type.children[i]));
            owner->bindings_.emplace(binding_key(vj_crypto_host_module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]), vj_crypto_host_module, true});
        }
        for (const auto identity : {VJCompilerHostIdentity::CompressionInflate,
                                    VJCompilerHostIdentity::EncodingDecode}) {
            const auto* contract = vj_compiler_host_contract(identity);
            const auto ordinal = static_cast<unsigned>(identity);
            const auto signature = source.host_signature({contract->module, ordinal});
            if (!signature) continue;
            const auto& type = graph.nodes()[*signature];
            if (type.kind != IR_TYPE_FUNCTION || type.children.size() != contract->arity + 1) {
                error = "entity host requires its exact admitted signature";
                return {};
            }
            std::vector<std::uint32_t> parameters;
            for (std::size_t index = 1; index < type.children.size(); ++index)
                parameters.push_back(*graph.identity(type.children[index]));
            owner->bindings_.emplace(binding_key(contract->module, ordinal),
                Binding{std::move(parameters), *graph.identity(type.children[0]), contract->module, true});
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
        owner->program_bindings_=owner->build_program_bindings(owner->program_,error);
        if(!owner->program_bindings_)return {};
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
        return (function.module_index==vj_fs_async_host_module || function.module_index==vj_https_host_module || function.module_index==vj_db_host_module ||
            (function.module_index==vj_process_host_module && function.function_ordinal>=static_cast<unsigned>(VJCompilerHostIdentity::ProcessReadStdout) && function.function_ordinal<=static_cast<unsigned>(VJCompilerHostIdentity::ProcessWait)) ||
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
    bool drain_native(std::string& error,
            NativeDatabaseOperations::Clock::time_point coordinator_drain_started={},
            const HostLoop::DrainContext& drain_context={}) {
        if(!idle(error))return false;wake_->begin_drain();
        return (!timers_ || timers_->drain(error)) && (!filesystem_ || filesystem_->drain(error)) && (!https_ || https_->drain(error)) && (!child_process_ || child_process_->drain(error)) && (!database_ || database_->drain(error,coordinator_drain_started,drain_context)) && (!bcrypt_ || bcrypt_->drain(error));
    }
    std::optional<bool> native_pending(std::string& error) const {
        if(!idle(error))return {};auto pending=filesystem_?filesystem_->pending(error):std::optional(false);if(!pending)return {};
        auto https_pending=https_?https_->pending(error):std::optional(false);if(!https_pending)return {};
        auto bcrypt_pending=bcrypt_?bcrypt_->pending(error):std::optional(false);if(!bcrypt_pending)return {};
        auto child_pending=child_process_?child_process_->pending(error):std::optional(false);if(!child_pending)return {};
        return *pending || *https_pending || *bcrypt_pending || *child_pending || (timers_ && timers_->pending()) || (database_ && database_->pending());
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
        if(!idle(error) || (timers_ && !timers_->close(error)) || (filesystem_ && !filesystem_->close(error)) || (https_ && !https_->close(error)) || (child_process_ && !child_process_->close(error)) || (bcrypt_ && !bcrypt_->close(error)))return false;
        if(database_)database_->close();wake_->close();return true;
    }
    bool execute_string(const ComponentOperationPlan& plan,ComponentValueAccess& frame,std::string& error){
        error.clear();
        if(thread_!=current_thread_id() || busy_){
            error="synchronous String execution requires its exact borrowed frame owner";return false;
        }
        const auto owner=program_->function_plan(plan.function(),error);
        if(!owner || plan.function()>=program_->functions().size() ||
            plan.instruction()>=owner->operations.size() ||
            &owner->operations[plan.instruction()]!=&plan ||
            frame.layout().get()!=plan.frame() || frame.references().get()!=references_.get() ||
            plan.kind()!=ComponentOperationPlan::Kind::String ||
            (!plan.nonallocating() && !ComponentStringContract::baseline_safe(plan.string_identity()))){
            error="synchronous String execution requires its exact borrowed frame owner";return false;
        }
        auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::HostResult);
        const auto& table=program_bindings_->direct_operations[plan.function()];
        if(!table || plan.instruction()>=table->size()){
            error="synchronous String plan lacks its exact bound handler";return false;
        }
        const auto& entry=(*table)[plan.instruction()];
        const auto* binding=entry.binding;
        if(!binding || static_cast<std::uint32_t>(entry.identity)!=static_cast<std::uint32_t>(plan.string_identity())){
            error="synchronous String plan lacks its exact bound handler";return false;
        }
        if (!ComponentString::validate_plan(*program_, plan, error,owner)) return false;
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
public:
    class CandidateHostProof final {
        friend class ComponentHostExecutor;
        std::shared_ptr<ComponentCandidateMemory> memory_;
        std::shared_ptr<const CheckedComponentProgram> program_;
        std::uint64_t plan_invalidation_epoch_=UINT64_MAX;
        explicit CandidateHostProof(std::shared_ptr<ComponentCandidateMemory> memory)
            :memory_(std::move(memory)) {}
        [[nodiscard]] static std::shared_ptr<CandidateHostProof> create(
            std::shared_ptr<ComponentCandidateMemory> memory) {
            if (!memory) return std::shared_ptr<CandidateHostProof>(
                new CandidateHostProof(std::move(memory)));
            void* storage = memory->allocate(sizeof(CandidateHostProof), alignof(CandidateHostProof));
            CandidateHostProof* proof = nullptr;
            try {
                proof = ::new (storage) CandidateHostProof(memory);
            } catch (...) {
                memory->deallocate(storage, sizeof(CandidateHostProof), alignof(CandidateHostProof));
                throw;
            }
            const auto destroy = [memory](CandidateHostProof* value) noexcept {
                std::destroy_at(value);
                memory->deallocate(value, sizeof(CandidateHostProof), alignof(CandidateHostProof));
            };
            return std::shared_ptr<CandidateHostProof>(
                proof, destroy, ComponentCandidateAllocator<std::byte>(std::move(memory)));
        }
    public:
        // Until each deferred body executes, indirect calls may still be
        // present. The owner-side catalogue check is therefore conservative.
        [[nodiscard]] bool requires_indirect_admission() const noexcept {return true;}
        // Host compatibility is a program-level fact; per-function plan
        // identity belongs to the closure map only for its closure callers.
        // This identity check is not a publication or currentness proof.
        [[nodiscard]] bool matches_candidate(const CheckedOptimizedGeneration::ClosureMap& map) const noexcept {
            return program_ && map.candidate()==program_.get();
        }
    };
    // Host catalogues belong to the source owner. Leave unrelated candidate
    // bodies and plans lazy; a selected host operation is checked against its
    // exact admitted frame when it executes.
    [[nodiscard]] static std::shared_ptr<const CandidateHostProof> prepare_candidate_host_bindings(
        std::shared_ptr<const CheckedComponentProgram> candidate, std::string& error,
        ComponentCandidateCancellation cancellation = {}, std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        if (!candidate || !candidate->source()) {
            error="candidate host proof exceeds its admitted program limit";return {};
        }
        if(cancellation.stop_requested()){error="candidate host proof cancelled";return {};}
        auto proof=CandidateHostProof::create(std::move(memory));
        proof->program_=std::move(candidate);
        proof->plan_invalidation_epoch_=proof->program_->candidate_plan_invalidation_epoch();
        if (cancellation.stop_requested()) {error="candidate host proof cancelled";return {};}
        return proof;
    }
    // These bounded checks use the existing executor's service state; the
    // returned result is not authority to switch frames or to publish.
    bool verify_candidate_host_bindings(
        const std::shared_ptr<const CandidateHostProof>& proof, std::string& error) const {
        if (!idle(error)) return false;
        const auto candidate=proof ? proof->program_ : nullptr;
        if (!candidate || !candidate->source() || candidate->shapes().get()!=program_->shapes().get()) {
            error="candidate host bindings require the existing value authority";return false;
        }
        if (candidate->candidate_plan_invalidation_epoch()!=proof->plan_invalidation_epoch_) {
            error="candidate host proof has a stale function plan";return false;
        }
        const auto& original_tables=program_->source()->owned_tables();
        const auto& candidate_tables=candidate->source()->owned_tables();
        if (original_tables.host_signatures_!=candidate_tables.host_signatures_ ||
            original_tables.host_nominals_!=candidate_tables.host_nominals_) {
            error="candidate host catalogue differs from its service owner";return false;
        }
        error.clear();return true;
    }
    // Combine owner-side host verification with the exact closure plan set.
    // This is a snapshot prerequisite, not authority to publish a generation.
    bool verify_candidate_generation_bindings(
        const std::shared_ptr<const CandidateHostProof>& proof,
        const CheckedOptimizedGeneration::ClosureMap& map,std::string& error) const {
        if(!proof || map.original()!=program_.get() || !proof->matches_candidate(map) || !map.current()) {
            error="candidate host and closure proofs differ or are stale";return false;
        }
        return verify_candidate_host_bindings(proof,error);
    }
private:
    template<class Frame,class Publish>
    bool compute_string(const VjCppScalarCfgInstruction& op,const CheckedFunctionTables& body,const Frame& frame,
        const Binding& binding,std::string& error,Publish publish){
        std::array<std::span<const std::uint64_t>,3> arguments;
        if(binding.parameters.size()>arguments.size()){error="String host argument count is invalid";return false;}
        for(std::size_t i=0;i<binding.parameters.size();++i){arguments[i]=frame.read(body.call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;}
        if (static_cast<VJCompilerHostIdentity>(op.host_function_ordinal) ==
            VJCompilerHostIdentity::StringCallableName) {
            if (binding.parameters.size() != 1) {
                error = "String callable-name host requires one checked Any value";
                return false;
            }
            std::uint64_t word = 0;
            if (!ComponentCallableName::compute(*program_, *heap_, binding.parameters[0],
                arguments[0], binding.result_word, word, error)) return false;
            return publish(std::span<const std::uint64_t>(&word, 1), error);
        }
        std::uint64_t word=0;
        if(!ComponentString::execute(*heap_,static_cast<VJCompilerHostIdentity>(op.host_function_ordinal),
            std::span(arguments).first(binding.parameters.size()),binding.result_word,word,*references_,error))return false;
        const std::uint64_t output[]{word};return publish(std::span<const std::uint64_t>(output),error);
    }
public:
    // Owner-neutral completion for the job-owned execution path. The caller
    // has already authenticated the pending Effect and supplies the exact
    // lexical borrow. Async services remain scheduler boundaries unless an
    // explicit inline-submission candidate reuses their producer owner safely.
    template<class Publish,class CompleteEffect>
    bool complete_job_effect(std::uint32_t function,const VjCppScalarCfgInstruction& op,
        const CheckedFunctionTables& body,const CheckedComponentProgram::FunctionPlan& active_plan,
        ComponentValueAccess& frame,Publish publish,
        CompleteEffect complete_effect,std::string& error){
        error.clear();
        auto origin = heap_->allocation_origin_scope(ComponentHeap::AllocationOrigin::HostResult);
        if(thread_!=current_thread_id() || busy_ || !program_ || !references_ ||
            function>=program_->functions().size() || active_plan.body_owner.get()!=&body ||
            !active_plan.frame || active_plan.frame->owner().get()!=program_->shapes().get() ||
            frame.layout().get()!=active_plan.frame.get() ||
            frame.references().get()!=references_.get()){
            error="job host completion requires its exact admitted program, body and lexical borrow";return false;
        }
        const auto& expected_body=active_plan.body_owner;
        const auto base=reinterpret_cast<std::uintptr_t>(expected_body->instructions.data());
        const auto address=reinterpret_cast<std::uintptr_t>(&op);
        if(address<base || (address-base)%sizeof(VjCppScalarCfgInstruction)!=0){
            error="job host completion instruction is outside its pinned body";return false;
        }
        const auto instruction=static_cast<std::size_t>((address-base)/sizeof(VjCppScalarCfgInstruction));
        if(instruction>=expected_body->instructions.size() || &expected_body->instructions[instruction]!=&op){
            error="job host completion instruction is outside its pinned body";return false;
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
        if(op.opcode==VJ_CPP_OPCODE_CALL_HOST && function<program_bindings_->direct_operations.size() &&
            program_bindings_->direct_operations[function] && instruction<program_bindings_->direct_operations[function]->size()) {
            const auto& cached=(*program_bindings_->direct_operations[function])[instruction];
            if(cached.binding && cached.identity==binding_key(host.module_index,host.function_ordinal))
                admitted_binding=cached.binding;
        }
        if(op.opcode==VJ_CPP_OPCODE_CALL_INDIRECT){
            if(op.left==UINT32_MAX){error="job indirect host call has no callable operand";return false;}
            const auto words=frame.read(op.left,error);if(!error.empty() || words.size()!=1)return false;
            const auto native=ComponentNativeCallable::lookup(*program_,words[0],error);
            if(!native)return false;
            host=native->function;
        }else if(op.opcode!=VJ_CPP_OPCODE_CALL_HOST){
            error="job host completion requires a direct or indirect host call";return false;
        }
        auto found=admitted_binding ? bindings_.end() :
            bindings_.find(binding_key(host.module_index, host.function_ordinal));
        if (!admitted_binding && found == bindings_.end() && host.module_index == vj_bytes_host_module &&
            host.function_ordinal == static_cast<unsigned>(VJCompilerHostIdentity::TemplateBytesLength)) {
            const auto& ranges = frame.layout()->ranges().values;
            Binding binding;
            binding.module = host.module_index;
            for (std::size_t i = 0; i < op.call_argument_count; ++i) {
                const auto value = expected_body->call_arguments[op.first_call_argument + i].value;
                binding.parameters.push_back(*program_->shapes()->graph().identity(ranges[value].shape));
            }
            binding.result_word = *program_->shapes()->graph().identity(ranges[op.result].shape);
            found = bindings_.emplace(binding_key(host.module_index, host.function_ordinal), std::move(binding)).first;
        }
        if (!admitted_binding && found == bindings_.end() && host.module_index == 1 &&
            host.function_ordinal >= static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentGet) &&
            host.function_ordinal <= static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentRemove)) {
            const auto& ranges = frame.layout()->ranges().values;
            Binding binding;
            binding.module = host.module_index;
            binding.may_allocate = host.function_ordinal != static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentSet) &&
                host.function_ordinal != static_cast<unsigned>(VJCompilerHostIdentity::EnvironmentRemove);
            for (std::size_t i = 0; i < op.call_argument_count; ++i) {
                const auto value = expected_body->call_arguments[op.first_call_argument + i].value;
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
                const auto value = expected_body->call_arguments[op.first_call_argument + i].value;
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
        if(!admitted_binding)admitted_binding=&found->second;
        if(!validate_binding(op,*expected_body,*frame.layout(),*admitted_binding,error))return false;
        const auto& binding=*admitted_binding;
        Busy guard(busy_);
        const auto identity=static_cast<VJCompilerHostIdentity>(host.function_ordinal);
        const auto publish_json_item = [&](yyjson_val* item) -> bool {
            const auto& graph = program_->shapes()->graph();
            const auto decode = [&](auto&& self, yyjson_val* item, unsigned depth) -> std::optional<VjValue> {
                if (depth > 512) { error = "component JSON value exceeds its nesting limit"; return std::nullopt; }
                if (item && yyjson_is_arr(item)) {
                    const auto node = std::find_if(graph.nodes().begin(), graph.nodes().end(), [&](const auto& candidate) {
                        return candidate.kind == IR_TYPE_ARRAY && !candidate.array_fixed_length &&
                            candidate.children.size() == 1 && graph.nodes()[candidate.children[0]].kind == IR_TYPE_ANY;
                    });
                    const auto word = node == graph.nodes().end() ? std::optional<std::uint32_t>{}
                        : graph.identity(static_cast<std::uint32_t>(node - graph.nodes().begin()));
                    if (!word) { error = "component JSON value lacks its checked array type"; return std::nullopt; }
                    std::vector<std::uint64_t> elements;
                    auto iterator = yyjson_arr_iter_with(item);
                    while (auto* child = yyjson_arr_iter_next(&iterator)) {
                        const auto value = self(self, child, depth + 1);
                        if (!value) return std::nullopt;
                        elements.push_back(value->payload);
                    }
                    const auto count = elements.size();
                    const auto array = heap_->make_array_owned(*word, count, std::move(elements), error);
                    if (!array) return std::nullopt;
                    const std::array<std::uint64_t, 1> words{array->payload};
                    return heap_->make_any(binding.result_word, *word, words, error);
                }
                IRTypeKind kind = IR_TYPE_NULL;
                if (item && yyjson_is_str(item)) kind = IR_TYPE_STRING;
                else if (item && yyjson_is_bool(item)) kind = IR_TYPE_I1;
                else if (item && yyjson_is_int(item) &&
                         (!yyjson_is_uint(item) || yyjson_get_uint(item) <= INT64_MAX)) kind = IR_TYPE_I64;
                else if (item && yyjson_is_num(item)) kind = IR_TYPE_F64;
                else if (item && !yyjson_is_null(item)) kind = IR_TYPE_STRUCT;
                if (kind != IR_TYPE_STRUCT) {
                    const auto node = std::find_if(graph.nodes().begin(), graph.nodes().end(),
                        [kind](const auto& candidate) { return candidate.kind == kind; });
                    const auto word = node == graph.nodes().end() ? std::optional<std::uint32_t>{}
                        : graph.identity(static_cast<std::uint32_t>(node - graph.nodes().begin()));
                    if (!word) { error = "component JSON value lacks its checked scalar type"; return std::nullopt; }
                    std::array<std::uint64_t, 1> words{};
                    if (kind == IR_TYPE_STRING) {
                        const auto text = heap_->make_string(*word,
                            std::string_view(yyjson_get_str(item), yyjson_get_len(item)), error);
                        if (!text) return std::nullopt;
                        words[0] = text->payload;
                    } else if (kind == IR_TYPE_I1) words[0] = yyjson_get_bool(item);
                    else if (kind == IR_TYPE_I64) words[0] = std::bit_cast<std::uint64_t>(yyjson_get_sint(item));
                    else if (kind == IR_TYPE_F64) words[0] = std::bit_cast<std::uint64_t>(yyjson_get_num(item));
                    return heap_->make_any(binding.result_word, *word, words, error);
                }
                const auto node = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
                const auto word = node ? graph.identity(*node) : std::nullopt;
                if (!word) { error = "component JSON value lacks its checked object type"; return std::nullopt; }
                auto object = std::make_shared<ComponentJsonObjectResource>(
                    static_cast<std::uint32_t>(VJCompilerHostType::JsonObject));
                size_t index, maximum;
                yyjson_val *key, *value;
                yyjson_obj_foreach(item, index, maximum, key, value) {
                    std::size_t length = 0;
                    std::unique_ptr<char, decltype(&std::free)> serialized(
                        yyjson_val_write(value, YYJSON_WRITE_NOFLAG, &length), std::free);
                    if (!serialized) { error = "component JSON value serialization failed"; return std::nullopt; }
                    object->set(std::string_view(yyjson_get_str(key), yyjson_get_len(key)),
                        std::string(serialized.get(), length));
                }
                const auto resource = heap_->make_resource(*word, std::move(object), error);
                if (!resource) return std::nullopt;
                const std::array<std::uint64_t, 1> words{resource->payload};
                return heap_->make_any(binding.result_word, *word, words, error);
            };
            const auto result = decode(decode, item, 0);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        };
        if (host.module_index == vj_core_host_module && identity == VJCompilerHostIdentity::Assert) {
            const auto condition = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || condition.size() != 1) return false;
            if (std::bit_cast<std::int64_t>(condition[0]) == 0) {
                const auto message = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || message.size() != 1) return false;
                const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), message[0]}, error);
                if (!text) return false;
                error = text->empty() ? "assertion failed" : std::string(*text);
                return false;
            }
            return publish(op.result, std::span<const std::uint64_t>{}, error);
        }
        if (host.module_index == vj_regexp_host_module) {
            const auto read_scalar = [&](std::size_t index) -> std::optional<std::uint64_t> {
                const auto slot = expected_body->call_arguments[op.first_call_argument + index].value;
                const auto words = frame.read(slot, error);
                if (!error.empty() || words.size() != 1) return {};
                return words[0];
            };
            const auto read_string = [&](std::size_t index) -> std::optional<std::string_view> {
                const auto value = read_scalar(index);
                if (!value) return {};
                return heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), *value}, error);
            };
            if (identity == VJCompilerHostIdentity::RegExpCompile) {
                const auto source = read_string(0);
                if (!source) return false;
                const auto flags = read_string(1);
                if (!flags) return false;
                std::string compile_error;
                auto expression = EcmascriptRegExp::compile(*source, *flags, compile_error);
                const auto& graph = program_->shapes()->graph();
                const auto& variant = graph.nodes()[binding.result_word - 1];
                const auto alternative = expression ? 0u : 1u;
                const auto word = *graph.identity(variant.children[alternative]);
                const auto value = expression
                    ? heap_->make_resource(word, std::make_shared<ComponentRegExpResource>(std::move(expression)), error)
                    : heap_->make_string_owned(word, std::move(compile_error), error);
                const auto tag = std::bit_cast<std::uint64_t>(variant.variant_tags[alternative]);
                return value && publish(op.result, std::array{tag, value->payload}, error);
            }
            const auto handle = read_scalar(0);
            if (!handle) return false;
            const auto native = heap_->resource({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), *handle},
                binding.parameters[0], error);
            if (!native) return false;
            const auto resource = std::dynamic_pointer_cast<ComponentRegExpResource>(native);
            if (!resource) { error = "RegExp value has the wrong native kind"; return false; }
            auto& expression = resource->expression();
            if (identity == VJCompilerHostIdentity::RegExpLastIndex)
                return publish(op.result, std::array{std::bit_cast<std::uint64_t>(expression.last_index())}, error);
            if (identity == VJCompilerHostIdentity::RegExpSetLastIndex) {
                const auto index = read_scalar(1);
                if (!index) return false;
                expression.set_last_index(std::bit_cast<std::int64_t>(*index));
                return publish(op.result, std::span<const std::uint64_t>{}, error);
            }
            if (identity == VJCompilerHostIdentity::RegExpSource) {
                const auto value = heap_->make_string(binding.result_word, expression.source(), error);
                return value && publish(op.result, std::array{value->payload}, error);
            }
            if (identity == VJCompilerHostIdentity::RegExpFlags) {
                const auto value = heap_->make_string(binding.result_word, expression.flags(), error);
                return value && publish(op.result, std::array{value->payload}, error);
            }
            const auto input = read_string(1);
            if (!input) return false;
            const auto match = expression.exec(*input, error);
            if (!error.empty()) return false;
            const auto output = prepare_regexp_match(*heap_, roots_, binding.result_word, expression, match, error);
            if (!output || !output->borrow([&](auto words, std::string& detail) {
                return publish(op.result, words, detail);
            }, error)) return false;
            if (expression.tracks_last_index()) expression.set_last_index(match ? match->spans.front()->end : 0);
            return true;
        }
        if (host.module_index == vj_bytes_host_module) {
            const auto read_bytes = [&](std::size_t index) -> std::optional<std::span<const std::uint8_t>> {
                const auto words = frame.read(expected_body->call_arguments[op.first_call_argument + index].value, error);
                if (!error.empty() || words.size() != 1) return {};
                return heap_->bytes({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, error);
            };
            const auto read_string = [&](std::size_t index) -> std::optional<std::string_view> {
                const auto words = frame.read(expected_body->call_arguments[op.first_call_argument + index].value, error);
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
            if (identity == VJCompilerHostIdentity::BytesLength || identity == VJCompilerHostIdentity::TemplateBytesLength) {
                if (input->size() > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max())) {
                    error = "Bytes length exceeds the integer range";
                    return false;
                }
                return publish(op.result, std::array<std::uint64_t, 1>{
                    std::bit_cast<std::uint64_t>(static_cast<std::int64_t>(input->size()))}, error);
            }
            if (identity == VJCompilerHostIdentity::BytesByteAt) {
                const auto index_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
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
                const auto start_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || start_words.size() != 1) return false;
                const auto end_words = frame.read(expected_body->call_arguments[op.first_call_argument + 2].value, error);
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
            if (identity == VJCompilerHostIdentity::BytesConcat) {
                const auto right = read_bytes(1);
                if (!right) return false;
                if (right->size() > std::numeric_limits<std::size_t>::max() - input->size()) {
                    error = "Bytes concatenation exceeds the container range";
                    return false;
                }
                std::vector<std::uint8_t> joined;
                joined.reserve(input->size() + right->size());
                joined.insert(joined.end(), input->begin(), input->end());
                joined.insert(joined.end(), right->begin(), right->end());
                const auto value = heap_->make_bytes(binding.result_word, joined, error);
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
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1 || binding.parameters.size() != 1) return false;
            const auto size = std::bit_cast<std::int64_t>(input[0]);
            if (size < 0 || size > 1024 * 1024) { error = "Random token entropy must be between 0 and 1048576 bytes"; return false; }
            if (vj_sodium_init_once() != 0) { error = "libsodium initialization failed"; return false; }
            std::vector<unsigned char> bytes(static_cast<std::size_t>(size)); if (!bytes.empty()) randombytes_buf(bytes.data(), bytes.size());
            const auto length = sodium_base64_encoded_len(bytes.size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            std::string encoded(length, '\0'); sodium_bin2base64(encoded.data(), encoded.size(), bytes.data(), bytes.size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            auto value = heap_->make_string(binding.result_word, std::string_view(encoded.data(), encoded.size() - 1), error);
            if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoHmacSha256) {
            const auto key_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || key_words.size() != 1) return false;
            const auto key = heap_->bytes({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, error);
            if (!key) return false;
            const auto message_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || message_words.size() != 1) return false;
            const auto message = heap_->bytes({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), message_words[0]}, error);
            if (!message) return false;
            std::array<std::uint8_t, crypto_auth_hmacsha256_BYTES> tag{};
            const auto status = crypto_hmac_sha256(*key, *message, tag);
            if (status != CryptoHmacSha256Status::Success) {
                error = status == CryptoHmacSha256Status::InitializationFailed
                    ? "libsodium initialization failed"
                    : "HMAC-SHA256 operation failed";
                return false;
            }
            const auto value = heap_->make_bytes(binding.result_word, tag, error);
            sodium_memzero(tag.data(), tag.size());
            return value && publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (identity == VJCompilerHostIdentity::CryptoSha1Base64 || identity == VJCompilerHostIdentity::CryptoSha1Base64Bytes) {
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return false;
            const VjValue handle{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]};
            std::string_view message = "";
            if (identity == VJCompilerHostIdentity::CryptoSha1Base64) {
                auto text = heap_->string(handle,error);
                if (!text) return false;
                message = *text;
            } else {
                auto bytes = heap_->bytes(handle,error);
                if (!bytes) return false;
                if (!bytes->empty()) message = {reinterpret_cast<const char*>(bytes->data()),bytes->size()};
            }
            const auto encoded = sha1Base64(message, error);
            if (!encoded) return false;
            const auto value = heap_->make_string(binding.result_word, *encoded, error);
            return value && publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (identity == VJCompilerHostIdentity::CompressionInflate || identity == VJCompilerHostIdentity::EncodingDecode) {
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return false;
            const auto bytes = heap_->bytes({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error);
            if (!bytes) return false;
            const auto labelInput = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || labelInput.size() != 1) return false;
            const auto label = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), labelInput[0]}, error);
            if (!label) return false;

            const auto& shapes = *program_->shapes();
            const auto shape = binding.result_word - 1;
            const auto& node = shapes.graph().nodes()[shape];
            const auto& layout = shapes.layouts()[shape];
            std::vector<std::uint64_t> words(layout.words, 0);
            if (identity == VJCompilerHostIdentity::EncodingDecode) {
                const auto optional = component_optional_layout(shapes, shape, error);
                if (!optional) return false;
                const auto decoded = decodeEntityText(
                    {reinterpret_cast<const char*>(bytes->data()), bytes->size()}, *label);
                if (decoded) {
                    const auto childWord = shapes.graph().identity(node.children[optional->child]);
                    const auto value = heap_->make_string(*childWord, *decoded, error);
                    if (!value) return false;
                    words[0] = optional->present;
                    words[optional->payload_offset] = value->payload;
                }
            } else {
                const auto limitInput = frame.read(expected_body->call_arguments[op.first_call_argument + 2].value, error);
                if (!error.empty() || limitInput.size() != 1) return false;
                const auto inflated = inflateEntity(*bytes, *label, std::bit_cast<std::int64_t>(limitInput[0]));
                for (std::size_t index = 0; index < node.field_names.size(); ++index) {
                    const auto offset = layout.child_offsets[index];
                    if (node.field_names[index] == "status") {
                        words[offset] = static_cast<std::uint64_t>(inflated.status);
                    } else {
                        const auto childWord = shapes.graph().identity(node.children[index]);
                        const auto value = heap_->make_bytes(*childWord, inflated.bytes, error);
                        if (!value) return false;
                        words[offset] = value->payload;
                    }
                }
            }
            return publish(op.result, words, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoSha256Hex) {
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return false;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error); if (!text) return false;
            if (vj_sodium_init_once() != 0) { error = "libsodium initialization failed"; return false; }
            std::array<unsigned char, crypto_hash_sha256_BYTES> digest{}; crypto_hash_sha256(digest.data(), reinterpret_cast<const unsigned char*>(text->data()), text->size());
            std::array<char, crypto_hash_sha256_BYTES * 2 + 1> hex{}; sodium_bin2hex(hex.data(), hex.size(), digest.data(), digest.size());
            auto value = heap_->make_string(binding.result_word, std::string_view(hex.data(), hex.size() - 1), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoBase64UrlEncode) {
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error); if (!error.empty() || input.size() != 1) return false;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error); if (!text) return false;
            if (vj_sodium_init_once() != 0) { error = "libsodium initialization failed"; return false; }
            const auto length = sodium_base64_encoded_len(text->size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING); std::string encoded(length, '\0');
            sodium_bin2base64(encoded.data(), encoded.size(), reinterpret_cast<const unsigned char*>(text->data()), text->size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            auto value = heap_->make_string(binding.result_word, std::string_view(encoded.data(), encoded.size() - 1), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoSignEd25519) {
            const auto key_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error); if (!error.empty() || key_words.empty()) return false;
            const auto message_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error); if (!error.empty() || message_words.size() != 1) return false;
            const auto key_shape = binding.parameters[0]; auto resource = heap_->resource({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, key_shape, error); if (!resource) return false;
            auto key = std::dynamic_pointer_cast<Ed25519KeyResource>(resource); if (!key) { error = "Ed25519 signing key resource is invalid"; return false; }
            const auto message = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), message_words[0]}, error); if (!message) return false;
            std::array<unsigned char, crypto_sign_BYTES> signature{}; if (crypto_sign_detached(signature.data(), nullptr, reinterpret_cast<const unsigned char*>(message->data()), message->size(), key->secret_key.bytes.data()) != 0) { error = "Ed25519 signing failed"; return false; }
            std::array<char, 87> encoded{}; sodium_bin2base64(encoded.data(), encoded.size(), signature.data(), signature.size(), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
            auto value = heap_->make_string(binding.result_word, std::string_view(encoded.data(), 86), error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoBase64UrlDecode) {
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error); if (!error.empty() || input.size() != 1) return false;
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
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error); if (!error.empty() || input.size() != 1) return false;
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
            const auto key_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error); if (!error.empty() || key_words.empty()) return false;
            const auto message_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error); if (!error.empty() || message_words.size() != 1) return false;
            const auto encoded_words = frame.read(expected_body->call_arguments[op.first_call_argument + 2].value, error); if (!error.empty() || encoded_words.size() != 1) return false;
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
            const auto timestamp = frame.read(expected_body->call_arguments[op.first_call_argument].value, error); if (!error.empty() || timestamp.size() != 1) return false;
            const auto format_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error); if (!error.empty() || format_words.size() != 1) return false;
            const auto format = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), format_words[0]}, error); if (!format) return false;
            std::string output;
            if (!format_datetime_utc(std::bit_cast<std::int64_t>(timestamp[0]), *format, output, error)) return false;
            auto value = heap_->make_string(binding.result_word, output, error); if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_datetime_host_module && identity == VJCompilerHostIdentity::DatetimeParseUtc) {
            const auto text_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || text_words.size() != 1) return false;
            const auto format_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || format_words.size() != 1) return false;
            const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), text_words[0]}, error);
            if (!text) return false;
            const auto format = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), format_words[0]}, error);
            if (!format) return false;
            const auto shape = binding.result_word - 1;
            const auto& shapes = *program_->shapes();
            const auto optional = component_optional_layout(shapes, shape, error);
            if (!optional) return false;
            std::vector<std::uint64_t> words(shapes.layouts()[shape].words, 0);
            words[0] = optional->absent;
            if (const auto seconds = parse_datetime_utc(*text, *format)) {
                words[0] = optional->present;
                words[optional->payload_offset] = std::bit_cast<std::uint64_t>(*seconds);
            }
            return publish(op.result, words, error);
        }
        if (host.module_index == vj_crypto_host_module && identity == VJCompilerHostIdentity::CryptoBcryptVerify) {
            if (!bcrypt_ || binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "job bcrypt host has no admitted async owner"; return false;
            }
            const auto password_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || password_words.size() != 1) return false;
            const auto hash_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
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
                error = "job numeric host requires two admitted scalar operands";
                return false;
            }
            const auto left_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || left_words.size() != 1) return false;
            const auto right_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || right_words.size() != 1) return false;
            const auto operation = static_cast<IntegerOperation>(host.function_ordinal);
            const auto tag = floating_numeric_operation(operation) ? VJ_VALUE_FLOAT64 : VJ_VALUE_INT;
            const std::array<VjValue, 2> arguments{{{tag, 0, left_words[0]}, {tag, 0, right_words[0]}}};
            VjValue result{};
            if (call_integer_runtime(operation, arguments, result, error) != VJ_STATUS_OK) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{result.payload}, error);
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
            const auto path_words=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            const char* terminated_path=nullptr;
            const auto path=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),path_words[0]},error,&terminated_path);if(!path)return false;
            NativeFilesystemOperation operation;
            switch(identity){
            case VJCompilerHostIdentity::FsAbsolutePath: operation=NativeFilesystemOperation::AbsolutePath;break;
            case VJCompilerHostIdentity::FsCanonicalize: operation=NativeFilesystemOperation::Canonicalize;break;
            case VJCompilerHostIdentity::FsExists: operation=NativeFilesystemOperation::Exists;break;
            case VJCompilerHostIdentity::FsMetadata: operation=NativeFilesystemOperation::Metadata;break;
            case VJCompilerHostIdentity::FsIsFile: operation=NativeFilesystemOperation::IsFile;break;
            case VJCompilerHostIdentity::FsIsDirectory: operation=NativeFilesystemOperation::IsDirectory;break;
            case VJCompilerHostIdentity::FsCreateDirectory: operation=NativeFilesystemOperation::CreateDirectory;break;
            case VJCompilerHostIdentity::FsWriteBytes: operation=NativeFilesystemOperation::WriteBytes;break;
            case VJCompilerHostIdentity::FsWriteBytesNew: operation=NativeFilesystemOperation::WriteBytesNew;break;
            case VJCompilerHostIdentity::FsRemoveFile: operation=NativeFilesystemOperation::RemoveFile;break;
            case VJCompilerHostIdentity::FsReadText: operation=NativeFilesystemOperation::ReadText;break;
            case VJCompilerHostIdentity::FsReadBytes: operation=NativeFilesystemOperation::ReadBytes;break;
            default: error="unsupported synchronous filesystem operation";return false;
            }
            const auto* cwd=current_directory(error);
            if(!cwd)return false;
            std::span<const std::uint8_t> contents;
            std::size_t read_limit = 0;
            if (identity == VJCompilerHostIdentity::FsReadBytes) {
                const auto data = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || data.size() != 1) return false;
                const auto limit = std::bit_cast<std::int64_t>(data[0]);
                if (limit <= 0 || limit > 64 * 1024 * 1024) {
                    error = "filesystem read limit must be between 1 and 67108864 bytes";
                    return false;
                }
                read_limit = static_cast<std::size_t>(limit);
            } else if (binding.parameters.size() == 2) {
                const auto data = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || data.size() != 1) return false;
                const auto bytes = heap_->bytes({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), data[0]}, error);
                if (!bytes) return false;
                contents = *bytes;
            }
            const bool mutating = operation == NativeFilesystemOperation::WriteBytes ||
                operation == NativeFilesystemOperation::WriteBytesNew ||
                operation == NativeFilesystemOperation::RemoveFile;
            const auto native = [&]() -> NativeFilesystemResult {
#if defined(__unix__) || defined(__APPLE__)
                if(native_filesystem_is_probe(operation) && terminated_path && path->starts_with('/') &&
                   path->find('\0')==std::string_view::npos)
                    return native_filesystem_probe(operation,terminated_path);
#endif
                const auto cwd_path=std::filesystem::path(*cwd);
                return mutating
                    ? ComponentFilesystemService::run_sync(filesystem_ownership_,cwd_path,operation,*path,contents)
                    : native_filesystem_call(operation,cwd_path,*path,contents,read_limit);
            }();
            if(const auto* failure=std::get_if<std::error_code>(&native)){error=failure->message();return false;}
            if(const auto* text=std::get_if<std::string>(&native)){
                auto value=heap_->make_string(binding.result_word,*text,error);if(!value)return false;
                return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
            }
            if (const auto* bytes = std::get_if<std::vector<std::uint8_t>>(&native)) {
                auto value = heap_->make_bytes(binding.result_word, *bytes, error);
                if (!value) return false;
                return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
            }
            if(const auto* boolean=std::get_if<bool>(&native))
                return publish(op.result,std::array<std::uint64_t,1>{static_cast<std::uint64_t>(*boolean)},error);
            if (const auto* metadata = std::get_if<NativeFileMetadata>(&native)) {
                const auto& shapes = *program_->shapes();
                const auto shape = binding.result_word - 1;
                const auto& node = shapes.graph().nodes()[shape];
                const auto& layout = shapes.layouts()[shape];
                std::vector<std::uint64_t> words(layout.words, 0);
                for (std::size_t index = 0; index < node.field_names.size(); ++index) {
                    const auto offset = layout.child_offsets[index];
                    const auto& field = node.field_names[index];
                    if (field == "isFile") words[offset] = metadata->is_file;
                    else if (field == "isDirectory") words[offset] = metadata->is_directory;
                    else if (field == "length") words[offset] = std::bit_cast<std::uint64_t>(metadata->length);
                    else if (field == "modifiedUnixSeconds") {
                        const auto optional = component_optional_layout(shapes, node.children[index], error);
                        if (!optional) return false;
                        words[offset] = optional->present;
                        words[offset + optional->payload_offset] =
                            std::bit_cast<std::uint64_t>(metadata->modified_unix_seconds);
                    } else if (field == "modifiedUnixMilliseconds") {
                        const auto optional = component_optional_layout(shapes, node.children[index], error);
                        if (!optional) return false;
                        words[offset] = optional->present;
                        words[offset + optional->payload_offset] =
                            std::bit_cast<std::uint64_t>(metadata->modified_unix_milliseconds);
                    }
                }
                return publish(op.result, words, error);
            }
            error="filesystem operation returned an unsupported native result";return false;
        }
        if (host.module_index == vj_http_host_module && identity == VJCompilerHostIdentity::HttpServerAddress) {
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty()) return false;
            const auto registry = http_servers();
            const auto server = registry->read(input, error);
            auto output = server ? ValueConstruction::create(program_->shapes(), roots_, binding.result_word, error) : nullptr;
            if (!output || !registry->address(server, binding.result_word, *output, error)) return false;
            return output->borrow([&](auto words, std::string& detail) { return publish(op.result, words, detail); }, error);
        }
        if (host.module_index == vj_http_host_module && identity == VJCompilerHostIdentity::HttpRequestBodyTrailers) {
            if (binding.parameters.size() != 1) {
                error = "job HTTP request trailers host has an invalid admitted signature";
                return false;
            }
            const auto input = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return false;
            const auto token = std::bit_cast<std::int64_t>(input[0]);
            if (token < 0) {
                error = "HTTP request body stream token must not be negative";
                return false;
            }
            std::vector<std::pair<std::string, std::string>> trailers;
            if (!http_servers()->request_body_trailers(static_cast<std::uint64_t>(token), trailers, error))
                return false;
            const auto& graph = program_->shapes()->graph();
            const auto result_node = binding.result_word - 1;
            if (result_node >= graph.nodes().size() || graph.nodes()[result_node].kind != IR_TYPE_ARRAY ||
                graph.nodes()[result_node].children.size() != 1 ||
                graph.nodes()[graph.nodes()[result_node].children[0]].kind != IR_TYPE_STRING) {
                error = "job HTTP request trailers result is not a String array";
                return false;
            }
            const auto string_word = graph.identity(graph.nodes()[result_node].children[0]);
            if (!string_word) {
                error = "job HTTP request trailers result lacks its admitted String shape";
                return false;
            }
            std::vector<std::uint64_t> fields;
            fields.reserve(trailers.size() * 2);
            for (const auto& [name, value] : trailers) {
                const auto key = heap_->make_string(*string_word, name, error);
                const auto item = key ? heap_->make_string(*string_word, value, error) : std::nullopt;
                if (!key || !item) return false;
                fields.push_back(key->payload);
                fields.push_back(item->payload);
            }
            const auto array = heap_->make_array_owned(binding.result_word, fields.size(), std::move(fields), error);
            return array && publish(op.result, std::array<std::uint64_t, 1>{array->payload}, error);
        }
        if(host.module_index==vj_http_host_module && identity==VJCompilerHostIdentity::HttpRateLimitConsume){
            if(binding.parameters.size()!=4 || binding.result_word!=rate_limit_result_word_){
                error="job HTTP rate-limit host has an invalid admitted signature";return false;
            }
            const auto read_string=[&](std::size_t index)->std::optional<std::string_view>{
                const auto words=frame.read(expected_body->call_arguments[op.first_call_argument+index].value,error);
                if(!error.empty() || words.size()!=1)return {};
                return heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),words[0]},error);
            };
            const auto scope=read_string(0);if(!scope)return false;
            const auto remote=read_string(1);if(!remote)return false;
            const auto window_words=frame.read(expected_body->call_arguments[op.first_call_argument+2].value,error);
            if(!error.empty() || window_words.size()!=1)return false;
            const auto maximum_words=frame.read(expected_body->call_arguments[op.first_call_argument+3].value,error);
            if(!error.empty() || maximum_words.size()!=1)return false;
            const auto shape=binding.result_word-1;
            const auto& node=program_->shapes()->graph().nodes()[shape];
            const auto& layout=program_->shapes()->layouts()[shape];
            if(layout.kind!=ValueLayoutKind::Record || node.children.size()!=3 || layout.words==0){
                error="job HTTP rate-limit host lacks its canonical decision layout";return false;
            }
            std::vector<std::uint64_t> words(layout.words,0);
            const bool profile_lock = profile_rate_limit_ && shared_rate_limits_;
            using Clock = std::chrono::steady_clock;
            const auto wait_start = profile_lock ? Clock::now() : Clock::time_point{};
            std::unique_lock<std::mutex> lock;
            auto* store = &rate_limits_;
            if (shared_rate_limits_) {
                lock = std::unique_lock(shared_rate_limits_->mutex);
                store = &shared_rate_limits_->store;
            }
            const auto hold_start = profile_lock ? Clock::now() : Clock::time_point{};
            auto prepared=store->prepare_consume(*scope,*remote,
                std::bit_cast<std::int64_t>(window_words[0]),
                std::bit_cast<std::int64_t>(maximum_words[0]),error);
            if(!prepared)return false;
            const auto& decision=prepared->decision();
            words[layout.child_offsets[0]]=decision.allowed?1u:0u;
            words[layout.child_offsets[1]]=std::bit_cast<std::uint64_t>(decision.remaining);
            words[layout.child_offsets[2]]=std::bit_cast<std::uint64_t>(decision.retry_after_milliseconds);
            if(!publish(op.result,words,error))return false;
            prepared->commit();
            if (profile_lock) {
                const auto hold_end = Clock::now();
                lock.unlock();
                const auto wait = std::chrono::duration_cast<std::chrono::nanoseconds>(hold_start - wait_start);
                const auto hold = std::chrono::duration_cast<std::chrono::nanoseconds>(hold_end - hold_start);
                ++rate_limit_samples_;
                rate_limit_wait_sum_ += wait;
                rate_limit_hold_sum_ += hold;
                rate_limit_wait_max_ = std::max(rate_limit_wait_max_, wait);
                rate_limit_hold_max_ = std::max(rate_limit_hold_max_, hold);
            }
            return true;
        }
        if (host.module_index == vj_http_router_host_module &&
            identity == VJCompilerHostIdentity::HttpRouteCompile) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "job route compilation requires two admitted String arrays";
                return false;
            }
            const auto method_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || method_words.size() != 1) return false;
            const auto pattern_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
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
            (identity == VJCompilerHostIdentity::HttpRouteMatch ||
             identity == VJCompilerHostIdentity::HttpRouteResolve)) {
            if (binding.parameters.size() != 3 || op.call_argument_count != 3) {
                error = "job route matching requires an index, method and path";
                return false;
            }
            const auto index_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || index_words.size() != 1) return false;
            const auto method_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || method_words.size() != 1) return false;
            const auto path_words = frame.read(expected_body->call_arguments[op.first_call_argument + 2].value, error);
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
            const auto result = resource->index().resolve(*method, *path, route_scratch_)
                .encoded(identity == VJCompilerHostIdentity::HttpRouteResolve);
            return publish(op.result, std::array<std::uint64_t, 1>{std::bit_cast<std::uint64_t>(result)}, error);
        }
        if(host.module_index==vj_url_host_module && identity==VJCompilerHostIdentity::UrlParseQueryPairs){
            const auto input=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);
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
            const auto decoded_pairs=url_detail::parse_query_pairs(*text);
            std::vector<std::uint64_t> pairs;
            pairs.reserve(decoded_pairs.size());
            for(const auto& [decoded_name,decoded_content]:decoded_pairs){
                auto key=heap_->make_string(*element,decoded_name,error);if(!key)return false;
                auto value=heap_->make_string(*element,decoded_content,error);if(!value)return false;
                const std::uint64_t fields[]{key->payload,value->payload};
                auto pair_value=heap_->make_array(*pair,2,fields,error);if(!pair_value)return false;
                pairs.push_back(pair_value->payload);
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
            const auto input=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);
            if(!error.empty() || input.size()!=1)return false;
            const auto text=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),input[0]},error);
            if(!text)return false;
            const auto decoded=url_detail::decode_path_segment(*text);
            auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);
            if(!output)return false;
            const auto shape=binding.result_word-1;
            const auto optional=component_optional_layout(*program_->shapes(),shape,error);
            if(!optional)return false;
            std::vector<std::uint64_t> words(program_->shapes()->layouts()[shape].words,0);
            if(decoded){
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
            if(vj_sodium_init_once()!=0){error="libsodium initialization failed";return false;}
            std::array<unsigned char,16> bytes{};crypto_uuid_random_block(bytes);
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
                const auto words=frame.read(expected_body->call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;
                const auto text=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),words[0]},error);if(!text)return false;texts[i]=*text;
            }
            if(vj_sodium_init_once()!=0){error="libsodium initialization failed";return false;}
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
        if(identity==VJCompilerHostIdentity::WriteStdout || identity==VJCompilerHostIdentity::WriteStderr){
            if(binding.parameters.size()!=1){error="job stdout host has an invalid admitted arity";return false;}
            const auto words=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            const auto bytes=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),words[0]},error);if(!bytes)return false;
            return complete_effect([&](std::string& detail){return native_write_stdout(identity == VJCompilerHostIdentity::WriteStderr ? stderr : output_,*bytes,detail);},error);
        }
        if(host.module_index==vj_clock_host_module){
            if(identity==VJCompilerHostIdentity::ClockSleep){
                if(!timers_ || !tasks_){error="job clock host has no admitted timer owner";return false;}
                const auto delay=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);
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
        if (host.module_index == vj_process_host_module &&
            identity >= VJCompilerHostIdentity::ProcessSpawn &&
            identity <= VJCompilerHostIdentity::ProcessClose) {
            if (!child_process_) { error = "child process host has no Task bridge"; return false; }
            const auto scalar = [&](std::size_t index) -> std::optional<std::uint64_t> {
                const auto slot = expected_body->call_arguments[op.first_call_argument + index].value;
                const auto words = frame.read(slot, error);
                if (!error.empty() || words.size() != 1) return {};
                return words[0];
            };
            if (identity == VJCompilerHostIdentity::ProcessSpawn) {
                const auto executable_word = scalar(0), arguments_word = scalar(1), cwd_word = scalar(2);
                if (!executable_word || !arguments_word || !cwd_word) return false;
                const auto executable = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), *executable_word}, error);
                if (!executable) return false;
                const auto cwd = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), *cwd_word}, error);
                if (!cwd) return false;
                const auto array = heap_->array_view(binding.parameters[1] - 1,
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), *arguments_word}, error);
                if (!array) return false;
                std::vector<std::string> arguments;
                arguments.reserve(array->size());
                for (std::size_t i = 0; i < array->size(); ++i) {
                    const auto element = array->get(i);
                    if (!element || element->size() != 1) {
                        error = "child process arguments require strings";
                        return false;
                    }
                    const auto text = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), (*element)[0]}, error);
                    if (!text) return false;
                    arguments.emplace_back(*text);
                }
                const auto child = child_process_->spawn(*executable, arguments, *cwd, error);
                return child && publish(op.result, std::array<std::uint64_t, 1>{*child}, error);
            }
            const auto child = scalar(0);
            if (!child) return false;
            if (identity == VJCompilerHostIdentity::ProcessClose) {
                const bool closed = child_process_->close_child(*child, error);
                if (!error.empty()) return false;
                return publish(op.result, std::array<std::uint64_t, 1>{closed}, error);
            }
            ComponentChildProcessTaskBridge::Kind kind;
            std::size_t max_bytes = 0;
            std::span<const std::uint8_t> input;
            if (identity == VJCompilerHostIdentity::ProcessReadStdout ||
                identity == VJCompilerHostIdentity::ProcessReadStderr) {
                const auto count = scalar(1);
                if (!count) return false;
                const auto signed_count = std::bit_cast<std::int64_t>(*count);
                if (signed_count <= 0 || signed_count > 65536) {
                    error = "child read maxBytes must be in 1..65536";
                    return false;
                }
                max_bytes = static_cast<std::size_t>(signed_count);
                kind = identity == VJCompilerHostIdentity::ProcessReadStdout
                    ? ComponentChildProcessTaskBridge::Kind::ReadStdout
                    : ComponentChildProcessTaskBridge::Kind::ReadStderr;
            } else if (identity == VJCompilerHostIdentity::ProcessWriteStdin) {
                const auto data = scalar(1);
                if (!data) return false;
                const auto bytes = heap_->bytes({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), *data}, error);
                if (!bytes) return false;
                input = *bytes;
                kind = ComponentChildProcessTaskBridge::Kind::WriteStdin;
            } else if (identity == VJCompilerHostIdentity::ProcessCloseStdin) {
                kind = ComponentChildProcessTaskBridge::Kind::CloseStdin;
            } else {
                kind = ComponentChildProcessTaskBridge::Kind::Wait;
            }
            const auto task = child_process_->submit(*child, kind, max_bytes, input,
                binding.result_word, error);
            return task && publish(op.result, std::array<std::uint64_t, 1>{task->payload}, error);
        }
        if(host.module_index==vj_gc_host_module){
            if(identity==VJCompilerHostIdentity::GcMetric){
                if(op.call_argument_count!=1){error="GC metric requires one integer argument";return false;}
                const auto words=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);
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
        if(host.module_index==vj_fs_async_host_module || host.module_index==vj_https_host_module){
            if(!tasks_ || !filesystem_task_word_){error="job filesystem host has no admitted Task owner";return false;}
            const auto path_words=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            const auto path=heap_->string({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),path_words[0]},error);if(!path)return false;
            std::span<const std::uint8_t> bytes;
            if(binding.parameters.size()==2){
                const auto data=frame.read(expected_body->call_arguments[op.first_call_argument+1].value,error);if(!error.empty())return false;
                const auto view=heap_->bytes({VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),data[0]},error);if(!view)return false;bytes=*view;
            }
            auto& service = host.module_index == vj_https_host_module ? https_ : filesystem_;
            if(!service){
                service=ComponentFilesystemService::create(program_->shapes(),references_,roots_,tasks_,filesystem_task_word_,error,
                    2,256,4097ULL * 1024 * 1024,filesystem_ownership_);
                if(!service || !service->set_wakeup(wake_,error))return false;
            }
            const auto task=service->submit(identity,*path,bytes,error,
                identity == VJCompilerHostIdentity::HttpsTransfer ? filesystem_.get() : nullptr);if(!task)return false;
            return publish(op.result,std::array<std::uint64_t,1>{task->payload},error);
        }
        if(host.module_index==vj_db_host_module){
            if(!database_){error="job database host has no admitted database capability";return false;}
            std::array<std::span<const std::uint64_t>,3> arguments;
            if(binding.parameters.size()>arguments.size()){error="job database argument count is invalid";return false;}
            for(std::size_t i=0;i<binding.parameters.size();++i){
                arguments[i]=frame.read(expected_body->call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;
            }
            if (identity == VJCompilerHostIdentity::DbObserveRevision) {
                if (binding.parameters.size() != 1 || arguments[0].size() != 1) {
                    error = "database observation requires one database capability";
                    return false;
                }
                const auto shape = binding.result_word - 1;
                const auto optional = component_optional_layout(*program_->shapes(), shape, error);
                if (!optional) return false;
                std::optional<std::int64_t> token;
                if (!database_->observe_revision(arguments[0][0], token, error)) return false;
                std::array<std::uint64_t, 2> words{optional->absent, 0};
                if (token) {
                    words[0] = optional->present;
                    words[1] = std::bit_cast<std::uint64_t>(*token);
                }
                return publish(op.result, words, error);
            }
            auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);if(!output)return false;
            const auto& graph=program_->shapes()->graph();
            if(identity==VJCompilerHostIdentity::DbQuerySync){
                if(!database_->query_sync(identity,std::span(arguments).first(binding.parameters.size()),*output,error))return false;
            }else if(!database_->submit(identity,std::span(arguments).first(binding.parameters.size()),*output,error,diagnostic_request_id_))return false;
            if(graph.nodes()[binding.result_word-1].kind==IR_TYPE_VOID)return true;
            return output->borrow([&](auto words,std::string& detail){return publish(op.result,words,detail);},error);
        }
        if(ComponentProcessEnvironment::supports(identity)){
            if(!environment_){error="job environment host has no captured process snapshot";return false;}
            std::array<std::span<const std::uint64_t>,3> arguments;
            if(binding.parameters.size()>arguments.size()){error="job environment argument count is invalid";return false;}
            for(std::size_t i=0;i<binding.parameters.size();++i){
                arguments[i]=frame.read(expected_body->call_arguments[op.first_call_argument+i].value,error);if(!error.empty())return false;
            }
            const auto& graph=program_->shapes()->graph();
            const bool void_result=graph.nodes()[binding.result_word-1].kind==IR_TYPE_VOID;
            auto output=ValueConstruction::create(program_->shapes(),roots_,binding.result_word,error);if(!output)return false;
            if(identity==VJCompilerHostIdentity::ProcessOnUncaughtException &&
                (binding.parameters.size()!=1 || op.call_argument_count!=1)){
                error="uncaughtException registration requires one checked listener";return false;
            }
            const auto callable_word=identity==VJCompilerHostIdentity::ProcessOnUncaughtException
                ? binding.parameters.front() : 0;
            if(!environment_->execute(identity,std::span(arguments).first(binding.parameters.size()),
                binding.result_word,*output,error,callable_word))return false;
            if(void_result)return true;
            return output->borrow([&](auto words,std::string& detail){return publish(op.result,words,detail);},error);
        }
        if (host.module_index == vj_json_host_module && identity == VJCompilerHostIdentity::JsonPretty) {
            if (binding.parameters.size() != 1 || op.call_argument_count != 1) {
                error = "component JSON pretty print has an invalid admitted signature"; return false;
            }
            const auto words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || words.size() != 1) return false;
            const auto input = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, error);
            if (!input) return false;
            std::string buffer(*input);
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(buffer.data(), buffer.size(), YYJSON_READ_NOFLAG, nullptr, nullptr), yyjson_doc_free);
            std::size_t length = 0;
            std::unique_ptr<char, decltype(&std::free)> output(
                document ? yyjson_write(document.get(), YYJSON_WRITE_PRETTY, &length) : nullptr, std::free);
            const auto result = heap_->make_string(binding.result_word,
                output ? std::string_view(output.get(), length) : std::string_view{}, error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module && identity == VJCompilerHostIdentity::JsonArrayCreate) {
            const auto& graph = program_->shapes()->graph();
            for (std::uint32_t id = 0; id < graph.nodes().size(); ++id) {
                const auto& node = graph.nodes()[id];
                if (node.kind != IR_TYPE_ARRAY || node.children.size() != 1 ||
                    graph.nodes()[node.children[0]].kind != IR_TYPE_ANY || node.array_fixed_length) continue;
                const auto word = graph.identity(id);
                if (!word) continue;
                const auto array = heap_->make_array(*word, 0, {}, error);
                if (!array) return false;
                const std::array<std::uint64_t, 1> words{array->payload};
                const auto boxed = heap_->make_any(binding.result_word, *word, words, error);
                return boxed && publish(op.result, std::array<std::uint64_t, 1>{boxed->payload}, error);
            }
            error = "component JSON array creation lacks its checked array type";
            return false;
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonAsObject) {
            if (binding.parameters.size() != 1 || op.call_argument_count != 1 || !json_dynamic_) {
                error = "component JSON object conversion requires its checked dynamic codec";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            const auto& graph = program_->shapes()->graph();
            if (!binding.result_word || binding.result_word > graph.nodes().size() ||
                graph.nodes()[binding.result_word - 1].kind != IR_TYPE_ANY) {
                error = "component JSON object conversion lacks its checked result type";
                return false;
            }
            const auto nominal_node = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto nominal_word = nominal_node ? graph.identity(*nominal_node) : std::nullopt;
            if (!nominal_word) {
                error = "component JSON object conversion lacks its checked JsonObject resource type";
                return false;
            }
            if (nominal_word && input->dynamic_type_word == *nominal_word) {
                if (input->words.size() != 1) {
                    error = "component JSON object conversion received an invalid object shape";
                    return false;
                }
                const auto boxed = heap_->make_any(binding.result_word,
                    input->dynamic_type_word, input->words, error);
                return boxed && publish(op.result,
                    std::array<std::uint64_t, 1>{boxed->payload}, error);
            }
            std::string encoded;
            if (!json_dynamic_->stringify_dynamic(
                    input->dynamic_type_word - 1, input->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
            auto resource = std::make_shared<ComponentJsonObjectResource>(
                static_cast<std::uint32_t>(VJCompilerHostType::JsonObject));
            if (root && yyjson_is_obj(root)) {
                auto iterator = yyjson_obj_iter_with(root);
                yyjson_val* key = nullptr;
                while ((key = yyjson_obj_iter_next(&iterator))) {
                    auto* value = yyjson_obj_iter_get_val(key);
                    std::size_t value_length = 0;
                    std::unique_ptr<char, decltype(&std::free)> serialized(
                        value ? yyjson_val_write(value, YYJSON_WRITE_NOFLAG, &value_length) : nullptr,
                        std::free);
                    if (!serialized) {
                        error = "component JSON object conversion serialization failed";
                        return false;
                    }
                    resource->set(std::string_view(yyjson_get_str(key), yyjson_get_len(key)),
                        std::string(serialized.get(), value_length));
                }
            } else if (!document && parse_error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
                error = "component JSON object conversion allocation failed";
                return false;
            }
            const auto result = heap_->make_resource(*nominal_word, std::move(resource), error);
            if (!result) return false;
            const std::array<std::uint64_t, 1> object_words{result->payload};
            const auto boxed = heap_->make_any(binding.result_word, *nominal_word, object_words, error);
            return boxed && publish(op.result,
                std::array<std::uint64_t, 1>{boxed->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonObjectCreate) {
            const auto nominal_node = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto nominal_word = nominal_node
                ? program_->shapes()->graph().identity(*nominal_node) : std::nullopt;
            if (!nominal_word || binding.result_word != *nominal_word) {
                error = "component JSON object creation lacks its checked JsonObject resource type";
                return false;
            }
            auto resource = std::make_shared<ComponentJsonObjectResource>(
                static_cast<std::uint32_t>(VJCompilerHostType::JsonObject));
            const auto value = heap_->make_resource(*nominal_word, std::move(resource), error);
            if (!value) return false;
            return publish(op.result, std::array<std::uint64_t, 1>{value->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonObjectGetIntPairDefault) {
            if (binding.parameters.size() != 4 || op.call_argument_count != 4 || !json_dynamic_) {
                error = "component JSON integer-pair lookup requires its checked dynamic codec";
                return false;
            }
            std::array<std::span<const std::uint64_t>, 4> arguments;
            for (std::size_t index = 0; index < arguments.size(); ++index) {
                arguments[index] = frame.read(
                    expected_body->call_arguments[op.first_call_argument + index].value, error);
                if (!error.empty() || arguments[index].size() != 1) return false;
            }
            const auto object = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), arguments[0][0]}, error);
            const auto first = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), arguments[1][0]}, error);
            const auto second = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), arguments[2][0]}, error);
            if (!object || !first || !second) return false;
            const auto fallback = std::bit_cast<std::int64_t>(arguments[3][0]);
            const auto lookup = [&](yyjson_val* root) -> std::optional<std::int64_t> {
                if (!root || !yyjson_is_obj(root)) return std::nullopt;
                std::string key;
                key.reserve(first->size() + second->size() + 1);
                key.append(*first).push_back(' ');
                key.append(*second);
                auto* value = yyjson_obj_getn(root, key.data(), key.size());
                if (!value || !yyjson_is_num(value)) return std::nullopt;
                return static_cast<std::int64_t>(yyjson_get_num(value));
            };
            std::string encoded;
            if (!json_dynamic_->stringify_dynamic(
                    object->dynamic_type_word - 1, object->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            if (!document && parse_error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
                error = "component JSON integer-pair lookup allocation failed";
                return false;
            }
            const auto value = lookup(document ? yyjson_doc_get_root(document.get()) : nullptr);
            return publish(op.result, std::array<std::uint64_t, 1>{
                std::bit_cast<std::uint64_t>(value.value_or(fallback))}, error);
        }
        if (host.module_index == vj_json_host_module && identity == VJCompilerHostIdentity::JsonCloneValue) {
            if (binding.parameters.size() != 1 || op.call_argument_count != 1) {
                error = "component JSON clone has an invalid admitted signature"; return false;
            }
            const auto words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || words.size() != 1) return false;
            const auto input = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, error);
            if (!input) return false;
            std::vector<std::uint64_t> copy;
            bool supported = false;
            if (!ComponentJson::clone_dynamic(heap_, input->dynamic_type_word - 1, input->words,
                    copy, supported, error)) return false;
            if (!supported) return publish_json_item(nullptr);
            const auto result = heap_->make_any(binding.result_word, input->dynamic_type_word, copy, error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonDynamicLength) {
            if (binding.parameters.size() != 1 || op.call_argument_count != 1) {
                error = "component dynamic length has an invalid admitted signature";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input || !input->dynamic_type_word) return false;
            const auto shape = input->dynamic_type_word - 1;
            const auto& graph = program_->shapes()->graph();
            if (shape >= graph.nodes().size()) {
                error = "component dynamic length has an invalid checked value type";
                return false;
            }
            const VjValue value{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input->words[0]};
            std::size_t length = 0;
            switch (graph.nodes()[shape].kind) {
            case IR_TYPE_STRING: {
                const auto text = heap_->string(value, error);
                if (!text) return false;
                length = text->size();
                break;
            }
            case IR_TYPE_ARRAY: {
                const auto count = heap_->array_count(value, error);
                if (!count) return false;
                length = *count;
                break;
            }
            case IR_TYPE_BYTES: {
                const auto bytes = heap_->bytes(value, error);
                if (!bytes) return false;
                length = bytes->size();
                break;
            }
            case IR_TYPE_STRUCT: {
                const auto object_shape = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
                const auto object_word = object_shape ? graph.identity(*object_shape) : std::nullopt;
                if (object_word && input->dynamic_type_word == *object_word) {
                    const auto resource = std::dynamic_pointer_cast<ComponentJsonObjectResource>(
                        heap_->resource(value, *object_word, error));
                    if (!resource) {
                        if (error.empty()) error = "component JSON object value has an invalid resource owner";
                        return false;
                    }
                    length = resource->fields().size();
                } else if (json_dynamic_) {
                    std::string encoded;
                    if (!json_dynamic_->stringify_dynamic(shape, input->words, encoded, error)) return false;
                    yyjson_read_err parse_error{};
                    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                        yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                            nullptr, &parse_error), yyjson_doc_free);
                    auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
                    if (root && yyjson_is_obj(root)) length = yyjson_obj_size(root);
                    else if (root && yyjson_is_arr(root)) length = yyjson_arr_size(root);
                }
                break;
            }
            default:
                return publish(op.result, std::array<std::uint64_t, 1>{0}, error);
            }
            return publish(op.result, std::array<std::uint64_t, 1>{length}, error);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonObjectGetValue ||
             identity == VJCompilerHostIdentity::JsonObjectGetBool || identity == VJCompilerHostIdentity::JsonObjectGetInt || identity == VJCompilerHostIdentity::JsonObjectHas)) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2 || !json_ || !json_dynamic_) {
                error = "component JSON object lookup requires its checked dynamic codecs";
                return false;
            }
            const auto object_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            const auto key_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || object_words.size() != 1 || key_words.size() != 1) return false;
            const auto object = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object_words[0]}, error);
            const auto key = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, error);
            if (!object || !key) return false;
            const auto object_shape = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto object_word = object_shape ? program_->shapes()->graph().identity(*object_shape) : std::nullopt;
            const auto& graph = program_->shapes()->graph();
            const bool dynamic_object = object->dynamic_type_word &&
                object->dynamic_type_word <= graph.nodes().size() &&
                graph.nodes()[object->dynamic_type_word - 1].kind == IR_TYPE_DYNAMIC_OBJECT;
            std::optional<VjValue> object_field;
            if (dynamic_object) {
                object_field = heap_->dynamic_object_field(
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]}, *key, error);
                if (!error.empty()) return false;
                if (object_field && identity == VJCompilerHostIdentity::JsonObjectGetValue)
                    return publish(op.result, std::array<std::uint64_t, 1>{object_field->payload}, error);
                if (identity == VJCompilerHostIdentity::JsonObjectHas)
                    return publish(op.result, std::array<std::uint64_t, 1>{object_field ? 1u : 0u}, error);
                if (identity != VJCompilerHostIdentity::JsonObjectGetValue) {
                    std::uint64_t result = 0;
                    if (object_field) {
                        const auto field = heap_->any_view(binding.parameters[0] - 1, *object_field, error);
                        if (!field) return false;
                        const auto kind = graph.nodes()[field->dynamic_type_word - 1].kind;
                        if (identity == VJCompilerHostIdentity::JsonObjectGetBool && kind == IR_TYPE_I1)
                            result = field->words[0] ? 1 : 0;
                        if (identity == VJCompilerHostIdentity::JsonObjectGetInt) {
                            if (kind == IR_TYPE_I64) result = field->words[0];
                            else if (kind == IR_TYPE_F64) {
                                const auto number = std::bit_cast<double>(field->words[0]);
                                if (std::isfinite(number) && number >= -0x1p63 && number < 0x1p63)
                                    result = std::bit_cast<std::uint64_t>(static_cast<std::int64_t>(number));
                            }
                        }
                    }
                    return publish(op.result, std::array<std::uint64_t, 1>{result}, error);
                }
                return publish_json_item(nullptr);
            }
            if (object_word && object->dynamic_type_word == *object_word) {
                const auto dynamic = heap_->json_dynamic_field(
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]}, *key, error);
                if (!error.empty()) return false;
                if (dynamic) {
                    if (identity == VJCompilerHostIdentity::JsonObjectGetValue)
                        return publish(op.result, std::array<std::uint64_t, 1>{dynamic->payload}, error);
                    return publish(op.result, std::array<std::uint64_t, 1>{
                        identity == VJCompilerHostIdentity::JsonObjectHas ? 1u : 0u}, error);
                }
            }
            std::string encoded;
            bool direct_field = false;
            if (object_word && object->dynamic_type_word == *object_word) {
                const auto resource = std::dynamic_pointer_cast<ComponentJsonObjectResource>(heap_->resource(
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]}, *object_word, error));
                if (!resource) return false;
                const auto field = std::find_if(resource->fields().begin(), resource->fields().end(),
                    [&](const auto& candidate) { return candidate.key == *key; });
                if (field != resource->fields().end()) { encoded = field->encoded_value; direct_field = true; }
            } else if (!json_dynamic_->stringify_dynamic(
                    object->dynamic_type_word - 1, object->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            if (!document && parse_error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
                error = "component JSON object lookup allocation failed";
                return false;
            }
            auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
            auto* item = direct_field ? root : root && yyjson_is_obj(root)
                ? yyjson_obj_getn(root, key->data(), key->size()) : nullptr;
            if (identity == VJCompilerHostIdentity::JsonObjectHas)
                return publish(op.result, std::array<std::uint64_t, 1>{item ? 1u : 0u}, error);
            if (identity == VJCompilerHostIdentity::JsonObjectGetBool)
                return publish(op.result, std::array<std::uint64_t, 1>{item && yyjson_is_bool(item) && yyjson_get_bool(item) ? 1u : 0u}, error);
            if (identity == VJCompilerHostIdentity::JsonObjectGetInt) {
                std::int64_t number = 0;
                if (item && yyjson_is_int(item)) number = yyjson_get_sint(item);
                else if (item && yyjson_is_real(item)) {
                    const auto value = yyjson_get_real(item);
                    if (std::isfinite(value) && value >= -0x1p63 && value < 0x1p63)
                        number = static_cast<std::int64_t>(value);
                }
                return publish(op.result, std::array<std::uint64_t, 1>{std::bit_cast<std::uint64_t>(number)}, error);
            }
            return publish_json_item(item);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonObjectKeys ||
             identity == VJCompilerHostIdentity::JsonObjectKeyCount)) {
            if (binding.parameters.size() != 1 || op.call_argument_count != 1) {
                error = "component JSON object inspection has an invalid admitted signature";
                return false;
            }
            const auto object_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || object_words.size() != 1) return false;
            const auto object = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object_words[0]}, error);
            if (!object) return false;
            const auto expected_object_shape = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto expected_object_word = expected_object_shape
                ? program_->shapes()->graph().identity(*expected_object_shape) : std::nullopt;
            const auto object_type = std::find_if(program_->shapes()->graph().nodes().begin(),
                program_->shapes()->graph().nodes().end(), [](const auto& node) {
                    return node.kind == IR_TYPE_ANY;
                });
            const auto object_word = object_type == program_->shapes()->graph().nodes().end()
                ? std::optional<std::uint32_t>{}
                : program_->shapes()->graph().identity(static_cast<std::uint32_t>(
                    object_type - program_->shapes()->graph().nodes().begin()));
            std::vector<std::string> names;
            const auto& object_graph = program_->shapes()->graph();
            if (object->dynamic_type_word && object->dynamic_type_word <= object_graph.nodes().size() &&
                object_graph.nodes()[object->dynamic_type_word - 1].kind == IR_TYPE_DYNAMIC_OBJECT) {
                const auto fields = heap_->dynamic_object_fields(
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]}, error);
                if (!fields) return false;
                names.reserve(fields->size());
                for (const auto& field : *fields) names.push_back(field.name);
            } else if ((expected_object_word && object->dynamic_type_word == *expected_object_word) ||
                (object_word && object->dynamic_type_word == *object_word)) {
                const auto resource = std::dynamic_pointer_cast<ComponentJsonObjectResource>(heap_->resource(
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]}, object->dynamic_type_word, error));
                if (!resource) {
                    if (error.empty()) error = "component JSON object value has an invalid resource owner";
                    return false;
                }
                names.reserve(resource->fields().size());
                for (const auto& field : resource->fields()) names.push_back(field.key);
            } else {
                if (!json_dynamic_) { error = "component JSON object inspection lacks its dynamic codec"; return false; }
                std::string encoded;
                if (!json_dynamic_->stringify_dynamic(object->dynamic_type_word - 1,
                        object->words, encoded, error)) return false;
                yyjson_read_err parse_error{};
                std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                    yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                        nullptr, &parse_error), yyjson_doc_free);
                auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
                if (root && yyjson_is_obj(root)) {
                    size_t index, maximum;
                    yyjson_val *key, *value;
                    yyjson_obj_foreach(root, index, maximum, key, value) {
                        names.emplace_back(yyjson_get_str(key), yyjson_get_len(key));
                    }
                }
            }
            if (identity == VJCompilerHostIdentity::JsonObjectKeyCount)
                return publish(op.result, std::array<std::uint64_t, 1>{names.size()}, error);
            std::vector<std::uint64_t> keys;
            keys.reserve(names.size());
            std::optional<std::uint32_t> string_word;
            const auto& graph = program_->shapes()->graph();
            for (std::uint32_t node = 0; node < graph.nodes().size(); ++node) {
                if (graph.nodes()[node].kind == IR_TYPE_STRING) {
                    string_word = graph.identity(node);
                    break;
                }
            }
            if (!string_word) { error = "component JSON object keys lack the checked String type"; return false; }
            for (const auto& name : names) {
                const auto key = heap_->make_string(*string_word, name, error);
                if (!key) return false;
                keys.push_back(key->payload);
            }
            const auto result = heap_->make_array_owned(binding.result_word, keys.size(), std::move(keys), error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonLegacyGetInt) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "component JSON integer lookup has an invalid admitted signature";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            const auto path_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || path_words.size() != 1) return false;
            const auto path = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), path_words[0]}, error);
            if (!path) return false;
            std::string input_buffer(*input);
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(input_buffer.data(), input_buffer.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* value = document ? yyjson_doc_get_root(document.get()) : nullptr;
            bool found = value != nullptr;
            std::size_t cursor = 0;
            while (found && cursor < path->size()) {
                if ((*path)[cursor] == '.') { ++cursor; continue; }
                if ((*path)[cursor] == '[') {
                    const auto close = path->find(']', cursor + 1);
                    if (close == std::string::npos || !yyjson_is_arr(value)) { found = false; break; }
                    std::size_t index = 0;
                    const auto parsed = std::from_chars(path->data() + cursor + 1,
                        path->data() + close, index);
                    if (parsed.ec != std::errc{} || parsed.ptr != path->data() + close) { found = false; break; }
                    value = yyjson_arr_get(value, index);
                    found = value != nullptr;
                    cursor = close + 1;
                    continue;
                }
                const auto start = cursor;
                while (cursor < path->size() && (*path)[cursor] != '.' && (*path)[cursor] != '[') ++cursor;
                if (!yyjson_is_obj(value)) { found = false; break; }
                value = yyjson_obj_getn(value, path->data() + start, cursor - start);
                found = value != nullptr;
            }
            std::int64_t result = 0;
            if (found && yyjson_is_int(value)) result = yyjson_get_sint(value);
            else if (found && yyjson_is_real(value)) {
                const auto number = yyjson_get_real(value);
                if (std::isfinite(number) && number >= -0x1p63 && number < 0x1p63)
                    result = static_cast<std::int64_t>(number);
            }
            return publish(op.result, std::array<std::uint64_t, 1>{
                static_cast<std::uint64_t>(result)}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonLegacyValues) {
            if (binding.parameters.size() != 1 || op.call_argument_count != 1) {
                error = "component JSON values projection has an invalid admitted signature";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            std::string input_buffer(*input);
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> source_document(
                yyjson_read_opts(input_buffer.data(), input_buffer.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* root = source_document ? yyjson_doc_get_root(source_document.get()) : nullptr;
            std::string projection = "[]";
            if (root && yyjson_is_obj(root)) {
                std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)> output_document(
                    yyjson_mut_doc_new(nullptr), yyjson_mut_doc_free);
                auto* values = output_document ? yyjson_mut_arr(output_document.get()) : nullptr;
                if (!values) { error = "component JSON values projection allocation failed"; return false; }
                yyjson_mut_doc_set_root(output_document.get(), values);
                auto iterator = yyjson_obj_iter_with(root);
                yyjson_val* key = nullptr;
                while ((key = yyjson_obj_iter_next(&iterator))) {
                    auto* source_value = yyjson_obj_iter_get_val(key);
                    auto* copy = source_value
                        ? yyjson_val_mut_copy(output_document.get(), source_value) : nullptr;
                    if (!copy || !yyjson_mut_arr_append(values, copy)) {
                        error = "component JSON values projection allocation failed";
                        return false;
                    }
                }
                std::size_t length = 0;
                std::unique_ptr<char, decltype(&std::free)> serialized(
                    yyjson_mut_write(output_document.get(), YYJSON_WRITE_NOFLAG, &length), std::free);
                if (!serialized) { error = "component JSON values serialization failed"; return false; }
                projection.assign(serialized.get(), length);
            }
            const auto result = heap_->make_string(binding.result_word, projection, error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonLegacyGet || identity == VJCompilerHostIdentity::JsonLegacyHas)) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "component JSON path lookup has an invalid admitted signature";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            const auto path_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || path_words.size() != 1) return false;
            const auto path = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), path_words[0]}, error);
            if (!path) return false;

            std::string input_buffer(*input);
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(input_buffer.data(), input_buffer.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* value = document ? yyjson_doc_get_root(document.get()) : nullptr;
            bool found = value != nullptr;
            std::size_t cursor = 0;
            while (found && cursor < path->size()) {
                if ((*path)[cursor] == '.') { ++cursor; continue; }
                if ((*path)[cursor] == '[') {
                    const auto close = path->find(']', cursor + 1);
                    if (close == std::string::npos || !yyjson_is_arr(value)) { found = false; break; }
                    std::size_t index = 0;
                    const auto* first = path->data() + cursor + 1;
                    const auto* last = path->data() + close;
                    const auto parsed = std::from_chars(first, last, index);
                    if (parsed.ec != std::errc{} || parsed.ptr != last) { found = false; break; }
                    value = yyjson_arr_get(value, index);
                    found = value != nullptr;
                    cursor = close + 1;
                    continue;
                }
                const auto start = cursor;
                while (cursor < path->size() && (*path)[cursor] != '.' && (*path)[cursor] != '[') ++cursor;
                if (!yyjson_is_obj(value)) { found = false; break; }
                value = yyjson_obj_getn(value, path->data() + start, cursor - start);
                found = value != nullptr;
            }
            if (identity == VJCompilerHostIdentity::JsonLegacyHas)
                return publish(op.result, std::array<std::uint64_t, 1>{found ? 1u : 0u}, error);
            std::string result_text = "null";
            if (found && !yyjson_is_null(value)) {
                if (yyjson_is_str(value)) {
                    result_text.assign(yyjson_get_str(value), yyjson_get_len(value));
                } else {
                    std::size_t encoded_length = 0;
                    std::unique_ptr<char, decltype(&std::free)> encoded(
                        yyjson_val_write(value, YYJSON_WRITE_NOFLAG, &encoded_length), std::free);
                    if (!encoded) {
                        error = "component JSON path serialization allocation failed";
                        return false;
                    }
                    if (encoded) result_text.assign(encoded.get(), encoded_length);
                }
            }
            const auto result = heap_->make_string(binding.result_word, result_text, error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonGetArrayPath ||
             identity == VJCompilerHostIdentity::JsonObjectGetArray)) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2 || !json_dynamic_ || !json_) {
                error = "component JSON array path lookup requires its checked codecs";
                return false;
            }
            const auto root_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || root_words.size() != 1) return false;
            const auto root_value = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), root_words[0]}, error);
            if (!root_value) return false;
            std::string encoded;
            if (!json_dynamic_->stringify_dynamic(root_value->dynamic_type_word - 1,
                    root_value->words, encoded, error)) return false;
            const auto path_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || path_words.size() != 1) return false;
            const auto path = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), path_words[0]}, error);
            if (!path) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* value = document ? yyjson_doc_get_root(document.get()) : nullptr;
            bool found = value != nullptr;
            if (identity == VJCompilerHostIdentity::JsonObjectGetArray) {
                value = found && yyjson_is_obj(value)
                    ? yyjson_obj_getn(value, path->data(), path->size()) : nullptr;
                found = value != nullptr;
            } else {
                std::size_t cursor = 0;
                while (found && cursor < path->size()) {
                if ((*path)[cursor] == '.') { ++cursor; continue; }
                if ((*path)[cursor] == '[') {
                    const auto close = path->find(']', cursor + 1);
                    if (close == std::string::npos || !yyjson_is_arr(value)) { found = false; break; }
                    std::size_t index = 0;
                    const auto* first = path->data() + cursor + 1;
                    const auto* last = path->data() + close;
                    const auto parsed = std::from_chars(first, last, index);
                    if (parsed.ec != std::errc{} || parsed.ptr != last) { found = false; break; }
                    value = yyjson_arr_get(value, index);
                    found = value != nullptr;
                    cursor = close + 1;
                    continue;
                }
                const auto start = cursor;
                while (cursor < path->size() && (*path)[cursor] != '.' && (*path)[cursor] != '[') ++cursor;
                if (!yyjson_is_obj(value)) { found = false; break; }
                value = yyjson_obj_getn(value, path->data() + start, cursor - start);
                found = value != nullptr;
                }
            }
            std::vector<std::uint64_t> elements;
            if (found && yyjson_is_arr(value)) {
                const auto array_count = yyjson_arr_size(value);
                elements.reserve(array_count);
                const auto value_node = program_->source()->host_nominal_node(VJCompilerHostType::JsonValue);
                const auto value_word = value_node
                    ? program_->shapes()->graph().identity(*value_node) : std::nullopt;
                const auto any_node = program_->shapes()->graph().canonical_node(binding.parameters[0]);
                const auto any_word = any_node
                    ? program_->shapes()->graph().identity(*any_node) : std::nullopt;
                if (!value_word || !any_word) {
                    error = "component JSON array path lookup lacks checked Any or JsonValue types";
                    return false;
                }
                yyjson_arr_iter iterator;
                yyjson_arr_iter_init(value, &iterator);
                while (auto* item = yyjson_arr_iter_next(&iterator)) {
                    std::size_t item_length = 0;
                    std::unique_ptr<char, decltype(&std::free)> serialized(
                        yyjson_val_write(item, YYJSON_WRITE_NOFLAG, &item_length), std::free);
                    if (!serialized) {
                        error = "component JSON array path element serialization failed";
                        return false;
                    }
                    auto parsed_value = ValueConstruction::create(
                        program_->shapes(), roots_, *value_word, error);
                    if (!parsed_value || !json_->parse(
                            std::string_view(serialized.get(), item_length), *parsed_value, error)) return false;
                    const bool boxed_ok = parsed_value->borrow([&](auto words, std::string& detail) {
                        const auto boxed = heap_->make_any(*any_word, *value_word, words, detail);
                        if (!boxed) return false;
                        elements.push_back(boxed->payload);
                        return true;
                    }, error);
                    if (!boxed_ok) return false;
                }
            }
            const auto result = heap_->make_array_owned(binding.result_word,
                elements.size(), std::move(elements), error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonObjectGetTextInsensitive) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2 || !json_dynamic_) {
                error = "component JSON text lookup requires its checked dynamic codec";
                return false;
            }
            const auto object_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || object_words.size() != 1) return false;
            const auto object = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object_words[0]}, error);
            if (!object) return false;
            const auto key_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || key_words.size() != 1) return false;
            const auto requested = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, error);
            if (!requested) return false;
            const auto fold_ascii = [](unsigned char ch) {
                return ch >= 'A' && ch <= 'Z' ? static_cast<unsigned char>(ch + ('a' - 'A')) : ch;
            };
            std::string encoded;
            bool direct_field = false;
            const auto object_shape = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto object_word = object_shape ? program_->shapes()->graph().identity(*object_shape) : std::nullopt;
            if (object_word && object->dynamic_type_word == *object_word) {
                const VjValue handle{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]};
                const auto resource = std::dynamic_pointer_cast<ComponentJsonObjectResource>(
                    heap_->resource(handle, *object_word, error));
                if (!resource) return false;
                auto field = std::find_if(resource->fields().begin(), resource->fields().end(),
                    [&](const auto& candidate) { return candidate.key == *requested; });
                if (field == resource->fields().end())
                    field = std::find_if(resource->fields().begin(), resource->fields().end(), [&](const auto& candidate) {
                        if (candidate.key.size() != requested->size()) return false;
                        for (std::size_t index = 0; index < requested->size(); ++index)
                            if (fold_ascii(static_cast<unsigned char>(candidate.key[index])) !=
                                fold_ascii(static_cast<unsigned char>((*requested)[index]))) return false;
                        return true;
                    });
                if (field != resource->fields().end()) {
                    const auto dynamic = heap_->json_dynamic_field(handle, field->key, error);
                    if (!error.empty()) return false;
                    if (dynamic) {
                        const auto boxed = heap_->any_view(binding.parameters[0] - 1, *dynamic, error);
                        if (!boxed) return false;
                        bool cyclic = false, unsupported = false;
                        if (!json_dynamic_->stringify_dynamic(boxed->dynamic_type_word - 1, boxed->words,
                                encoded, error, &cyclic, &unsupported)) {
                            if (!cyclic && !unsupported) return false;
                            error.clear();
                        }
                    } else encoded = field->encoded_value;
                    direct_field = true;
                }
            } else if (!json_dynamic_->stringify_dynamic(object->dynamic_type_word - 1,
                    object->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
            yyjson_val* item = direct_field ? root : root && yyjson_is_obj(root)
                ? yyjson_obj_getn(root, requested->data(), requested->size()) : nullptr;
            if (!item && root && yyjson_is_obj(root)) {
                auto iterator = yyjson_obj_iter_with(root);
                yyjson_val* key = nullptr;
                while ((key = yyjson_obj_iter_next(&iterator))) {
                    if (yyjson_get_len(key) != requested->size()) continue;
                    const auto* candidate = yyjson_get_str(key);
                    if (!candidate) continue;
                    bool equal = true;
                    for (std::size_t index = 0; index < requested->size(); ++index) {
                        if (fold_ascii(static_cast<unsigned char>(candidate[index])) !=
                            fold_ascii(static_cast<unsigned char>((*requested)[index]))) {
                            equal = false;
                            break;
                        }
                    }
                    if (equal) {
                        item = yyjson_obj_iter_get_val(key);
                        break;
                    }
                }
            }
            std::string text;
            if (item) {
                if (yyjson_is_str(item)) {
                    text.assign(yyjson_get_str(item), yyjson_get_len(item));
                } else {
                    std::size_t length = 0;
                    std::unique_ptr<char, decltype(&std::free)> serialized(
                        yyjson_val_write(item, YYJSON_WRITE_NOFLAG, &length), std::free);
                    if (!serialized) { error = "component JSON text lookup serialization failed"; return false; }
                    text.assign(serialized.get(), length);
                }
            }
            const auto result = heap_->make_string(binding.result_word, text, error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonObjectGetStringDefault) {
            if (binding.parameters.size() != 3 || op.call_argument_count != 3 || !json_dynamic_) {
                error = "component JSON string fallback lookup requires its checked dynamic codec";
                return false;
            }
            const auto object_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || object_words.size() != 1) return false;
            const auto object = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object_words[0]}, error);
            if (!object) return false;
            const auto key_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || key_words.size() != 1) return false;
            const auto key = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, error);
            if (!key) return false;
            const auto fallback_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 2].value, error);
            if (!error.empty() || fallback_words.size() != 1) return false;
            const auto fallback = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), fallback_words[0]}, error);
            if (!fallback) return false;
            const auto& graph = program_->shapes()->graph();
            if (object->dynamic_type_word && object->dynamic_type_word <= graph.nodes().size() &&
                graph.nodes()[object->dynamic_type_word - 1].kind == IR_TYPE_DYNAMIC_OBJECT) {
                const auto field = heap_->dynamic_object_field(
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]}, *key, error);
                if (!error.empty()) return false;
                std::string_view result_text = *fallback;
                if (field) {
                    const auto value = heap_->any_view(binding.parameters[0] - 1, *field, error);
                    if (!value) return false;
                    if (graph.nodes()[value->dynamic_type_word - 1].kind == IR_TYPE_STRING) {
                        const auto text = heap_->string(
                            {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), value->words[0]}, error);
                        if (!text) return false;
                        result_text = *text;
                    }
                }
                const auto result = heap_->make_string(binding.result_word, result_text, error);
                return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
            }
            std::string encoded;
            bool direct_field = false;
            const auto object_shape = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto object_word = object_shape ? program_->shapes()->graph().identity(*object_shape) : std::nullopt;
            if (object_word && object->dynamic_type_word == *object_word) {
                const VjValue handle{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]};
                const auto dynamic = heap_->json_dynamic_field(handle, *key, error);
                if (!error.empty()) return false;
                if (!dynamic) {
                    const auto resource = std::dynamic_pointer_cast<ComponentJsonObjectResource>(
                        heap_->resource(handle, *object_word, error));
                    if (!resource) return false;
                    const auto field = std::find_if(resource->fields().begin(), resource->fields().end(),
                        [&](const auto& candidate) { return candidate.key == *key; });
                    if (field != resource->fields().end()) { encoded = field->encoded_value; direct_field = true; }
                }
            } else if (!json_dynamic_->stringify_dynamic(object->dynamic_type_word - 1,
                    object->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
            auto* value = direct_field ? root : root && yyjson_is_obj(root)
                ? yyjson_obj_getn(root, key->data(), key->size()) : nullptr;
            const std::string_view result_text = value && yyjson_is_str(value)
                ? std::string_view(yyjson_get_str(value), yyjson_get_len(value))
                : std::string_view(*fallback);
            const auto result = heap_->make_string(binding.result_word, result_text, error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonGetBoolPath || identity == VJCompilerHostIdentity::JsonGetIntPath || identity == VJCompilerHostIdentity::JsonGetStringPath || identity == VJCompilerHostIdentity::JsonGetValuePath)) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2 || !json_dynamic_) {
                error = "component JSON boolean path lookup requires its checked dynamic codec";
                return false;
            }
            const auto root_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || root_words.size() != 1) return false;
            const auto root = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), root_words[0]}, error);
            if (!root) return false;
            const auto path_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || path_words.size() != 1) return false;
            const auto path = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), path_words[0]}, error);
            if (!path) return false;
            std::string encoded;
            std::size_t cursor = 0;
            const auto object_shape = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto object_word = object_shape ? program_->shapes()->graph().identity(*object_shape) : std::nullopt;
            if (object_word && root->dynamic_type_word == *object_word && !path->empty()) {
                while (cursor < path->size() && (*path)[cursor] == '.') ++cursor;
                const auto start = cursor;
                while (cursor < path->size() && (*path)[cursor] != '.' && (*path)[cursor] != '[') ++cursor;
                const auto name = path->substr(start, cursor - start);
                const VjValue handle{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), root->words[0]};
                const auto dynamic = heap_->json_dynamic_field(handle, name, error);
                if (!error.empty()) return false;
                if (dynamic) {
                    if (cursor == path->size() && identity == VJCompilerHostIdentity::JsonGetValuePath)
                        return publish(op.result, std::array<std::uint64_t, 1>{dynamic->payload}, error);
                    const auto boxed = heap_->any_view(binding.parameters[0] - 1, *dynamic, error);
                    if (!boxed) return false;
                    bool cyclic = false, unsupported = false;
                    if (!json_dynamic_->stringify_dynamic(boxed->dynamic_type_word - 1, boxed->words,
                            encoded, error, &cyclic, &unsupported)) {
                        if (!cyclic && !unsupported) return false;
                        error.clear();
                    }
                } else {
                    const auto resource = std::dynamic_pointer_cast<ComponentJsonObjectResource>(
                        heap_->resource(handle, *object_word, error));
                    if (!resource) return false;
                    const auto field = std::find_if(resource->fields().begin(), resource->fields().end(),
                        [&](const auto& candidate) { return candidate.key == name; });
                    if (field != resource->fields().end()) encoded = field->encoded_value;
                }
            } else if (!json_dynamic_->stringify_dynamic(root->dynamic_type_word - 1, root->words, encoded, error))
                return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* value = document ? yyjson_doc_get_root(document.get()) : nullptr;
            bool found = value != nullptr;
            while (found && cursor < path->size()) {
                if ((*path)[cursor] == '.') { ++cursor; continue; }
                if ((*path)[cursor] == '[') {
                    const auto close = path->find(']', cursor + 1);
                    if (close == std::string::npos || !yyjson_is_arr(value)) { found = false; break; }
                    std::size_t index = 0;
                    const auto parsed = std::from_chars(path->data() + cursor + 1,
                        path->data() + close, index);
                    if (parsed.ec != std::errc{} || parsed.ptr != path->data() + close) { found = false; break; }
                    value = yyjson_arr_get(value, index);
                    found = value != nullptr;
                    cursor = close + 1;
                    continue;
                }
                const auto start = cursor;
                while (cursor < path->size() && (*path)[cursor] != '.' && (*path)[cursor] != '[') ++cursor;
                if (!yyjson_is_obj(value)) { found = false; break; }
                value = yyjson_obj_getn(value, path->data() + start, cursor - start);
                found = value != nullptr;
            }
            if (identity == VJCompilerHostIdentity::JsonGetValuePath) {
                return publish_json_item(found ? value : nullptr);
            }
            if (identity == VJCompilerHostIdentity::JsonGetStringPath) {
                const std::string_view text = found && yyjson_is_str(value)
                    ? std::string_view(yyjson_get_str(value), yyjson_get_len(value)) : std::string_view{};
                const auto result = heap_->make_string(binding.result_word, text, error);
                return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
            }
            if (identity == VJCompilerHostIdentity::JsonGetIntPath) {
                std::int64_t result = 0;
                if (found && yyjson_is_int(value)) result = yyjson_get_sint(value);
                else if (found && yyjson_is_real(value)) {
                    const auto number = yyjson_get_real(value);
                    if (std::isfinite(number) && number >= -0x1p63 && number < 0x1p63)
                        result = static_cast<std::int64_t>(number);
                }
                return publish(op.result, std::array<std::uint64_t, 1>{std::bit_cast<std::uint64_t>(result)}, error);
            }
            const bool result = found && yyjson_is_bool(value) && yyjson_get_bool(value);
            return publish(op.result, std::array<std::uint64_t, 1>{static_cast<std::uint64_t>(result)}, error);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonNodeType || identity == VJCompilerHostIdentity::JsonTextValue || identity == VJCompilerHostIdentity::JsonValueType)) {
            if (binding.parameters.size() != 1 || op.call_argument_count != 1 ||
                (identity != VJCompilerHostIdentity::JsonValueType && !json_dynamic_)) {
                error = "component JSON node inspection requires its checked dynamic codec";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            if (identity == VJCompilerHostIdentity::JsonValueType) {
                const auto shape = input->dynamic_type_word - 1;
                const auto& graph = program_->shapes()->graph();
                const auto nominal = program_->source()->host_nominal_node(VJCompilerHostType::JsonValue);
                const auto object = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
                std::string_view name = "unknown";
                if ((nominal && graph.identity(*nominal) == input->dynamic_type_word) ||
                    (object && graph.identity(*object) == input->dynamic_type_word)) name = "json";
                else switch (graph.nodes()[shape].kind) {
                    case IR_TYPE_NULL:
                        name = input->words[0] == component_undefined_words[0] ? "undefined" : "null";
                        break;
                    case IR_TYPE_I1: name = "bool"; break;
                    case IR_TYPE_I8: case IR_TYPE_I16: case IR_TYPE_I32: case IR_TYPE_I64: name = "int"; break;
                    case IR_TYPE_F32: case IR_TYPE_F64: name = "float"; break;
                    case IR_TYPE_STRING: name = "string"; break;
                    case IR_TYPE_ARRAY: name = "array"; break;
                    case IR_TYPE_DYNAMIC_OBJECT: name = "object"; break;
                    case IR_TYPE_STRUCT: name = "object"; break;
                    default: break;
                }
                const auto result = heap_->make_string(binding.result_word, name, error);
                return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
            }
            std::string encoded;
            if (!json_dynamic_->stringify_dynamic(input->dynamic_type_word - 1,
                    input->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* value = document ? yyjson_doc_get_root(document.get()) : nullptr;
            if (identity == VJCompilerHostIdentity::JsonTextValue) {
                const std::string_view text = value && yyjson_is_str(value)
                    ? std::string_view(yyjson_get_str(value), yyjson_get_len(value)) : std::string_view{};
                const auto result = heap_->make_string(binding.result_word, text, error);
                return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
            }
            std::string_view type_name = "invalid";
            if (value) {
                if (yyjson_is_null(value)) type_name = "null";
                else if (yyjson_is_obj(value)) type_name = "object";
                else if (yyjson_is_arr(value)) type_name = "array";
                else if (yyjson_is_str(value)) type_name = "string";
                else if (yyjson_is_bool(value)) type_name = "boolean";
                else if (yyjson_is_num(value)) type_name = "number";
            }
            const auto result = heap_->make_string(binding.result_word, type_name, error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonLegacyArraySet) {
            if (binding.parameters.size() != 3 || op.call_argument_count != 3) {
                error = "component JSON array set has an invalid admitted signature";
                return false;
            }
            const auto string_argument = [&](std::size_t offset) -> std::optional<std::string_view> {
                const auto words = frame.read(
                    expected_body->call_arguments[op.first_call_argument + offset].value, error);
                if (!error.empty() || words.size() != 1) return std::nullopt;
                const auto value = heap_->string(
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, error);
                return value ? std::optional<std::string_view>(*value) : std::nullopt;
            };
            const auto source = string_argument(0);
            if (!source) return false;
            const auto index_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || index_words.size() != 1) return false;
            const auto index = std::bit_cast<std::int64_t>(index_words[0]);
            const auto item_text = string_argument(2);
            if (!item_text) return false;

            std::string source_buffer(*source);
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> source_document(
                yyjson_read_opts(source_buffer.data(), source_buffer.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)> output_document(
                yyjson_mut_doc_new(nullptr), yyjson_mut_doc_free);
            if (!output_document) { error = "component JSON array set allocation failed"; return false; }
            auto* source_root = source_document ? yyjson_doc_get_root(source_document.get()) : nullptr;
            auto* array = source_root && yyjson_is_arr(source_root)
                ? yyjson_val_mut_copy(output_document.get(), source_root)
                : yyjson_mut_arr(output_document.get());
            if (!array) { error = "component JSON array set allocation failed"; return false; }
            yyjson_mut_doc_set_root(output_document.get(), array);
            if (index < 0) {
                const auto result = heap_->make_string(binding.result_word, "[]", error);
                return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
            }

            std::string item_buffer(*item_text);
            yyjson_read_err item_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> item_document(
                yyjson_read_opts(item_buffer.data(), item_buffer.size(), YYJSON_READ_NOFLAG,
                    nullptr, &item_error), yyjson_doc_free);
            auto* item_root = item_document ? yyjson_doc_get_root(item_document.get()) : nullptr;
            auto* item = item_root
                ? yyjson_val_mut_copy(output_document.get(), item_root)
                : yyjson_mut_strncpy(output_document.get(), item_text->data(), item_text->size());
            if (!item) { error = "component JSON array set allocation failed"; return false; }
            auto size = yyjson_mut_arr_size(array);
            const auto target = static_cast<std::size_t>(index);
            if (target < size) {
                yyjson_mut_arr_remove(array, target);
                if (!yyjson_mut_arr_insert(array, item, target)) {
                    error = "component JSON array set allocation failed"; return false;
                }
            } else {
                while (size < target) {
                    auto* null_value = yyjson_mut_null(output_document.get());
                    if (!null_value || !yyjson_mut_arr_append(array, null_value)) {
                        error = "component JSON array set allocation failed"; return false;
                    }
                    ++size;
                }
                if (!yyjson_mut_arr_append(array, item)) {
                    error = "component JSON array set allocation failed"; return false;
                }
            }
            std::size_t result_length = 0;
            std::unique_ptr<char, decltype(&std::free)> serialized(
                yyjson_mut_write(output_document.get(), YYJSON_WRITE_NOFLAG, &result_length), std::free);
            if (!serialized) { error = "component JSON array set serialization failed"; return false; }
            const auto result = heap_->make_string(binding.result_word,
                std::string_view(serialized.get(), result_length), error);
            return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonLegacyArrayGet) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "component JSON array lookup has an invalid admitted signature";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            const auto index_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || index_words.size() != 1) return false;
            const auto index = std::bit_cast<std::int64_t>(index_words[0]);
            std::string result_text;
            if (index >= 0) {
                std::string input_buffer(*input);
                yyjson_read_err parse_error{};
                std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                    yyjson_read_opts(input_buffer.data(), input_buffer.size(), YYJSON_READ_NOFLAG,
                        nullptr, &parse_error), yyjson_doc_free);
                auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
                auto* item = root && yyjson_is_arr(root)
                    ? yyjson_arr_get(root, static_cast<std::size_t>(index)) : nullptr;
                if (item) {
                    std::size_t length = 0;
                    std::unique_ptr<char, decltype(&std::free)> serialized(
                        yyjson_val_write(item, YYJSON_WRITE_NOFLAG, &length), std::free);
                    if (!serialized) {
                        error = "component JSON array element serialization failed";
                        return false;
                    }
                    result_text.assign(serialized.get(), length);
                }
            }
            const auto result = heap_->make_string(binding.result_word, result_text, error);
            return result && publish(op.result,
                std::array<std::uint64_t, 1>{result->payload}, error);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonArraySetValue ||
             identity == VJCompilerHostIdentity::JsonArrayPushValue)) {
            const bool append = identity == VJCompilerHostIdentity::JsonArrayPushValue;
            const std::size_t expected = append ? 2 : 3;
            if (binding.parameters.size() != expected || op.call_argument_count != expected) {
                error = "component JSON array update has an invalid admitted signature"; return false;
            }
            const auto input_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            const auto& graph = program_->shapes()->graph();
            const auto array_shape = input->dynamic_type_word - 1;
            if (graph.nodes()[array_shape].kind != IR_TYPE_ARRAY || input->words.size() != 1)
                return publish(op.result, std::array<std::uint64_t, 1>{0}, error);
            const VjValue array{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input->words[0]};
            const auto count = heap_->array_count(array, error);
            if (!count) return false;
            std::int64_t index = static_cast<std::int64_t>(*count);
            if (!append) {
                const auto index_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || index_words.size() != 1) return false;
                index = std::bit_cast<std::int64_t>(index_words[0]);
            }
            if (index < 0)
                return publish(op.result, std::array<std::uint64_t, 1>{0}, error);
            const auto value_index = append ? 1u : 2u;
            const auto value_words = frame.read(expected_body->call_arguments[op.first_call_argument + value_index].value, error);
            if (!error.empty() || value_words.size() != 1) return false;
            const auto value = heap_->any_view(binding.parameters[value_index] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), value_words[0]}, error);
            if (!value) return false;
            const auto element = graph.nodes()[array_shape].children[0];
            const auto replacement = graph.nodes()[element].kind == IR_TYPE_ANY ? value_words : value->words;
            if (graph.nodes()[element].kind != IR_TYPE_ANY && graph.identity(element) != value->dynamic_type_word)
                return publish(op.result, std::array<std::uint64_t, 1>{0}, error);
            if (static_cast<std::uint64_t>(index) > *count) {
                if (graph.nodes()[element].kind != IR_TYPE_ANY)
                    return publish(op.result, std::array<std::uint64_t, 1>{0}, error);
                const auto null_node = std::find_if(graph.nodes().begin(), graph.nodes().end(),
                    [](const auto& node) { return node.kind == IR_TYPE_NULL; });
                const auto element_word = graph.identity(element);
                const auto null_word = null_node == graph.nodes().end() ? std::optional<std::uint32_t>{}
                    : graph.identity(static_cast<std::uint32_t>(null_node - graph.nodes().begin()));
                if (!element_word || !null_word) {
                    error = "component JSON sparse array update lacks its checked null type";
                    return false;
                }
                const auto null_value = heap_->make_any(*element_word, *null_word, component_null_words, error);
                if (!null_value) return false;
                const std::array<std::uint64_t, 1> null_words{null_value->payload};
                for (auto position = *count; position < static_cast<std::size_t>(index); ++position)
                    if (!heap_->update_shared_array(input->dynamic_type_word, array, position,
                            null_words, true, error)) return false;
            }
            const auto updated = heap_->update_shared_array(input->dynamic_type_word, array,
                static_cast<std::size_t>(index), replacement, static_cast<std::size_t>(index) >= *count, error);
            return updated && publish(op.result, std::array<std::uint64_t, 1>{1}, error);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonArrayGetInt || identity == VJCompilerHostIdentity::JsonArrayGetString || identity == VJCompilerHostIdentity::JsonArrayGetBool)) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "component JSON array lookup has an invalid admitted signature"; return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            const auto index_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || index_words.size() != 1) return false;
            const auto index = std::bit_cast<std::int64_t>(index_words[0]);
            const auto shape = input->dynamic_type_word - 1;
            const auto& graph = program_->shapes()->graph();
            if (graph.nodes()[shape].kind == IR_TYPE_ARRAY) {
                const auto array = heap_->array_view(shape,
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input->words[0]}, error);
                if (!array) return false;
                std::int64_t number = 0;
                std::string_view text;
                if (index >= 0 && static_cast<std::uint64_t>(index) < array->size()) {
                    const auto words = array->get(static_cast<std::size_t>(index));
                    if (!words) { error = "component JSON array element is missing"; return false; }
                    auto element = graph.nodes()[shape].children[0];
                    auto payload = *words;
                    if (graph.nodes()[element].kind == IR_TYPE_ANY) {
                        const auto boxed = heap_->any_view(element,
                            {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), payload[0]}, error);
                        if (!boxed) return false;
                        element = boxed->dynamic_type_word - 1;
                        payload = boxed->words;
                    }
                    const auto kind = graph.nodes()[element].kind;
                    if (identity == VJCompilerHostIdentity::JsonArrayGetString && kind == IR_TYPE_STRING) {
                        const auto value = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), payload[0]}, error);
                        if (!value) return false;
                        text = *value;
                    } else if (identity == VJCompilerHostIdentity::JsonArrayGetBool && kind == IR_TYPE_I1) {
                        number = static_cast<std::int64_t>(payload[0]);
                    } else if (identity == VJCompilerHostIdentity::JsonArrayGetInt) {
                        if (kind == IR_TYPE_I8) number = std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(payload[0]));
                        else if (kind == IR_TYPE_I16) number = std::bit_cast<std::int16_t>(static_cast<std::uint16_t>(payload[0]));
                        else if (kind == IR_TYPE_I32) number = std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(payload[0]));
                        else if (kind == IR_TYPE_I64) number = std::bit_cast<std::int64_t>(payload[0]);
                        else if (kind == IR_TYPE_F32 || kind == IR_TYPE_F64) {
                            const auto value = kind == IR_TYPE_F32
                                ? static_cast<double>(std::bit_cast<float>(static_cast<std::uint32_t>(payload[0])))
                                : std::bit_cast<double>(payload[0]);
                            if (std::isfinite(value) && value >= -0x1p63 && value < 0x1p63)
                                number = static_cast<std::int64_t>(value);
                        }
                    }
                }
                if (identity == VJCompilerHostIdentity::JsonArrayGetString) {
                    const auto result = heap_->make_string(binding.result_word, text, error);
                    return result && publish(op.result, std::array<std::uint64_t, 1>{result->payload}, error);
                }
                return publish(op.result, std::array<std::uint64_t, 1>{std::bit_cast<std::uint64_t>(number)}, error);
            }
            std::string encoded;
            if (!json_dynamic_) { error = "component JSON array lookup lacks its checked codec"; return false; }
            if (!json_dynamic_->stringify_dynamic(shape, input->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            std::int64_t result = 0;
            std::string text;
            if (document) {
                auto* root = yyjson_doc_get_root(document.get());
                if (root && yyjson_is_arr(root) && index >= 0) {
                    auto* item = yyjson_arr_get(root, static_cast<std::size_t>(index));
                    if (item && yyjson_is_str(item)) text.assign(yyjson_get_str(item), yyjson_get_len(item));
                    if (identity == VJCompilerHostIdentity::JsonArrayGetBool && item && yyjson_is_bool(item)) result = yyjson_get_bool(item);
                    if (item && yyjson_is_int(item)) {
                        result = yyjson_get_sint(item);
                    } else if (item && yyjson_is_real(item)) {
                        const auto number = yyjson_get_real(item);
                        if (std::isfinite(number) && number >= -0x1p63 && number < 0x1p63)
                            result = static_cast<std::int64_t>(number);
                    }
                }
            } else if (parse_error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
                error = "component JSON array lookup allocation failed"; return false;
            }
            if (identity == VJCompilerHostIdentity::JsonArrayGetString) {
                const auto string = heap_->make_string(binding.result_word, text, error);
                return string && publish(op.result, std::array<std::uint64_t, 1>{string->payload}, error);
            }
            return publish(op.result, std::array<std::uint64_t, 1>{
                static_cast<std::uint64_t>(result)}, error);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonArrayGetValue) {
            if (binding.parameters.size() != 2 || op.call_argument_count != 2) {
                error = "component JSON array value lookup has an invalid admitted signature";
                return false;
            }
            const auto input_words = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input_words.size() != 1) return false;
            const auto input = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input_words[0]}, error);
            if (!input) return false;
            const auto index_words = frame.read(
                expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || index_words.size() != 1) return false;
            const auto index = std::bit_cast<std::int64_t>(index_words[0]);
            const auto shape = input->dynamic_type_word - 1;
            const auto& graph = program_->shapes()->graph();
            if (graph.nodes()[shape].kind == IR_TYPE_ARRAY) {
                const auto array = heap_->array_view(shape,
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input->words[0]}, error);
                if (!array) return false;
                if (index < 0 || static_cast<std::uint64_t>(index) >= array->size())
                    return publish_json_item(nullptr);
                const auto words = array->get(static_cast<std::size_t>(index));
                if (!words) { error = "component JSON array element is missing"; return false; }
                const auto element = graph.nodes()[shape].children[0];
                if (graph.nodes()[element].kind == IR_TYPE_ANY)
                    return publish(op.result, *words, error);
                const auto word = graph.identity(element);
                if (!word) { error = "component JSON array element lacks its checked type"; return false; }
                const auto boxed = heap_->make_any(binding.result_word, *word, *words, error);
                return boxed && publish(op.result, std::array<std::uint64_t, 1>{boxed->payload}, error);
            }
            if (!json_dynamic_) { error = "component JSON array lookup lacks its checked codec"; return false; }
            std::string encoded;
            if (!json_dynamic_->stringify_dynamic(shape, input->words, encoded, error)) return false;
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(encoded.data(), encoded.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            auto* root = document ? yyjson_doc_get_root(document.get()) : nullptr;
            auto* item = root && yyjson_is_arr(root) && index >= 0
                ? yyjson_arr_get(root, static_cast<std::size_t>(index)) : nullptr;
            return publish_json_item(item);
        }
        if (host.module_index == vj_json_host_module &&
            (identity == VJCompilerHostIdentity::JsonObjectSet || identity == VJCompilerHostIdentity::JsonObjectRemove)) {
            const auto expected_arguments = identity == VJCompilerHostIdentity::JsonObjectRemove ? 2u : 3u;
            if (binding.parameters.size() != expected_arguments || op.call_argument_count != expected_arguments || !json_dynamic_) {
                error = "component JSON object update requires its checked dynamic codec"; return false;
            }
            const auto object_words = frame.read(expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || object_words.size() != 1) return false;
            const auto object = heap_->any_view(binding.parameters[0] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object_words[0]}, error);
            if (!object) {
                error = "component JSON object update receiver: " + error;
                return false;
            }
            const auto& graph = program_->shapes()->graph();
            if (object->dynamic_type_word && object->dynamic_type_word <= graph.nodes().size() &&
                graph.nodes()[object->dynamic_type_word - 1].kind == IR_TYPE_DYNAMIC_OBJECT) {
                const auto key_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
                if (!error.empty() || key_words.size() != 1) return false;
                const auto key = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, error);
                if (!key) return false;
                const VjValue handle{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]};
                if (identity == VJCompilerHostIdentity::JsonObjectRemove) {
                    const bool removed = heap_->remove_dynamic_object_field(handle, *key, error);
                    return error.empty() && publish(op.result, std::array<std::uint64_t, 1>{removed ? 1u : 0u}, error);
                }
                const auto value_words = frame.read(expected_body->call_arguments[op.first_call_argument + 2].value, error);
                if (!error.empty() || value_words.size() != 1) return false;
                if (!heap_->set_dynamic_object_field(handle, *key,
                        {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), value_words[0]}, error)) return false;
                return publish(op.result, std::array<std::uint64_t, 1>{1}, error);
            }
            const auto expected_object_shape = program_->source()->host_nominal_node(VJCompilerHostType::JsonObject);
            const auto expected_object_word = expected_object_shape
                ? program_->shapes()->graph().identity(*expected_object_shape) : std::nullopt;
            const auto object_type = std::find_if(program_->shapes()->graph().nodes().begin(),
                program_->shapes()->graph().nodes().end(), [](const auto& node) {
                    return node.kind == IR_TYPE_ANY;
                });
            const auto object_word = object_type == program_->shapes()->graph().nodes().end()
                ? std::optional<std::uint32_t>{}
                : program_->shapes()->graph().identity(static_cast<std::uint32_t>(
                    object_type - program_->shapes()->graph().nodes().begin()));
            if ((!expected_object_word || object->dynamic_type_word != *expected_object_word) &&
                (!object_word || object->dynamic_type_word != *object_word)) {
                return publish(op.result, std::array<std::uint64_t, 1>{0}, error);
            }
            if (!expected_object_word) {
                error = "component JSON object update lacks its checked JsonObject resource type";
                return false;
            }
            const auto resource = std::dynamic_pointer_cast<ComponentJsonObjectResource>(heap_->resource(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]}, *expected_object_word, error));
            if (!resource) {
                if (!error.empty()) error = "component JSON object update resource: " + error;
                if (error.empty()) error = "component JSON object value has an invalid resource owner";
                return false;
            }
            const auto key_words = frame.read(expected_body->call_arguments[op.first_call_argument + 1].value, error);
            if (!error.empty() || key_words.size() != 1) return false;
            const auto key = heap_->string({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), key_words[0]}, error);
            if (!key) {
                error = "component JSON object update key: " + error;
                return false;
            }
            const VjValue object_handle{VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), object->words[0]};
            if (identity == VJCompilerHostIdentity::JsonObjectRemove) {
                const bool removed = resource->remove(*key);
                heap_->remove_json_dynamic_field(object_handle, *key, error);
                if (!error.empty()) return false;
                return publish(op.result, std::array<std::uint64_t, 1>{removed ? 1u : 0u}, error);
            }
            const auto value_words = frame.read(expected_body->call_arguments[op.first_call_argument + 2].value, error);
            if (!error.empty() || value_words.size() != 1) return false;
            const auto value = heap_->any_view(binding.parameters[2] - 1,
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), value_words[0]}, error);
            if (!value) {
                error = "component JSON object update value: " + error;
                return false;
            }
            std::string encoded;
            bool cyclic = false, unsupported = false;
            if (!json_dynamic_->stringify_dynamic(value->dynamic_type_word - 1, value->words,
                    encoded, error, &cyclic, &unsupported)) {
                if (!cyclic && !unsupported) {
                    error = "component JSON object update value encoding: " + error;
                    return false;
                }
                error.clear();
                if (!heap_->set_json_dynamic_field(object_handle, *key,
                        {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), value_words[0]}, error)) return false;
                resource->set(*key, "null");
            } else {
                heap_->remove_json_dynamic_field(object_handle, *key, error);
                if (!error.empty()) return false;
                resource->set(*key, std::move(encoded));
            }
            return publish(op.result, std::array<std::uint64_t, 1>{1}, error);
        }
        if(identity==VJCompilerHostIdentity::JsonStringify ||
            identity==VJCompilerHostIdentity::JsonStringifyValue ||
            identity==VJCompilerHostIdentity::JsonParseValue ||
            identity==VJCompilerHostIdentity::JsonIsValid){
            if(op.call_argument_count!=1 ||
                (identity==VJCompilerHostIdentity::JsonStringify && !json_dynamic_) ||
                ((identity==VJCompilerHostIdentity::JsonStringifyValue ||
                  identity==VJCompilerHostIdentity::JsonParseValue) && !json_)){
                error="job JSON host requires its bound unary codec";return false;
            }
            const auto input=frame.read(expected_body->call_arguments[op.first_call_argument].value,error);if(!error.empty())return false;
            if(identity==VJCompilerHostIdentity::JsonStringify){
                if(binding.parameters.size()!=1 || binding.parameters[0]==0){error="job dynamic JSON host has no checked Any shape";return false;}
                std::string encoded;
                bool cyclic = false;
                bool unsupported = false;
                if (!json_dynamic_->stringify_dynamic(binding.parameters[0]-1,input,encoded,error,&cyclic,&unsupported)) {
                    if (!cyclic && !unsupported) return false;
                    error.clear();
                }
                auto value=heap_->make_string(binding.result_word,encoded,error);if(!value)return false;
                return publish(op.result,std::array<std::uint64_t,1>{value->payload},error);
            }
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
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonLegacyParseValue) {
            if (op.call_argument_count != 1 || !json_) {
                error = "component JSON value parsing requires its checked JsonValue codec";
                return false;
            }
            const auto input = frame.read(
                expected_body->call_arguments[op.first_call_argument].value, error);
            if (!error.empty() || input.size() != 1) return false;
            const auto text = heap_->string(
                {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), input[0]}, error);
            if (!text) return false;
            std::string source(*text);
            yyjson_read_err parse_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> document(
                yyjson_read_opts(source.data(), source.size(), YYJSON_READ_NOFLAG,
                    nullptr, &parse_error), yyjson_doc_free);
            if (!document && parse_error.code == YYJSON_READ_ERROR_MEMORY_ALLOCATION) {
                error = "component JSON value parsing allocation failed"; return false;
            }
            return publish_json_item(document ? yyjson_doc_get_root(document.get()) : nullptr);
        }
        if (host.module_index == vj_json_host_module &&
            identity == VJCompilerHostIdentity::JsonLegacyMergeValue) {
            if (op.call_argument_count != 2 || binding.parameters.size() != 2 || !json_dynamic_ || !json_) {
                error = "component JSON value merge requires its checked codecs";
                return false;
            }
            std::array<std::string, 2> encoded_inputs;
            for (std::size_t index = 0; index < encoded_inputs.size(); ++index) {
                const auto words = frame.read(
                    expected_body->call_arguments[op.first_call_argument + index].value, error);
                if (!error.empty() || words.size() != 1) return false;
                const auto value = heap_->any_view(binding.parameters[index] - 1,
                    {VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), words[0]}, error);
                if (!value || !json_dynamic_->stringify_dynamic(
                        value->dynamic_type_word - 1, value->words, encoded_inputs[index], error))
                    return false;
            }
            yyjson_read_err base_error{}, override_error{};
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> base_document(
                yyjson_read_opts(encoded_inputs[0].data(), encoded_inputs[0].size(),
                    YYJSON_READ_NOFLAG, nullptr, &base_error), yyjson_doc_free);
            std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> override_document(
                yyjson_read_opts(encoded_inputs[1].data(), encoded_inputs[1].size(),
                    YYJSON_READ_NOFLAG, nullptr, &override_error), yyjson_doc_free);
            auto* base_root = base_document ? yyjson_doc_get_root(base_document.get()) : nullptr;
            auto* override_root = override_document ? yyjson_doc_get_root(override_document.get()) : nullptr;
            std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)> merged_document(
                base_root && override_root && yyjson_is_obj(base_root) && yyjson_is_obj(override_root)
                    ? yyjson_doc_mut_copy(base_document.get(), nullptr) : nullptr,
                yyjson_mut_doc_free);
            auto* merged_root = merged_document ? yyjson_mut_doc_get_root(merged_document.get()) : nullptr;
            bool merge_ok = merged_root != nullptr;
            if (merge_ok) {
                auto iterator = yyjson_obj_iter_with(override_root);
                yyjson_val* key = nullptr;
                while ((key = yyjson_obj_iter_next(&iterator))) {
                    auto* source_value = yyjson_obj_iter_get_val(key);
                    auto* key_copy = yyjson_mut_strncpy(merged_document.get(),
                        yyjson_get_str(key), yyjson_get_len(key));
                    auto* value_copy = source_value
                        ? yyjson_val_mut_copy(merged_document.get(), source_value) : nullptr;
                    if (!key_copy || !value_copy ||
                        !yyjson_mut_obj_put(merged_root, key_copy, value_copy)) {
                        merge_ok = false;
                        break;
                    }
                }
            }
            std::size_t output_length = 0;
            std::unique_ptr<char, decltype(&std::free)> merged_text(
                merge_ok ? yyjson_mut_write_opts(merged_document.get(), YYJSON_WRITE_NOFLAG,
                    nullptr, &output_length, nullptr) : nullptr,
                std::free);
            std::string output_text = merged_text
                ? std::string(merged_text.get(), output_length) : "null";

            const auto value_node = program_->source()->host_nominal_node(VJCompilerHostType::JsonValue);
            if (!value_node) {
                error = "component JSON value merge lacks its checked JsonValue type";
                return false;
            }
            const auto value_word = program_->shapes()->graph().identity(*value_node);
            if (!value_word) {
                error = "component JSON value merge lacks its JsonValue type identity";
                return false;
            }
            auto merged_value = ValueConstruction::create(
                program_->shapes(), roots_, *value_word, error);
            if (!merged_value || !json_->parse(output_text, *merged_value, error)) return false;
            return merged_value->borrow([&](auto words, std::string& detail) {
                const auto boxed = heap_->make_any(binding.result_word, *value_word, words, detail);
                return boxed && publish(op.result, std::array<std::uint64_t, 1>{boxed->payload}, detail);
            }, error);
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
