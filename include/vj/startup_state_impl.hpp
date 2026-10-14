#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

// Inspect a serialized startup-state payload without allocating or restoring
// its values. The result contains the authenticated metadata identities used
// by typed objects in the payload. This is an implementation boundary for the
// prepared-image loader: it lets that loader admit only the metadata closure
// required by the selected state instead of parsing every dependency graph.
bool vj_startup_state_collect_type_artifact_identities(
    const uint8_t* bytes, size_t size, std::vector<uint64_t>* identities);
