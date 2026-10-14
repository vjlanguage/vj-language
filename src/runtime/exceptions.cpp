/**
 * @file exceptions.cpp
 * @brief Exception handling implementation
 */

#include "vj/runtime/exceptions_impl.hpp"

#include "../utils/vj_alloc.hpp"

#include "vj/exceptions.hpp"
#include "vj/vm.hpp"
#include "vj/bytecode.hpp"
#include "vj/stack.hpp"
#include "vj/callframe.hpp"
#include "vj/value.hpp"

#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace vj::runtime {

namespace {

const char* exception_type_names[] = {
    [VJ_EXCEPTION_NONE]            = "None",
    [VJ_EXCEPTION_ERROR]           = "Error",
    [VJ_EXCEPTION_TYPE_ERROR]      = "TypeError",
    [VJ_EXCEPTION_VALUE_ERROR]     = "ValueError",
    [VJ_EXCEPTION_INDEX_ERROR]     = "IndexError",
    [VJ_EXCEPTION_KEY_ERROR]       = "KeyError",
    [VJ_EXCEPTION_NAME_ERROR]      = "NameError",
    [VJ_EXCEPTION_ATTRIBUTE_ERROR] = "AttributeError",
    [VJ_EXCEPTION_RUNTIME_ERROR]   = "RuntimeError",
    [VJ_EXCEPTION_MEMORY_ERROR]    = "MemoryError",
    [VJ_EXCEPTION_IO_ERROR]        = "IOError",
    [VJ_EXCEPTION_ASSERTION_ERROR] = "AssertionError",
    [VJ_EXCEPTION_IMPORT_ERROR]    = "ImportError",
    [VJ_EXCEPTION_SYNTAX_ERROR]    = "SyntaxError",
    [VJ_EXCEPTION_USER]            = "Exception",
};

uint32_t get_line_from_pc(BCModule* module, VjFunction* func, const uint8_t* ip) {
    if (!module || !func || !ip) return 0;
    if (!module->debug_info || module->debug_count == 0) return 0;

    size_t const pc = static_cast<size_t>(ip - module->code);

    for (size_t i = 0; i < module->debug_count; i++) {
        BCDebugInfo const* di = &module->debug_info[i];
        if (di->func_idx == func->func_idx && di->lines && di->line_count > 0) {
            uint32_t line = di->lines[0].line;
            for (size_t j = 0; j < di->line_count; j++) {
                if (di->lines[j].pc <= pc) {
                    line = di->lines[j].line;
                } else {
                    break;
                }
            }
            return line;
        }
    }

    return 0;
}

VjExceptionHandler* s_handler_stack = nullptr;

}  // namespace

const char* exception_type_name_impl(VjExceptionType type) {
    int t = 0;
    memcpy(&t, &type, sizeof(t));
    if (t >= 0 && t < VJ_EXCEPTION_COUNT) {
        return exception_type_names[t];
    }
    return "UnknownException";
}

VjException* exception_create_impl(VjExceptionType type, const char* message) {
    VjException* ex = static_cast<VjException*>(vj_heap_calloc(1, sizeof(VjException)));
    if (!ex) return nullptr;

    ex->type = type;

    if (message) {
        size_t const len = strlen(message);
        ex->message = static_cast<char*>(vj_heap_alloc(len + 1));
        if (ex->message) {
            memcpy(ex->message, message, len + 1);
        }
    }

    ex->frames = nullptr;
    ex->frame_count = 0;
    ex->cause = nullptr;

    return ex;
}

VjException* exception_createf_impl(VjExceptionType type, const char* format, va_list args) {
    char buffer[1024];

    vsnprintf(buffer, sizeof(buffer), format, args);

    return exception_create_impl(type, buffer);
}

void exception_free_impl(VjException* ex) {
    if (!ex) return;

    if (ex->message) {
        vj_heap_free(ex->message);
    }

    if (ex->frames) {
        vj_heap_free(ex->frames);
    }

    if (ex->cause) {
        exception_free_impl(ex->cause);
    }

    vj_heap_free(ex);
}

void throw_impl(VjVM* vm, VjException* ex) {
    if (!vm || !ex) {
        if (ex) exception_print_impl(ex);
        return;
    }

    vj_vm_throw(vm, static_cast<int>(ex->type), ex->message);
}

void throw_error_impl(VjVM* vm, VjExceptionType type, const char* message) {
    if (vm) {
        vj_vm_throw(vm, static_cast<int>(type), message);
    } else {
        VjException* ex = exception_create_impl(type, message);
        if (ex) {
            exception_print_impl(ex);
            exception_free_impl(ex);
        }
    }
}

void throw_errorf_impl(VjVM* vm, VjExceptionType type, const char* format, va_list args) {
    char buffer[1024];

    vsnprintf(buffer, sizeof(buffer), format, args);

    throw_error_impl(vm, type, buffer);
}

bool exception_pending_impl(VjVM* vm) {
    return vj_vm_has_exception(vm);
}

VjException* exception_get_impl(VjVM* vm) {
    if (!vm) return nullptr;

    VjRuntimeException const* rex = vj_vm_get_exception(vm);
    if (!rex) return nullptr;

    return exception_create_impl(static_cast<VjExceptionType>(rex->type), rex->message);
}

VjException* exception_clear_impl(VjVM* vm) {
    if (!vm) return nullptr;

    VjRuntimeException const* rex = vj_vm_get_exception(vm);
    if (!rex) return nullptr;

    VjException* ex = exception_create_impl(static_cast<VjExceptionType>(rex->type), rex->message);
    vj_vm_clear_exception(vm);
    return ex;
}

void exception_capture_trace_impl(VjVM* vm, VjException* ex) {
    if (!ex) return;
    if (!vm) {
        ex->frames = nullptr;
        ex->frame_count = 0;
        return;
    }

    VjCallStack const* call_stack = &vm->stack.call_stack;
    size_t const frame_count = call_stack->frame_count;

    if (frame_count == 0) {
        ex->frames = nullptr;
        ex->frame_count = 0;
        return;
    }

    VjStackFrame* frames = static_cast<VjStackFrame*>(vj_heap_calloc(frame_count, sizeof(VjStackFrame)));
    if (!frames) {
        ex->frames = nullptr;
        ex->frame_count = 0;
        return;
    }

    for (size_t i = 0; i < frame_count; i++) {
        size_t const src_idx = frame_count - 1 - i;
        VjCallFrame const* cf = &call_stack->frames[src_idx];
        VjStackFrame* sf = &frames[i];

        if (cf->closure && cf->closure->function) {
            VjFunction* func = cf->closure->function;

            if (func->name) {
                sf->function_name = func->name->chars;
            } else {
                sf->function_name = "<anonymous>";
            }

            if (func->module) {
                BCModule* module = func->module;

                if (module->source_file) {
                    sf->file_name = module->source_file;
                } else if (module->name) {
                    sf->file_name = module->name;
                } else {
                    sf->file_name = "<unknown>";
                }

                sf->line = get_line_from_pc(module, func, cf->ip);
            } else {
                sf->file_name = "<unknown>";
                sf->line = 0;
            }
        } else {
            sf->function_name = "<native>";
            sf->file_name = "<native>";
            sf->line = 0;
        }

        sf->column = 0;
    }

    ex->frames = frames;
    ex->frame_count = frame_count;
}

void exception_print_impl(const VjException* ex) {
    if (!ex) return;

    fprintf(stderr, "%s: %s\n",
            exception_type_name_impl(ex->type),
            ex->message ? ex->message : "(no message)");

    if (ex->frame_count > 0) {
        fprintf(stderr, "Stack trace:\n");
        for (size_t i = 0; i < ex->frame_count; i++) {
            const VjStackFrame* frame = &ex->frames[i];
            fprintf(stderr, "  at %s (%s:%u:%u)\n",
                    frame->function_name ? frame->function_name : "<anonymous>",
                    frame->file_name ? frame->file_name : "<unknown>",
                    frame->line,
                    frame->column);
        }
    }

    if (ex->cause) {
        fprintf(stderr, "Caused by: ");
        exception_print_impl(ex->cause);
    }
}

void exception_push_handler_impl(VjVM* vm, VjExceptionHandler* handler) {
    if (!handler) return;

    if (vm) {
        (void)vm;
    }

    handler->next = s_handler_stack;
    s_handler_stack = handler;
}

VjExceptionHandler* exception_pop_handler_impl(VjVM* vm) {
    (void)vm;

    if (!s_handler_stack) return nullptr;

    VjExceptionHandler* handler = s_handler_stack;
    s_handler_stack = handler->next;
    handler->next = nullptr;

    return handler;
}

}  // namespace vj::runtime
