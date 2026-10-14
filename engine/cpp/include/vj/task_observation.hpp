#pragma once
#include "vj/native_abi.h"
#include "vj/task_observation_key.hpp"
#include <cstdint>

namespace vj::engine::cpp {
TaskObservationKey task_observation_key(void* scheduler, VjValue task) noexcept;
VjStatus spawn_observed_callable(void* scheduler, VjValue callable, std::uint32_t signature,
    const VjValue* arguments, std::uint64_t argument_count, VjValue* result,
    char* error, std::uint64_t error_size, TaskObservationKey origin);
} // namespace vj::engine::cpp
