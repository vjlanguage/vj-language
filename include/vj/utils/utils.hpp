#pragma once
/**
 * @file utils.hpp
 * @brief Root namespace for C++20 utility module implementations.
 *
 * Individual utilities live in sibling headers (`arena.hpp`, `vector.hpp`, …)
 * and are wired through their C++ interop translation units.
 *
 * @namespace vj::utils
 * @see arena.hpp
 * @see vector.hpp
 * @see hashtable.hpp
 * @see buffer.hpp
 * @see debug.hpp
 * @see ownership.hpp
 * @see arena_lifetime.hpp
 * @see raii_guards.hpp
 * @see arena_guard.hpp
 */

#include "vj/utils/ownership.hpp"
#include "vj/utils/arena_lifetime.hpp"

namespace vj::utils {}
