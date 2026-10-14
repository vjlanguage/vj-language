/**
 * @file debug_server.hpp
 * @brief VJ Debug Server - JSON over stdio protocol for DAP integration
 * 
 * Provides a debug server that communicates with the VS Code debug adapter
 * using a JSON-based protocol over stdin/stdout. The protocol is designed
 * to match the Debug Adapter Protocol (DAP) message structure.
 * 
 * Protocol Format:
 * - Messages are newline-delimited JSON
 * - Requests: {"seq": N, "type": "request", "command": "...", "arguments": {...}}
 * - Responses: {"seq": N, "request_seq": M, "type": "response", "success": bool, "body": {...}}
 * - Events: {"seq": N, "type": "event", "event": "...", "body": {...}}
 */

#ifndef VJ_DEBUG_SERVER_HPP
#define VJ_DEBUG_SERVER_HPP

#include "vj/vm.hpp"
#include "vj/vm_debug.hpp"
#include "vj/json.hpp"
#include <stdio.h>
#include <stdbool.h>

// ============================================================================
// Debug Server Structure
// ============================================================================

// Forward declarations
struct VjHotReload;

struct VjDebugBreakpointTable {
    char* path;
    uint32_t* lines;
    char** conditions;
    char** logpoints;
    uint32_t* bp_ids;
    size_t count;
    size_t capacity;
};

/**
 * Debug server state
 */
struct VjDebugServer {
    VjVM* vm;                     // Virtual machine
    VjDebugger* debugger;         // Debugger instance
    FILE* input;                  // Input stream (stdin or socket)
    FILE* output;                 // Output stream (stdout or socket)
    int seq;                      // Sequence number for responses/events
    bool running;                 // Server is running
    bool initialized;             // Client has sent initialize request
    bool launched;                // Program has been launched
    char* program_path;           // Path to the program being debugged
    char* source_content;         // Source code content
    
    // TCP server mode
    bool is_tcp_mode;             // Running in TCP mode
    int listen_socket;            // TCP listen socket (-1 if not TCP)
    int client_socket;            // Connected client socket (-1 if not connected)
    
    // Exception breakpoint settings
    bool break_on_caught;         // Break on caught exceptions
    bool break_on_uncaught;       // Break on uncaught exceptions

    // Last exception stop (for DAP exceptionInfo)
    bool has_last_exception;
    bool last_exception_uncaught;
    char last_exception_message[256];
    
    // Breakpoint tracking
    VjDebugBreakpointTable breakpoints;
    
    // Variable reference tracking for scopes
    int next_var_ref;             // Next variable reference ID
    
    // Hot reload support
    struct VjHotReload* hot_reload; // Hot reload manager (NULL if disabled)
    bool hot_reload_enabled;        // Whether hot reload is enabled
};

// ============================================================================
// Server Lifecycle
// ============================================================================

/**
 * Start the debug server (stdio mode)
 * 
 * @param program Path to the VJ program to debug
 * @param in Input stream (typically stdin)
 * @param out Output stream (typically stdout)
 * @return Exit code (0 on success)
 */
int vj_debug_server_start(const char* program, FILE* in, FILE* out);

/**
 * Start the debug server in TCP mode (for attach/remote debugging)
 * 
 * @param port TCP port to listen on
 * @return Exit code (0 on success)
 */
int vj_debug_server_start_tcp(int port);

/**
 * Create a debug server instance
 */
VjDebugServer* vj_debug_server_create(FILE* in, FILE* out);

/**
 * Destroy a debug server and free resources
 */
void vj_debug_server_destroy(VjDebugServer* server);

/**
 * Run the debug server main loop
 */
int vj_debug_server_run(VjDebugServer* server, const char* program);

// ============================================================================
// Protocol Handling
// ============================================================================

/**
 * Process a single message from input
 * 
 * @return true if the server should continue, false to exit
 */
bool vj_debug_server_process_message(VjDebugServer* server);

/**
 * Send a response message
 */
void vj_debug_server_send_response(VjDebugServer* server, int request_seq, 
                                    const char* command, bool success, 
                                    VjJsonValue* body, const char* message);

/**
 * Send an event message
 */
void vj_debug_server_send_event(VjDebugServer* server, const char* event, 
                                 VjJsonValue* body);

// ============================================================================
// Command Handlers
// ============================================================================

void vj_debug_handle_initialize(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_launch(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_set_breakpoints(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_configuration_done(VjDebugServer* server, int seq);
void vj_debug_handle_threads(VjDebugServer* server, int seq);
void vj_debug_handle_stack_trace(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_scopes(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_variables(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_continue(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_next(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_step_in(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_step_in_targets(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_goto_targets(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_goto(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_step_out(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_pause(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_disconnect(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_terminate(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_cancel(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_evaluate(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_completions(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_breakpoint_locations(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_modules(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_loaded_sources(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_set_exception_breakpoints(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_exception_info(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_set_function_breakpoints(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_set_instruction_breakpoints(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_read_memory(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_disassemble(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_data_breakpoint_info(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_set_data_breakpoints(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_set_variable(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_attach(VjDebugServer* server, int seq, VjJsonValue* args);
void vj_debug_handle_hot_reload(VjDebugServer* server, int seq, VjJsonValue* args);

// ============================================================================
// Hot Reload Integration
// ============================================================================

struct VjHotReload;

/**
 * Enable hot reload for this debug server
 * 
 * @param server Debug server
 * @param enabled Whether to enable hot reload
 * @return true on success
 */
bool vj_debug_server_enable_hot_reload(VjDebugServer* server, bool enabled);

/**
 * Get the hot reload instance for this server
 * 
 * @param server Debug server
 * @return Hot reload instance or NULL
 */
struct VjHotReload* vj_debug_server_get_hot_reload(VjDebugServer* server);

/**
 * Check for hot reload updates (call in debug loop)
 * 
 * @param server Debug server
 */
void vj_debug_server_check_hot_reload(VjDebugServer* server);

#endif // VJ_DEBUG_SERVER_HPP
