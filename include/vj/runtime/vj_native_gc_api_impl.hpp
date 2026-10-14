#pragma once

#include <stdint.h>

struct VjNativeString;

namespace vj::runtime {

int64_t gc_metric_impl(int64_t metric_id);
VjNativeString* gc_export_report_impl(void);

}  // namespace vj::runtime
