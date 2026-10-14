#ifndef VJ_WORKFLOW_STATE_STORE_CLI_IMPL_HPP
#define VJ_WORKFLOW_STATE_STORE_CLI_IMPL_HPP

#include <cstdint>
#include <string>

namespace vj::workflow {

// Executes the durable standalone workflow control-plane command against the
// same SQLite/WAL state store used by the native runtime.
bool execute_state_store_cli(const char* database_path, uint64_t now_unix_ms,
                             int argc, const char* const* argv,
                             std::string* output, std::string* error);

} // namespace vj::workflow

#endif
