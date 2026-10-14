/** @file vj_native_gc_api.cpp */
#include "vj/runtime/vj_native_gc_api_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"

#include "vj/gc_diagnostics.hpp"

#include "runtime/vj_native_runtime.hpp"

namespace vj::runtime {

int64_t gc_metric_impl(int64_t metric_id) {
    // Native executables do not share the VM object-heap collector. Expose the
    // std.gc metric API with zeroed stable fields; invalid IDs return -1.
    if (metric_id < 1 || metric_id > 21) {
        return -1;
    }
    return 0;
}

VjNativeString* gc_export_report_impl(void) {
    VjGcDiagnosticSnapshot const snap{};
    char buf[2048];
    size_t const written = vj_gc_diagnostics_format_json(&snap, buf, sizeof(buf));
    if (written == 0 || written >= sizeof(buf)) {
        return native_make_string_impl("{}", 2);
    }
    return native_make_string_impl(buf, written);
}

}  // namespace vj::runtime
