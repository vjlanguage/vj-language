/** @file vj_native_gc_api_interop.cpp */
#include "vj/runtime/vj_native_gc_api_impl.hpp"

#include "runtime/vj_native_runtime.hpp"

extern "C" {
int64_t vj_gc_metric(int64_t metric_id) {
    return vj::runtime::gc_metric_impl(metric_id);
}

VjNativeString* vj_gc_export_report(void) {
    return vj::runtime::gc_export_report_impl();
}
}
