/** @file vj_native_markdown_interop.cpp */
#include "vj/runtime/vj_native_markdown_impl.hpp"
#include "runtime/vj_native_runtime.hpp"

extern "C" {
VjNativeString* vj_markdown_render_html(const VjNativeString* source) {
    return vj::runtime::markdown_render_html_impl(source);
}
}
