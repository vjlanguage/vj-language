/**
 * @file ir_serial.h
 * @brief Diagnostic VJ IR text emission.
 *
 * This is a one-way debugging view used by `vjc --emit-ir`. It is not a
 * persistence, caching, interchange, or parseable source format.
 */

#ifndef VJ_IR_SERIAL_HPP
#define VJ_IR_SERIAL_HPP

#include "vj/ir.hpp"
#include <stdbool.h>
#include <stdio.h>

bool ir_serialize_text(const IRModule* module, FILE* out);

#endif // VJ_IR_SERIAL_H
