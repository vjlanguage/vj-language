#include "node_api.h"

#include "vj/compiler_host_contract.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/checked_source_program.hpp"
#include "vj/cpp_product_runner.h"
#include "vj/component_product_result.hpp"
#include "vj/text_decoding.hpp"
#include "vj/value_store.hpp"
#include "frontend.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

class NodeValueResource final : public vj::engine::cpp::NativeResource {
public:
    NodeValueResource(napi_env env, napi_value value) : env_(env) {
        napi_value holder{};
        if (napi_create_array_with_length(env_, 1, &holder) != napi_ok ||
            napi_set_element(env_, holder, 0, value) != napi_ok ||
            napi_create_reference(env_, holder, 1, &reference_) != napi_ok) {
            throw std::runtime_error("could not retain JavaScript value");
        }
    }

    ~NodeValueResource() override {
        if (reference_) (void)napi_delete_reference(env_, reference_);
    }

    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::NodeValue);
    }

    napi_value value() const {
        napi_value holder{}, result{};
        if (napi_get_reference_value(env_, reference_, &holder) != napi_ok || !holder ||
            napi_get_element(env_, holder, 0, &result) != napi_ok) {
            throw std::runtime_error("could not read retained JavaScript value");
        }
        return result;
    }

private:
    napi_env env_{};
    napi_ref reference_{};
};

struct HostState {
    napi_env env{};
    std::shared_ptr<const vj::engine::cpp::CheckedComponentProgram> program;
    std::shared_ptr<const vj::engine::cpp::CheckedSourceProgram> source_program;
    VjCppProductSessionOwner session;
    napi_ref http_handler_reference{};
    bool closed = false;
    bool http_prepared = false;
    bool environment_closing = false;
    bool cleanup_registered = false;

    bool close(char* error, std::size_t error_size) {
        if (closed || !session) {
            closed = true;
            return true;
        }
        const bool succeeded = vj_cpp_product_session_close(session.get(), error, error_size) == 0;
        session.reset();
        if (http_handler_reference && !environment_closing)
            (void)napi_delete_reference(env, http_handler_reference);
        http_handler_reference = nullptr;
        closed = true;
        return succeeded;
    }
};

struct ProductResultState {
    napi_env env{};
    HostState* host{};
    napi_ref host_reference{};
    VjCppProductResultOwner result;

    ~ProductResultState() {
        if (host_reference && host && !host->environment_closing) {
            (void)napi_delete_reference(env, host_reference);
        }
    }
};

struct InvocationState {
    napi_env env{};
    HostState* host{};
    napi_ref host_reference{};
    VjCppProductResultOwner task;
    std::vector<VjCppProductArgumentOwner> arguments;
    std::uint64_t pending_ticket{};
    bool immediate=false;

    ~InvocationState() {
        if (host_reference && host && !host->environment_closing) {
            (void)napi_delete_reference(env, host_reference);
        }
    }
};

struct ParkedEffect {
    std::uint64_t ticket{};
    char diagnostic[256]{};
};

napi_value throw_error(napi_env env, const char* message) {
    (void)napi_throw_error(env, nullptr, message && *message ? message : "VJ Node host operation failed");
    return nullptr;
}

bool read_string(napi_env env, napi_value value, std::string& output) {
    std::size_t length = 0;
    if (napi_get_value_string_utf8(env, value, nullptr, 0, &length) != napi_ok) return false;
    output.resize(length + 1);
    std::size_t written = 0;
    if (napi_get_value_string_utf8(env, value, output.data(), length + 1, &written) != napi_ok ||
        written != length) return false;
    output.resize(length);
    return true;
}

bool make_string(napi_env env, const char* value, napi_value* output) {
    return napi_create_string_utf8(env, value, NAPI_AUTO_LENGTH, output) == napi_ok;
}

bool read_node_string_wtf8(napi_env env, napi_value value, std::string& output) {
    try {
        std::size_t length = 0;
        if (napi_get_value_string_utf16(env, value, nullptr, 0, &length) != napi_ok) return false;
        std::vector<char16_t> units(length + 1);
        std::size_t written = 0;
        if (napi_get_value_string_utf16(env, value, units.data(), units.size(), &written) != napi_ok ||
            written != length) return false;
        units.resize(length);
        output = vj::engine::cpp::encode_utf16_wtf8(units);
        return true;
    } catch (...) {
        return false;
    }
}

bool decode_wtf8(std::string_view text, std::vector<char16_t>& units) {
    try {
        units.clear();
        units.reserve(text.size());
        for (std::size_t index = 0; index < text.size();) {
            const auto first = static_cast<unsigned char>(text[index]);
            std::uint32_t code_point = 0;
            std::size_t length = 0;
            if (first < 0x80) {
                code_point = first;
                length = 1;
            } else if ((first & 0xe0) == 0xc0) {
                code_point = first & 0x1f;
                length = 2;
            } else if ((first & 0xf0) == 0xe0) {
                code_point = first & 0x0f;
                length = 3;
            } else if ((first & 0xf8) == 0xf0) {
                code_point = first & 0x07;
                length = 4;
            } else {
                return false;
            }
            if (length > text.size() - index) return false;
            for (std::size_t offset = 1; offset < length; ++offset) {
                const auto continuation = static_cast<unsigned char>(text[index + offset]);
                if ((continuation & 0xc0) != 0x80) return false;
                code_point = (code_point << 6) | (continuation & 0x3f);
            }
            if ((length == 2 && code_point < 0x80) ||
                (length == 3 && code_point < 0x800) ||
                (length == 4 && (code_point < 0x10000 || code_point > 0x10ffff))) return false;
            if (code_point <= 0xffff) {
                units.push_back(static_cast<char16_t>(code_point));
            } else {
                code_point -= 0x10000;
                units.push_back(static_cast<char16_t>(0xd800 + (code_point >> 10)));
                units.push_back(static_cast<char16_t>(0xdc00 + (code_point & 0x3ff)));
            }
            index += length;
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool make_node_string_from_wtf8(napi_env env, std::string_view text, napi_value* output) {
    std::vector<char16_t> units;
    if (!decode_wtf8(text, units)) return false;
    constexpr char16_t empty[] = u"";
    const auto* data = units.empty() ? empty : units.data();
    return napi_create_string_utf16(env, data, units.size(), output) == napi_ok;
}

bool set_named(napi_env env, napi_value object, const char* name, napi_value value) {
    return napi_set_named_property(env, object, name, value) == napi_ok;
}

napi_value make_event(napi_env env, const char* kind) {
    napi_value event{}, value{};
    if (napi_create_object(env, &event) != napi_ok || !make_string(env, kind, &value) ||
        !set_named(env, event, "kind", value)) return nullptr;
    return event;
}

void cleanup_host(void* data) {
    auto* host = static_cast<HostState*>(data);
    if (!host) return;
    host->cleanup_registered = false;
    host->environment_closing = true;
    char ignored[1]{};
    (void)host->close(ignored, sizeof(ignored));
}

void finalize_host(napi_env env, void* data, void*) {
    auto* host = static_cast<HostState*>(data);
    if (!host) return;
    if (host->cleanup_registered) (void)napi_remove_env_cleanup_hook(env, cleanup_host, host);
    char ignored[1]{};
    (void)host->close(ignored, sizeof(ignored));
    delete host;
    (void)env;
}

void finalize_invocation(napi_env, void* data, void*) {
    auto* invocation = static_cast<InvocationState*>(data);
    if (!invocation) return;
    delete invocation;
}

void finalize_product_result(napi_env, void* data, void*) {
    delete static_cast<ProductResultState*>(data);
}

HostState* unwrap_host(napi_env env, napi_value object) {
    HostState* host = nullptr;
    if (napi_unwrap(env, object, reinterpret_cast<void**>(&host)) != napi_ok) return nullptr;
    return host;
}

InvocationState* unwrap_invocation(napi_env env, napi_value object) {
    InvocationState* invocation = nullptr;
    if (napi_unwrap(env, object, reinterpret_cast<void**>(&invocation)) != napi_ok) return nullptr;
    return invocation;
}

ProductResultState* unwrap_product_result(napi_env env, napi_value object) {
    ProductResultState* result = nullptr;
    if (napi_unwrap(env, object, reinterpret_cast<void**>(&result)) != napi_ok) return nullptr;
    return result;
}

napi_value make_product_result_handle(napi_env env, napi_value host_object, HostState* host,
    VjCppProductResultOwner result) {
    if (!result || !host || host->closed) return throw_error(env, "retained VJ result requires an open host and result");
    auto state = std::make_unique<ProductResultState>();
    state->env = env;
    state->host = host;
    state->result = std::move(result);
    napi_value object{};
    if (napi_create_reference(env, host_object, 1, &state->host_reference) != napi_ok ||
        napi_create_object(env, &object) != napi_ok ||
        napi_wrap(env, object, state.get(), finalize_product_result, nullptr, nullptr) != napi_ok) {
        return throw_error(env, "could not create retained VJ result handle");
    }
    (void)state.release();
    return object;
}

bool make_node_scalar_value(napi_env env,
    const vj::engine::cpp::ComponentProductResult::Scalar& scalar, napi_value* value) {
    switch (scalar.kind) {
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Boolean:
            return napi_get_boolean(env, scalar.bits != 0, value) == napi_ok;
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Integer:
            return napi_create_int64(env, std::bit_cast<std::int64_t>(scalar.bits), value) == napi_ok;
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Float:
            return napi_create_double(env, std::bit_cast<double>(scalar.bits), value) == napi_ok;
        case vj::engine::cpp::ComponentProductResult::Scalar::Kind::Void:
            return napi_get_undefined(env, value) == napi_ok;
    }
    return false;
}

napi_value host_close(napi_env env, napi_callback_info info) {
    napi_value self{};
    std::size_t count = 0;
    if (napi_get_cb_info(env, info, &count, nullptr, &self, nullptr) != napi_ok) {
        return throw_error(env, "could not read Node host receiver");
    }
    auto* host = unwrap_host(env, self);
    if (!host) return throw_error(env, "invalid Node host receiver");
    std::array<char, 1024> error{};
    if (!host->close(error.data(), error.size())) return throw_error(env, error.data());
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value host_prepare_live_handler(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != 1)
        return throw_error(env, "VJ HTTP preparation requires one retained LiveHandler result");
    auto* host = unwrap_host(env, self);
    auto* handler = unwrap_product_result(env, args[0]);
    if (!host || host->closed || !host->session)
        return throw_error(env, "VJ Node host is closed");
    if (!handler || handler->host != host || !handler->result)
        return throw_error(env, "VJ HTTP preparation requires a retained handler from this host");
    if (host->http_prepared) {
        napi_value prepared_handler{};
        bool same = false;
        if (!host->http_handler_reference ||
            napi_get_reference_value(env, host->http_handler_reference, &prepared_handler) != napi_ok ||
            napi_strict_equals(env, prepared_handler, args[0], &same) != napi_ok || !same)
            return throw_error(env, "VJ HTTP host already owns a different live handler");
        napi_value result{};
        return napi_get_boolean(env, true, &result) == napi_ok ? result : nullptr;
    }

    napi_ref handler_reference{};
    if (napi_create_reference(env, args[0], 1, &handler_reference) != napi_ok)
        return throw_error(env, "could not retain the VJ HTTP handler result");
    std::array<char, 1024> error{};
    if (!vj_cpp_product_session_prepare_embedded_http(host->session.get(), handler->result.get(),
        error.data(), error.size())) {
        (void)napi_delete_reference(env, handler_reference);
        return throw_error(env, error.data());
    }
    host->http_handler_reference = handler_reference;
    host->http_prepared = true;
    napi_value result{};
    return napi_get_boolean(env, true, &result) == napi_ok ? result : nullptr;
}

VjCppProductExternalEffectDecision park_node_effect(
    const VjCppProductExternalEffectInfo* effect,
    VjCppProductArgument* const*,
    void* context,
    char* error,
    std::size_t error_size) {
    auto* parked = static_cast<ParkedEffect*>(context);
    if (!effect || !parked) {
        if (error && error_size) {
            constexpr std::string_view message = "Node host effect is missing its checked descriptor or ticket owner";
            const auto length = std::min(message.size(), error_size - 1);
            std::memcpy(error, message.data(), length);
            error[length] = '\0';
        }
        return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_REJECT;
    }
    if (effect->host_module_index != vj_node_types_host_module) {
        return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_DEFAULT;
    }
    const bool property_lookup = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueGetProperty) &&
        effect->argument_count == 2;
    const bool method_call = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallMethod) &&
        effect->argument_count == 3;
    const bool function_call = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunction) &&
        effect->argument_count == 2;
    const bool string_conversion = effect &&
        effect->host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueToString) &&
        effect->argument_count == 1;
    if (!property_lookup && !method_call && !function_call && !string_conversion) {
        if (error && error_size) {
            std::snprintf(error, error_size,
                "Node host does not implement VJ host operation (module=%u, ordinal=%u, arguments=%u)",
                effect ? effect->host_module_index : UINT32_MAX,
                effect ? effect->host_function_ordinal : UINT32_MAX,
                effect ? effect->argument_count : 0U);
        }
        return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_REJECT;
    }
    parked->ticket = effect->ticket;
    return VJ_CPP_PRODUCT_EXTERNAL_EFFECT_PARK;
}

bool value_from_argument(const VjCppProductArgument* argument,
    char* error, std::size_t error_size, napi_value* result) {
    auto resource = vj_cpp_product_argument_node_value_resource(argument, error, error_size);
    auto node_value = std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
    if (!node_value) {
        if (error && error_size && !error[0]) std::snprintf(error, error_size, "host argument is not a NodeValue");
        return false;
    }
    try {
        *result = node_value->value();
        return true;
    } catch (const std::exception& exception) {
        if (error && error_size) std::snprintf(error, error_size, "%s", exception.what());
        return false;
    }
}

bool set_ticket(napi_env env, napi_value event, std::uint64_t ticket) {
    napi_value value{};
    return napi_create_bigint_uint64(env, ticket, &value) == napi_ok && set_named(env, event, "ticket", value);
}

napi_value pending_effect_event(InvocationState* invocation, std::uint64_t ticket) {
    napi_env env = invocation->env;
    std::array<char, 1024> error{};
    VjCppProductExternalEffectInfo info{};
    if (!vj_cpp_product_session_external_effect_info(invocation->host->session.get(), ticket,
            &info, error.data(), error.size())) return throw_error(env, error.data());
    const char* operation_name = nullptr;
    if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueGetProperty) &&
        info.argument_count == 2) {
        operation_name = "getProperty";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallMethod) &&
        info.argument_count == 3) {
        operation_name = "callMethod";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueCallFunction) &&
        info.argument_count == 2) {
        operation_name = "callFunction";
    } else if (info.host_module_index == vj_node_types_host_module &&
        info.host_function_ordinal == static_cast<std::uint32_t>(VJCompilerHostIdentity::NodeValueToString) &&
        info.argument_count == 1) {
        operation_name = "toString";
    }
    napi_value event = make_event(env, "effect");
    napi_value module{}, ordinal{}, operation{}, args{};
    if (!event || !set_ticket(env, event, ticket) ||
        napi_create_uint32(env, info.host_module_index, &module) != napi_ok ||
        napi_create_uint32(env, info.host_function_ordinal, &ordinal) != napi_ok ||
        !operation_name || !make_string(env, operation_name, &operation) ||
        napi_create_array_with_length(env, info.argument_count, &args) != napi_ok ||
        !set_named(env, event, "module", module) || !set_named(env, event, "ordinal", ordinal) ||
        !set_named(env, event, "operation", operation) ||
        !set_named(env, event, "arguments", args)) return nullptr;
    for (std::uint32_t index = 0; index < info.argument_count; ++index) {
        const auto* argument = vj_cpp_product_session_external_effect_argument(
            invocation->host->session.get(), ticket, index, error.data(), error.size());
        napi_value value{};
        if (!argument || !value_from_argument(argument, error.data(), error.size(), &value) ||
            napi_set_element(env, args, index, value) != napi_ok) return throw_error(env, error.data());
    }
    return event;
}

napi_value task_result_event(InvocationState* invocation, int state) {
    napi_env env = invocation->env;
    if (state == VJ_CPP_PRODUCT_TASK_PENDING) return make_event(env, "pending");
    std::array<char, 2048> error{};
    napi_value event{};
    if (state == VJ_CPP_PRODUCT_TASK_FULFILLED) {
        auto settled = vj_cpp_product_result_settled_task_result(invocation->task.get(), error.data(), error.size());
        if (!settled) return throw_error(env, error.data());
        const auto* settled_value = vj_cpp_product_result_value(settled.get(), error.data(), error.size());
        if (!settled_value) return throw_error(env, error.data());
        const auto* settled_type = settled_value->type();
        if (!settled_type) return throw_error(env, "VJ Task result has no checked type");
        if (settled_type->kind == IR_TYPE_STRING) {
            std::string result_error;
            const auto text = settled_value->string(result_error);
            if (!text) return throw_error(env, result_error.c_str());
            event = make_event(env, "fulfilled");
            napi_value value{};
            if (!event || !make_node_string_from_wtf8(env, *text, &value) ||
                !set_named(env, event, "value", value)) return nullptr;
            return event;
        }
        if (settled_value->layouts()->layouts()[settled_value->type_word()-1].resource_kind ==
            static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)) {
            auto resource = vj_cpp_product_result_node_value_resource(settled.get(), error.data(), error.size());
            auto value = std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
            if (!value) return throw_error(env, error[0] ? error.data() : "VJ handler result is not a NodeValue");
            try {
                event = make_event(env, "fulfilled");
                if (!event || !set_named(env, event, "value", value->value())) return nullptr;
                return event;
            } catch (const std::exception& exception) {
                return throw_error(env, exception.what());
            }
        }
        if (settled_type->kind == IR_TYPE_VOID || settled_type->kind == IR_TYPE_I1 ||
            settled_type->kind == IR_TYPE_I64 || settled_type->kind == IR_TYPE_F64) {
            std::string result_error;
            const auto scalar = settled_value->scalar(result_error);
            if (!scalar) return throw_error(env, result_error.c_str());
            napi_value value{};
            event = make_event(env, "fulfilled");
            if (!event || !make_node_scalar_value(env, *scalar, &value) ||
                !set_named(env, event, "value", value)) return nullptr;
            return event;
        }
        napi_value host_object{};
        if (napi_get_reference_value(env, invocation->host_reference, &host_object) != napi_ok || !host_object)
            return throw_error(env, "could not retrieve the host for a retained VJ result");
        auto value = make_product_result_handle(env, host_object, invocation->host, std::move(settled));
        event = make_event(env, "fulfilled");
        return event && set_named(env, event, "value", value) ? event : nullptr;
    }
    auto resource = vj_cpp_product_result_task_rejection_node_value_resource(
        invocation->task.get(), error.data(), error.size());
    if (resource) {
        auto value = std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
        if (!value) return throw_error(env, "rejected VJ Task contains a foreign NodeValue resource");
        try {
            event = make_event(env, "rejected");
            if (!event || !set_named(env, event, "value", value->value())) return nullptr;
            return event;
        } catch (const std::exception& exception) {
            return throw_error(env, exception.what());
        }
    }
    int failure_kind = 0;
    std::size_t required = 0;
    char diagnostic[1024]{};
    if (!vj_cpp_product_result_task_rejection(invocation->task.get(), &failure_kind,
            diagnostic, sizeof(diagnostic), &required, error.data(), error.size())) {
        return throw_error(env, error.data());
    }
    napi_value message{}, js_error{};
    if (!make_string(env, diagnostic, &message) || napi_create_error(env, nullptr, message, &js_error) != napi_ok) {
        return throw_error(env, "could not create JavaScript rejection error");
    }
    event = make_event(env, "rejected");
    if (!event || !set_named(env, event, "value", js_error)) return nullptr;
    (void)failure_kind;
    (void)required;
    return event;
}

napi_value immediate_result_event(InvocationState* invocation) {
    bool failed=false;
    std::array<char,1024> error{};
    if(!vj_cpp_product_result_failed(invocation->task.get(),&failed,error.data(),error.size()))
        return throw_error(invocation->env,error.data());
    napi_value value{};
    if(failed){
        auto resource=vj_cpp_product_result_failure_node_value_resource(
            invocation->task.get(),error.data(),error.size());
        auto node_value=std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
        if(!node_value)return throw_error(invocation->env,error.data());
        try{value=node_value->value();}
        catch(const std::exception& exception){return throw_error(invocation->env,exception.what());}
    }else{
        const auto* result=vj_cpp_product_result_value(invocation->task.get(),error.data(),error.size());
        if(!result)return throw_error(invocation->env,error.data());
        const auto* type=result->type();
        if(!type)return throw_error(invocation->env,"synchronous VJ result has no checked type");
        if(type->kind==IR_TYPE_VOID){
            if(napi_get_undefined(invocation->env,&value)!=napi_ok)
                return throw_error(invocation->env,"could not create synchronous undefined result");
        }else if(type->kind==IR_TYPE_STRING){
            std::string result_error;
            const auto text=result->string(result_error);
            if(!text)return throw_error(invocation->env,result_error.c_str());
            if(!make_node_string_from_wtf8(invocation->env,*text,&value))
                return throw_error(invocation->env,"could not create synchronous String result");
        }else if(result->layouts()->layouts()[result->type_word()-1].resource_kind==
            static_cast<std::uint32_t>(VJCompilerHostType::NodeValue)){
            auto resource=vj_cpp_product_result_node_value_resource(
                invocation->task.get(),error.data(),error.size());
            auto node_value=std::dynamic_pointer_cast<NodeValueResource>(std::move(resource));
            if(!node_value)return throw_error(invocation->env,error.data());
            try{value=node_value->value();}
            catch(const std::exception& exception){return throw_error(invocation->env,exception.what());}
        }else{
            if(type->kind!=IR_TYPE_I1 && type->kind!=IR_TYPE_I64 && type->kind!=IR_TYPE_F64){
                napi_value host_object{};
                if(napi_get_reference_value(invocation->env,invocation->host_reference,&host_object)!=napi_ok || !host_object)
                    return throw_error(invocation->env,"could not retrieve the host for a retained VJ result");
                value=make_product_result_handle(invocation->env,host_object,invocation->host,
                    std::move(invocation->task));
                if(!value)return nullptr;
                napi_value event=make_event(invocation->env,"fulfilled");
                return event && set_named(invocation->env,event,"value",value)?event:nullptr;
            }
            std::string result_error;
            const auto scalar=result->scalar(result_error);
            if(!scalar){
                result_error += " (checked result kind=" + std::to_string(static_cast<unsigned>(type->kind)) + ")";
                return throw_error(invocation->env,result_error.c_str());
            }
            if(!make_node_scalar_value(invocation->env,*scalar,&value))
                return throw_error(invocation->env,"could not create synchronous scalar result");
        }
    }
    napi_value event=make_event(invocation->env,failed?"thrown":"fulfilled");
    if(!event || !set_named(invocation->env,event,"value",value))return nullptr;
    return event;
}

napi_value invocation_step(napi_env env, napi_callback_info info) {
    napi_value self{};
    std::size_t count = 0;
    if (napi_get_cb_info(env, info, &count, nullptr, &self, nullptr) != napi_ok) {
        return throw_error(env, "could not read invocation receiver");
    }
    auto* invocation = unwrap_invocation(env, self);
    if (!invocation || !invocation->host || invocation->host->closed || !invocation->host->session) {
        return throw_error(env, "VJ invocation has no open Node host");
    }
    if(invocation->immediate)return immediate_result_event(invocation);
    if (invocation->pending_ticket) return throw_error(env, "resume the pending Node host effect before pumping again");
    int state = VJ_CPP_PRODUCT_TASK_PENDING;
    std::array<char, 1024> error{};
    if (!vj_cpp_product_result_task_state(invocation->task.get(), &state, error.data(), error.size())) {
        return throw_error(env, error.data());
    }
    if (state != VJ_CPP_PRODUCT_TASK_PENDING) return task_result_event(invocation, state);
    ParkedEffect parked{};
    const int turn = vj_cpp_product_session_pump_async_with_external_effect(
        invocation->host->session.get(), 1, park_node_effect, &parked, error.data(), error.size());
    if (turn < 0) return throw_error(env, error.data());
    if (parked.ticket) {
        invocation->pending_ticket = parked.ticket;
        return pending_effect_event(invocation, parked.ticket);
    }
    if (!vj_cpp_product_result_task_state(invocation->task.get(), &state, error.data(), error.size())) {
        return throw_error(env, error.data());
    }
    return task_result_event(invocation, state);
}

napi_value invocation_complete_effect(napi_env env, napi_callback_info info, bool reject) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size()) {
        return throw_error(env, "Node host effect completion requires ticket and value");
    }
    auto* invocation = unwrap_invocation(env, self);
    if (!invocation || !invocation->host || invocation->host->closed || !invocation->host->session) {
        return throw_error(env, "VJ invocation has no open Node host");
    }
    bool lossless = false;
    std::uint64_t ticket = 0;
    if (napi_get_value_bigint_uint64(env, args[0], &ticket, &lossless) != napi_ok || !lossless ||
        !ticket || ticket != invocation->pending_ticket) return throw_error(env, "Node host effect ticket does not match");
    try {
        auto resource = std::make_shared<NodeValueResource>(env, args[1]);
        std::array<char, 1024> error{};
        auto argument = vj_cpp_product_node_value_argument_create(
            invocation->host->session.get(), std::move(resource), error.data(), error.size());
        if (!argument) return throw_error(env, error.data());
        bool succeeded = false;
        if (reject) {
            succeeded = vj_cpp_product_session_reject_external_effect_node_value(
                invocation->host->session.get(), ticket,
                vj_cpp_product_argument_value(argument.get()), error.data(), error.size());
        } else {
            succeeded = vj_cpp_product_session_resume_external_effect(
                invocation->host->session.get(), ticket,
                vj_cpp_product_argument_value(argument.get()), error.data(), error.size());
        }
        if (!succeeded) return throw_error(env, error.data());
        invocation->pending_ticket = 0;
        napi_value undefined{};
        (void)napi_get_undefined(env, &undefined);
        return undefined;
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

napi_value invocation_resume_string(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != args.size())
        return throw_error(env, "Node String effect completion requires ticket and value");
    auto* invocation = unwrap_invocation(env, self);
    if (!invocation || !invocation->host || invocation->host->closed || !invocation->host->session)
        return throw_error(env, "VJ invocation has no open Node host");
    bool lossless = false;
    std::uint64_t ticket = 0;
    if (napi_get_value_bigint_uint64(env, args[0], &ticket, &lossless) != napi_ok || !lossless ||
        !ticket || ticket != invocation->pending_ticket)
        return throw_error(env, "Node host effect ticket does not match");
    std::string value;
    if (!read_node_string_wtf8(env, args[1], value))
        return throw_error(env, "could not read Node host String effect result");
    std::array<char, 1024> error{};
    if (!vj_cpp_product_session_resume_external_effect_string(invocation->host->session.get(), ticket,
            value.data(), value.size(), error.data(), error.size())) return throw_error(env, error.data());
    invocation->pending_ticket = 0;
    napi_value undefined{};
    (void)napi_get_undefined(env, &undefined);
    return undefined;
}

napi_value invocation_resume(napi_env env, napi_callback_info info) {
    return invocation_complete_effect(env, info, false);
}

napi_value invocation_reject(napi_env env, napi_callback_info info) {
    return invocation_complete_effect(env, info, true);
}

napi_value make_invocation_handle(napi_env env, napi_value self, HostState* host,
    std::uint32_t function, std::span<const napi_value> node_values,
    ProductResultState* retained_result = nullptr) {
    try {
        auto invocation = std::make_unique<InvocationState>();
        invocation->env = env;
        invocation->host = host;
        invocation->arguments.reserve(node_values.size() + (retained_result ? 1 : 0));
        std::vector<vj::engine::cpp::ValueConstruction*> values;
        values.reserve(node_values.size() + (retained_result ? 1 : 0));
        std::array<char, 1024> error{};
        if (retained_result) {
            if (retained_result->host != host || !retained_result->result) {
                return throw_error(env, "VJ result handle belongs to a different or closed host");
            }
            auto argument = vj_cpp_product_result_argument_create(
                host->session.get(), retained_result->result.get(), error.data(), error.size());
            if (!argument) return throw_error(env, error.data());
            values.push_back(vj_cpp_product_argument_value(argument.get()));
            invocation->arguments.push_back(std::move(argument));
        }
        for (napi_value node_value : node_values) {
            auto resource = std::make_shared<NodeValueResource>(env, node_value);
            auto argument = vj_cpp_product_node_value_argument_create(
                host->session.get(), std::move(resource), error.data(), error.size());
            if (!argument) return throw_error(env, error.data());
            values.push_back(vj_cpp_product_argument_value(argument.get()));
            invocation->arguments.push_back(std::move(argument));
        }
        const int asynchronous = vj_cpp_product_session_function_is_async(
            host->session.get(), function, error.data(), error.size());
        if (asynchronous < 0) return throw_error(env, error.data());
        if (asynchronous) {
            invocation->task = vj_cpp_product_session_begin_async_values(
                host->session.get(), function, values, error.data(), error.size());
        } else {
            invocation->task = vj_cpp_product_session_submit_values(
                host->session.get(), function, values, error.data(), error.size());
            invocation->immediate = true;
        }
        if (!invocation->task) return throw_error(env, error.data());
        if (napi_create_reference(env, self, 1, &invocation->host_reference) != napi_ok) {
            return throw_error(env, "could not retain Node host during VJ invocation");
        }
        napi_value object{}, step{}, resume{}, resume_string{}, reject{}, synchronous{};
        if (napi_get_boolean(env, invocation->immediate, &synchronous) != napi_ok ||
            napi_create_object(env, &object) != napi_ok ||
            napi_create_function(env, "step", NAPI_AUTO_LENGTH, invocation_step, nullptr, &step) != napi_ok ||
            napi_create_function(env, "resume", NAPI_AUTO_LENGTH, invocation_resume, nullptr, &resume) != napi_ok ||
            napi_create_function(env, "resumeString", NAPI_AUTO_LENGTH, invocation_resume_string, nullptr, &resume_string) != napi_ok ||
            napi_create_function(env, "reject", NAPI_AUTO_LENGTH, invocation_reject, nullptr, &reject) != napi_ok ||
            !set_named(env, object, "step", step) || !set_named(env, object, "resume", resume) ||
            !set_named(env, object, "resumeString", resume_string) || !set_named(env, object, "reject", reject) ||
            !set_named(env, object, "synchronous", synchronous)) {
            return throw_error(env, "could not create VJ invocation handle");
        }
        if (napi_wrap(env, object, invocation.get(), finalize_invocation, nullptr, nullptr) != napi_ok) {
            return throw_error(env, "could not attach VJ invocation handle");
        }
        (void)invocation.release();
        return object;
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

std::optional<std::uint32_t> find_function(HostState* host, const std::string& name) {
    const auto names = host->program
        ? host->program->source()->function_names()
        : host->source_program->function_names();
    for (std::uint32_t index = 0; index < names.size(); ++index) {
        if (std::string_view(names[index].data(), names[index].size()) == name) return index;
    }
    return {};
}

napi_value host_invoke(napi_env env, napi_callback_info info) {
    std::vector<napi_value> args(129);
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count < 1 || count > 129) {
        return throw_error(env, "VJ host invoke requires a function name and up to 128 values");
    }
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    std::string name;
    if (!read_string(env, args[0], name) || name.empty()) return throw_error(env, "VJ function name must be a non-empty string");
    const auto function = find_function(host, name);
    if (!function) return throw_error(env, "VJ function was not found in the checked artifact");
    return make_invocation_handle(env, self, host, *function,
        std::span<const napi_value>(args.data() + 1, count - 1));
}

napi_value host_invoke_result(napi_env env, napi_callback_info info) {
    std::array<napi_value, 1> args{};
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count != 1) {
        return throw_error(env, "VJ host result invocation requires one exported function name");
    }
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    std::string name;
    if (!read_string(env, args[0], name) || name.empty()) return throw_error(env, "VJ function name must be a non-empty string");
    const auto function = find_function(host, name);
    if (!function) return throw_error(env, "VJ function was not found in the checked artifact");
    std::array<char, 1024> error{};
    const int asynchronous = vj_cpp_product_session_function_is_async(
        host->session.get(), *function, error.data(), error.size());
    if (asynchronous != 0) return throw_error(env, asynchronous < 0 ? error.data() : "VJ result factory must be synchronous");
    auto result = vj_cpp_product_session_submit(host->session.get(), *function, error.data(), error.size());
    if (!result) return throw_error(env, error.data());
    bool failed = false;
    if (!vj_cpp_product_result_failed(result.get(), &failed, error.data(), error.size()) || failed) {
        return throw_error(env, error[0] ? error.data() : "VJ result factory failed");
    }
    return make_product_result_handle(env,self,host,std::move(result));
}

napi_value host_invoke_with_result(napi_env env, napi_callback_info info) {
    std::vector<napi_value> args(130);
    std::size_t count = args.size();
    napi_value self{};
    if (napi_get_cb_info(env, info, &count, args.data(), &self, nullptr) != napi_ok || count < 2 || count > 130) {
        return throw_error(env, "VJ result invocation requires a function name, retained result, and up to 128 values");
    }
    auto* host = unwrap_host(env, self);
    if (!host || host->closed || !host->session) return throw_error(env, "VJ Node host is closed");
    std::string name;
    if (!read_string(env, args[0], name) || name.empty()) return throw_error(env, "VJ function name must be a non-empty string");
    const auto function = find_function(host, name);
    if (!function) return throw_error(env, "VJ function was not found in the checked artifact");
    auto* retained = unwrap_product_result(env, args[1]);
    if (!retained) return throw_error(env, "VJ result invocation requires a retained VJ result handle");
    return make_invocation_handle(env, self, host, *function,
        std::span<const napi_value>(args.data() + 2, count - 2), retained);
}

napi_value create_host_handle(napi_env env, std::unique_ptr<HostState> host) {
    std::array<char, 1024> error{};
    napi_value object{}, invoke{}, invoke_result{}, invoke_with_result{}, prepare_live_handler{}, close{};
    if (napi_create_object(env, &object) != napi_ok ||
        napi_create_function(env, "invoke", NAPI_AUTO_LENGTH, host_invoke, nullptr, &invoke) != napi_ok ||
        napi_create_function(env, "invokeResult", NAPI_AUTO_LENGTH, host_invoke_result, nullptr, &invoke_result) != napi_ok ||
        napi_create_function(env, "invokeWithResult", NAPI_AUTO_LENGTH, host_invoke_with_result, nullptr, &invoke_with_result) != napi_ok ||
        napi_create_function(env, "prepareLiveHandler", NAPI_AUTO_LENGTH, host_prepare_live_handler, nullptr, &prepare_live_handler) != napi_ok ||
        napi_create_function(env, "close", NAPI_AUTO_LENGTH, host_close, nullptr, &close) != napi_ok ||
        !set_named(env, object, "invoke", invoke) ||
        !set_named(env, object, "invokeResult", invoke_result) ||
        !set_named(env, object, "invokeWithResult", invoke_with_result) ||
        !set_named(env, object, "prepareLiveHandler", prepare_live_handler) ||
        !set_named(env, object, "close", close)) {
        return throw_error(env, "could not create VJ Node host handle");
    }
    if (napi_add_env_cleanup_hook(env, cleanup_host, host.get()) != napi_ok) {
        (void)host->close(error.data(), error.size());
        return throw_error(env, "could not register Node environment cleanup");
    }
    host->cleanup_registered = true;
    if (napi_wrap(env, object, host.get(), finalize_host, nullptr, nullptr) != napi_ok) {
        (void)napi_remove_env_cleanup_hook(env, cleanup_host, host.get());
        host->cleanup_registered = false;
        (void)host->close(error.data(), error.size());
        return throw_error(env, "could not attach VJ Node host handle");
    }
    (void)host.release();
    return object;
}

napi_value host_load(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    if (napi_get_cb_info(env, info, &count, args.data(), nullptr, nullptr) != napi_ok || count != args.size()) {
        return throw_error(env, "VJ Node host load requires artifact and producer paths");
    }
    std::string artifact_path, producer_path;
    if (!read_string(env, args[0], artifact_path) || !read_string(env, args[1], producer_path)) {
        return throw_error(env, "artifact and producer paths must be strings");
    }
    try {
        std::array<char, 2048> error{};
        std::string entry_source;
        bool aot_package = false;
        std::shared_ptr<const vj::engine::cpp::ComponentNativeImage> native_image;
        auto program = vj_cpp_product_read_artifact(artifact_path.c_str(), producer_path.c_str(),
            entry_source, error.data(), error.size(), nullptr, nullptr, &aot_package, &native_image);
        if (!program) return throw_error(env, error.data());
        auto host = std::make_unique<HostState>();
        host->env = env;
        host->program = program;
        host->session = vj_cpp_product_session_create_component(std::move(program), entry_source.c_str(),
            error.data(), error.size(), nullptr, nullptr, false, VjCppSqliteProfile::RollbackFull,
            stdout, aot_package, std::move(native_image));
        if (!host->session) return throw_error(env, error.data());
        if (!vj_cpp_product_session_prepare_embedded(host->session.get(), error.data(), error.size())) {
            (void)host->close(error.data(), error.size());
            return throw_error(env, error.data());
        }
        return create_host_handle(env, std::move(host));
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

napi_value host_load_source(napi_env env, napi_callback_info info) {
    std::array<napi_value, 2> args{};
    std::size_t count = args.size();
    if (napi_get_cb_info(env, info, &count, args.data(), nullptr, nullptr) != napi_ok || count != args.size()) {
        return throw_error(env, "VJ Node host source load requires source and executable paths");
    }
    std::string source_path, executable_path;
    if (!read_string(env, args[0], source_path) || !read_string(env, args[1], executable_path)) {
        return throw_error(env, "VJ source and executable paths must be strings");
    }
    try {
        vj::compiler::Frontend frontend;
        if (!frontend.read(source_path.c_str()) ||
            !frontend.check(nullptr, nullptr, executable_path.c_str())) {
            return throw_error(env, "VJ source compilation failed; compiler diagnostics were written to stderr");
        }
        std::array<char, 2048> error{};
        auto program = vj_cpp_product_compile(frontend.analyzer, "main", executable_path.c_str(),
            error.data(), error.size(), nullptr, nullptr, frontend.generation_token());
        if (!program) return throw_error(env, error.data());
        auto host = std::make_unique<HostState>();
        host->env = env;
        host->source_program = program;
        host->session = vj_cpp_product_session_create(std::move(program), frontend.path.c_str(),
            error.data(), error.size(), nullptr, nullptr, false, VjCppSqliteProfile::RollbackFull,
            stdout, false);
        if (!host->session) return throw_error(env, error.data());
        if (!vj_cpp_product_session_prepare_embedded(host->session.get(), error.data(), error.size())) {
            (void)host->close(error.data(), error.size());
            return throw_error(env, error.data());
        }
        return create_host_handle(env, std::move(host));
    } catch (const std::exception& exception) {
        return throw_error(env, exception.what());
    }
}

} // namespace

NAPI_MODULE_INIT() {
    napi_value load{}, load_source{};
    if (napi_create_function(env, "load", NAPI_AUTO_LENGTH, host_load, nullptr, &load) != napi_ok ||
        napi_set_named_property(env, exports, "load", load) != napi_ok ||
        napi_create_function(env, "loadSource", NAPI_AUTO_LENGTH, host_load_source, nullptr, &load_source) != napi_ok ||
        napi_set_named_property(env, exports, "loadSource", load_source) != napi_ok) {
        return throw_error(env, "VJ Node host initialization failed");
    }
    return exports;
}
