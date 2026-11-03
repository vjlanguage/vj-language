#pragma once

#include "vj/module.hpp"

/**
 * Internal package-loader entrypoint. The canonical path must have been
 * resolved and admitted by the current package transaction before use.
 */
VJModule* module_loader_load_resolved(VJModuleLoader* loader,
                                     const char* canonical_module_path);
