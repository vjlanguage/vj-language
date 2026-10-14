#pragma once

struct VjNativeString;

namespace vj::runtime {

VjNativeString* markdown_render_html_impl(const VjNativeString* source);

}  // namespace vj::runtime
