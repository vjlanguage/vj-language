# Module System - TODO

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> **Historical supporting planning record.** This document preserves pre-C++20-convergence context and is not a current task-status, implementation-ownership, grammar-contract, product-priority, or release-scope authority. Use the current authoritative plans instead.

**Status**: 100% Complete  
**Last Update**: 2026-03-01

## ✅ Completed Features

- [x] Import/export parsing (all forms)
- [x] Module loading and resolution
- [x] Selective imports: `import std.math.{ PI, E }`
- [x] Namespace imports: `import std.math`
- [x] Scope resolution: `module::function()`
- [x] **Module dot access: `module.member()`** ✨ NEW
- [x] Circular dependency detection
- [x] Module caching
- [x] Path normalization
- [x] Standard library (std.math, std.string)
- [x] Symbol conflict resolution
- [x] Global built-in I/O functions (print, println, eprint, eprintln, flush, clear, readln)

---

## 🔲 Remaining Tasks

### 1. Standard Library Expansion 📚
**Priority**: High  
**Effort**: 1-2 weeks per module  
**Status**: In Progress

**Missing Modules**:

#### ✅ 2.1. `std.fs` - File System Operations (COMPLETED)
**Status**: ✅ Complete  
**Completed**: 2026-02-19

**Implemented Functions**:
- [x] `fs.read(path: string) -> string` (_fs_read_file)
- [x] `fs.write(path: string, content: string) -> bool` (_fs_write_file)
- [x] `fs.append(path: string, content: string) -> bool` (_fs_append_file)
- [x] `fs.exists(path: string) -> bool` (_fs_exists)
- [x] `fs.mkdir(path: string) -> bool` (_fs_mkdir)
- [x] `fs.delete(path: string) -> bool` (_fs_remove)
- [x] `fs.listDir(path: string) -> [string]` (_fs_read_dir)
- [x] `fs.is_file(path: string) -> bool` (_fs_is_file)
- [x] `fs.is_dir(path: string) -> bool` (_fs_is_dir)
- [x] `fs.file_size(path: string) -> int` (_fs_file_size)
- [x] `fs.copy_file(src: string, dst: string) -> bool` (_fs_copy_file)
- [x] `fs.rename(old: string, new: string) -> bool` (_fs_rename)
- [x] `fs.abs_path(path: string) -> string` (_fs_absolute_path)
- [x] `fs.cwd() -> string` (_fs_cwd)
- [x] `fs.chdir(path: string) -> bool` (_fs_chdir)

**Files Created/Modified**:
- `stdlib/std/fs.vj` - Module implementation with native function wrappers
- `src/vm/vm.c` - Native C implementations (15 functions)
- `src/semantic/semantic_analyzer.c` - Registered as built-in functions
- `vscode-vj/server/src/diagnostics.ts` - Added to built-ins list
- `examples/tests/testFs.vj` - Comprehensive test suite

**Test Results**: All tests passing ✅

#### ✅ 2.2. `std.time` - Time/Date Operations (COMPLETED)
**Status**: ✅ Complete  
**Completed**: 2026-02-19

**Implemented Functions**:
- [x] `time.now() -> int` (_time_now)
- [x] `time.sleep(ms: int) -> void` (_time_sleep)
- [x] `time.format(timestamp: int, format: string) -> string` (_time_format)
- [x] `time.parse(str: string, format: string) -> int` (_time_parse)
- [x] `time.year() -> int` (_time_year)
- [x] `time.month() -> int` (_time_month)
- [x] `time.day() -> int` (_time_day)
- [x] `time.hour() -> int` (_time_hour)
- [x] `time.minute() -> int` (_time_minute)
- [x] `time.second() -> int` (_time_second)

**Files Created/Modified**:
- `stdlib/std/time.vj` - Module implementation with native function wrappers
- `src/vm/vm.c` - Native C implementations (11 functions)
- `src/semantic/semantic_analyzer.c` - Registered as built-in functions
- `vscode-vj/server/src/diagnostics.ts` - Added to built-ins list
- `examples/tests/testTime.vj` - Comprehensive test suite

**Test Results**: All tests passing ✅
- Timestamp retrieval (Unix epoch)
- Date/time components (year, month, day, hour, minute, second)
- Time formatting with strftime (ISO dates, custom formats)
- Time parsing with strptime (Unix only)
- Sleep function (millisecond precision)

#### ✅ 2.3. `std.collections` - Data Structures (COMPLETED)
**Status**: ✅ Complete  
**Completed**: 2026-02-21

**Implementation**: Handle-based design with integer IDs (max 64 instances each). All values stored as strings; JSON arrays for bulk retrieval via cJSON.

**HashMap Functions** (10):
- [x] `_map_new() -> int` — Create new HashMap, returns handle ID
- [x] `_map_set(id: int, key: string, value: string) -> bool` — Set key-value pair
- [x] `_map_get(id: int, key: string) -> string` — Get value by key
- [x] `_map_has(id: int, key: string) -> bool` — Check if key exists
- [x] `_map_remove(id: int, key: string) -> bool` — Remove key
- [x] `_map_size(id: int) -> int` — Get number of entries
- [x] `_map_keys(id: int) -> string` — Get all keys as JSON array
- [x] `_map_values(id: int) -> string` — Get all values as JSON array
- [x] `_map_clear(id: int) -> bool` — Remove all entries
- [x] `_map_free(id: int) -> bool` — Free the HashMap

**HashSet Functions** (8):
- [x] `_set_new() -> int` — Create new HashSet, returns handle ID
- [x] `_set_add(id: int, value: string) -> bool` — Add value (rejects duplicates)
- [x] `_set_has(id: int, value: string) -> bool` — Check if value exists
- [x] `_set_remove(id: int, value: string) -> bool` — Remove value
- [x] `_set_size(id: int) -> int` — Get number of elements
- [x] `_set_values(id: int) -> string` — Get all values as JSON array
- [x] `_set_clear(id: int) -> bool` — Remove all elements
- [x] `_set_free(id: int) -> bool` — Free the HashSet

**Vector Functions** (11):
- [x] `_vec_new() -> int` — Create new Vector (initial capacity 16), returns handle ID
- [x] `_vec_push(id: int, value: string) -> bool` — Push value to end
- [x] `_vec_pop(id: int) -> string` — Pop value from end
- [x] `_vec_get(id: int, index: int) -> string` — Get value at index
- [x] `_vec_set(id: int, index: int, value: string) -> bool` — Set value at index
- [x] `_vec_size(id: int) -> int` — Get number of elements
- [x] `_vec_remove(id: int, index: int) -> bool` — Remove element at index
- [x] `_vec_clear(id: int) -> bool` — Remove all elements
- [x] `_vec_contains(id: int, value: string) -> bool` — Check if value exists
- [x] `_vec_capacity(id: int) -> int` — Get current capacity
- [x] `_vec_free(id: int) -> bool` — Free the Vector

**Files Created/Modified**:
- `stdlib/std/collections.vj` - Module implementation with native function wrappers
- `src/vm/vm.c` - Native C implementations (29 functions)
- `src/semantic/semantic_analyzer.c` - Registered as built-in functions
- `vscode-vj/server/src/diagnostics.ts` - Added to built-ins list
- `examples/tests/testCollections.vj` - Comprehensive test suite (20 tests)

**Test Results**: All 20 tests passing ✅

#### ✅ 2.4. `std.json` - JSON Parsing (COMPLETED)
**Status**: ✅ Complete  
**Completed**: 2026-02-19

**Implementation**: Wraps the vendored cJSON library (src/vendor/cJSON/cJSON.c)

**Implemented Functions** (15 functions):
- [x] `json.parse(json: string) -> string` (_json_parse) - Parse/normalize JSON
- [x] `json.stringify(obj: string) -> string` (_json_stringify) - Compact JSON
- [x] `json.pretty(json: string) -> string` (_json_pretty) - Pretty-print JSON
- [x] `json.is_valid(json: string) -> bool` (_json_is_valid) - Validate JSON
- [x] `json.get(obj: string, path: string) -> string` (_json_get) - Get by path
- [x] `json.set(obj: string, key: string, value: string) -> string` (_json_set) - Set key
- [x] `json.has(obj: string, key: string) -> bool` (_json_has) - Check key exists
- [x] `json.keys(obj: string) -> string` (_json_keys) - Get object keys
- [x] `json.values(obj: string) -> string` (_json_values) - Get object values
- [x] `json.remove(obj: string, key: string) -> string` (_json_remove) - Remove key
- [x] `json.length(json: string) -> int` (_json_length) - Array/object size
- [x] `json.type_of(json: string) -> string` (_json_type) - Get JSON type
- [x] `json.merge(a: string, b: string) -> string` (_json_merge) - Merge objects
- [x] `json.array_get(arr: string, index: int) -> string` (_json_array_get) - Get array item
- [x] `json.array_push(arr: string, value: string) -> string` (_json_array_push) - Push to array

**Files Created/Modified**:
- `stdlib/std/json.vj` - Module implementation with native function wrappers
- `src/vm/vm.c` - Native C implementations wrapping cJSON (15 functions)
- `src/semantic/semantic_analyzer.c` - Registered as built-in functions
- `vscode-vj/server/src/diagnostics.ts` - Added to built-ins list
- `examples/tests/testJson.vj` - Comprehensive test suite (12 test groups)

**Test Results**: All tests passing ✅
- Parse and validate JSON strings
- Compact stringify and pretty printing
- Path-based access (dot notation, array indices, nested paths)
- Set/remove/merge object operations
- Array operations (get by index, push)
- Type detection (object, array, string, number, boolean, null)
- Complex nested JSON traversal

#### ✅ 2.5. `std.net` - Network Operations (COMPLETED)
**Status**: ✅ Complete  
**Completed**: 2026-02-20

**Implementation**: Wraps the vendored mongoose library (src/vendor/mongoose/mongoose.c)

**Implemented Functions** (17 functions):

**HTTP Client** (4 functions):
- [x] `net.http_get(url: string) -> string` (_net_http_get) - GET request, returns body
- [x] `net.http_post(url: string, body: string, content_type: string) -> string` (_net_http_post) - POST request
- [x] `net.http_request(method: string, url: string, headers: string, body: string) -> string` (_net_http_request) - Full HTTP request, returns JSON {status, body, headers}
- [x] `net.http_status(url: string) -> int` (_net_http_status) - GET status code only

**HTTP/WebSocket Server** (6 functions):
- [x] `net.listen(url: string) -> int` (_net_listen) - Start server, returns server ID
- [x] `net.server_poll(server_id: int, timeout_ms: int) -> string` (_net_server_poll) - Poll for events, returns JSON event
- [x] `net.server_reply(server_id: int, conn_id: int, status: int, headers: string, body: string) -> bool` (_net_server_reply) - Send HTTP response
- [x] `net.ws_send(server_id: int, conn_id: int, data: string) -> bool` (_net_ws_send) - Send WebSocket message
- [x] `net.serve_dir(server_id: int, conn_id: int, uri_prefix: string, dir_path: string) -> bool` (_net_serve_dir) - Serve static files
- [x] `net.server_stop(server_id: int) -> bool` (_net_server_stop) - Stop server

**TCP Client** (4 functions):
- [x] `net.tcp_connect(url: string) -> int` (_net_tcp_connect) - Connect TCP, returns conn ID
- [x] `net.tcp_send(conn_id: int, data: string) -> bool` (_net_tcp_send) - Send data
- [x] `net.tcp_recv(conn_id: int, timeout_ms: int) -> string` (_net_tcp_recv) - Receive data
- [x] `net.tcp_close(conn_id: int) -> bool` (_net_tcp_close) - Close connection

**URL Utilities** (3 functions):
- [x] `net.url_parse(url: string) -> string` (_net_url_parse) - Parse URL to JSON {scheme, host, port, path, query}
- [x] `net.encode_url(str: string) -> string` (_net_encode_url) - URL-encode string
- [x] `net.decode_url(str: string) -> string` (_net_decode_url) - URL-decode string

**Files Created/Modified**:
- `stdlib/std/net.vj` - Module implementation with native function wrappers
- `src/vm/vm.c` - Native C implementations wrapping mongoose (17 functions)
- `src/semantic/semantic_analyzer.c` - Registered as built-in functions
- `vscode-vj/server/src/diagnostics.ts` - Added to built-ins list

**Test Results**: Build passing ✅

#### 2.6. `std.http` - HTTP Client (Superseded)
**Status**: ⚠️ Superseded by `std.net`  
The HTTP client functionality is now part of `std.net` module which provides a unified networking API including HTTP client/server, WebSocket, and TCP via the mongoose library.

#### 2.7. `std.collections` — See section 2.3 above (COMPLETED)

---

### 3. Re-export Enhancement ⚠️ OPTIONAL
**Priority**: Low  
**Status**: ⚠️ Partial

- [ ] `pub use` syntax
- [x] `pub(crate)`, `pub(super)` modifiers (DONE: Fully implemented in parser and resolver)

### 4. Module Visibility Enhancements 🔒
**Priority**: Low  
**Status**: ✅ Complete (parser + resolver fully implemented)

- [x] `pub(crate)` - crate-wide visibility (DONE: parse_visibility + resolver_check_visibility)
- [x] `pub(super)` - parent module visibility (DONE: parse_visibility + resolver_check_visibility)
- [x] `pub(in path)` - path-specific visibility (DONE: parse_visibility + resolver_check_visibility)

---

## 📊 Summary

- **Module System**: 100% Complete ✅
- **Standard Library**: 5 modules, 87 native functions total
  - ✅ `std.fs` - 15 file system functions (Complete)
  - ✅ `std.time` - 11 time/date functions (Complete)
  - ✅ `std.collections` - 29 collection functions: HashMap(10) + HashSet(8) + Vector(11) (Complete)
  - ✅ `std.json` - 15 JSON functions wrapping cJSON (Complete)
  - ✅ `std.net` - 17 networking functions wrapping mongoose (Complete)
- **Vendored Libraries**:
  - ✅ cJSON v1.7.18 — `src/vendor/cJSON/`
  - ✅ mongoose — `src/vendor/mongoose/`
- **Server Runtime**: ✅ Event loop, default HTTP response, graceful shutdown (SIGINT/SIGTERM)
- **Formatter (vjfmt)**: ✅ Comment preservation, import grouping, `} else {` placement, namespace import syntax
- **VSCode Extension**: v0.2.19 — Comment highlighting, auto-discover vjfmt, formatting integration
- **Build System**: ✅ All module tests passing (semantic sources linked)
- **Production Ready**: ✅ Yes

---

## ✅ Tooling Fixes (2026-02-26)

### Parser: Contextual Keywords as Function Names
**Status**: ✅ Complete

`get`, `set`, `delete` are reserved keywords (`TOKEN_KW_GET`, `TOKEN_KW_SET`, `TOKEN_KW_DELETE`) but must be usable as function names in stdlib modules (e.g., `std.fs.delete()`, `std.array.get()`).

**Fixed in**:
- [x] `src/parser/statement.c` — `decl_parse_function()` now accepts `get`, `set`, `delete` (and `new`) as contextual keywords for function names
- [x] `vscode-vj/server/src/parser.ts` — `parseFunctionDeclaration()` allows same contextual keywords

### Formatter: Export Declaration Support
**Status**: ✅ Complete

`vjfmt` previously output `/* unsupported declaration */` for all `export func ...` declarations.

**Fixed in**:
- [x] `src/format/formatter.c` — Added `DECL_EXPORT` case in `format_decl()` to emit `export` prefix and recurse into inner declaration
- [x] `src/format/formatter.c` — `AST_TYPE_ARRAY` now outputs `[T]` prefix syntax instead of `T[]` postfix

### Formatter: Comment Preservation
**Status**: ✅ Complete

Comments (`///` doc comments and `//` inline comments) were stripped during formatting because `ast_attach_comments` didn't recurse into `DECL_EXPORT` wrappers.

**Fixed in**:
- [x] `src/parser/parser_comments.c` — `attach_comments_to_decl()` now recurses into `DECL_EXPORT` nodes to process the inner function body's statements, ensuring inline comments like `// Built-in implementation` are consumed and don't block subsequent doc comment collection

### VSCode Extension: `[T]` Array Type Syntax
**Status**: ✅ Complete

The VSCode extension parser only supported postfix `T[]` syntax, not the prefix `[T]` syntax used in stdlib files.

**Fixed in**:
- [x] `vscode-vj/server/src/parser.ts` — `parseType()` now handles `[T]` prefix array type syntax

---

## ✅ Server Runtime Fixes (2026-02-28)

### Server Keep-Alive Event Loop
**Status**: ✅ Complete

After `vj_vm_run()` completes, the process exited immediately even if an HTTP server was listening. The server needs an event loop to continue accepting connections.

**Fixed in**:
- [x] `src/vm/vm.c` — Added `vj_net_has_active_servers()`, `vj_net_poll_active_servers()`, `vj_net_stop_all_servers()` public API functions
- [x] `include/vj/vm.hpp` — Declared the 3 new net lifecycle functions
- [x] `src/main.c` — Added `vj_signal_handler` (SIGINT/SIGTERM), event loop after `vj_vm_run()` that polls active servers every 100ms until shutdown signal

### Server Default HTTP Response
**Status**: ✅ Complete

Servers accepted TCP connections but never sent HTTP responses. Browsers received empty replies.

**Fixed in**:
- [x] `src/vm/vm.c` — `server_event_handler` now calls `mg_http_reply()` with a default JSON response `{"server":"vj","status":"running","method":"...","uri":"..."}` when `has_custom_handler` is false
- [x] `src/vm/vm.c` — Added `has_custom_handler` field to `VjNetServer` struct (defaults to false via zero-init)

---

## ✅ Build System Fixes (2026-02-28)

### Module Test Compilation Errors
**Status**: ✅ Complete

4 module tests (`test_module_coverage`, `test_module`, `test_nested_modules`, `test_module_edge_cases`) failed to compile due to missing semantic analyzer source files in `build.zig`.

**Fixed in**:
- [x] `build.zig` — Added 9 semantic source files (`semantic_analyzer.c`, `semantic_error.c`, `scope.c`, `symbol_table.c`, `type.c`, `type_checker.c`, `type_compat.c`, `type_infer.c`, `type_guard.c`) to all 4 module test configurations

---

## ✅ VSCode Extension Fixes (2026-02-28 — 2026-03-01)

### Comment Highlighting in Function Bodies
**Status**: ✅ Complete (v0.2.18)

Comments inside `{ }` blocks didn't render with comment styling. Root cause: the `#imports` "Selective import with braces" TextMate pattern used `"begin": "\\{"` which matched **any** `{` in the file (including function bodies), creating a scope without `#comments` sub-patterns.

**Fixed in**:
- [x] `vscode-vj/syntaxes/vj.tmLanguage.json` — Changed import braces pattern to `"begin": "\\b(import)\\s*\\{"` so it only matches `import {` destructuring, not arbitrary `{` blocks

### Formatter: Namespace Import Syntax
**Status**: ✅ Complete (v0.2.19)

`import * as net from "std.net"` was incorrectly formatted as `import std.net.* as net`.

**Fixed in**:
- [x] `src/format/formatter.c` — `DECL_IMPORT` `IMPORT_NAMESPACE` case now emits `import * as <alias> from "<module>"` instead of `import <module>.* as <alias>`

### Formatter: `else` Placement
**Status**: ✅ Complete (v0.2.19)

`} else {` was formatted as `}\nelse {` (else on new line) because the block formatter always emits a newline after `}`.

**Fixed in**:
- [x] `src/format/formatter.c` — `STMT_IF` handler now strips the trailing newline from the then-branch `}` before emitting ` else`

### Formatter: Comment Preservation in Blocks
**Status**: ✅ Complete (v0.2.19)

Comments at the end of a block (or in an empty block) were lost because no subsequent AST node existed to receive them as leading trivia.

**Fixed in**:
- [x] `include/vj/ast.hpp` — Added `inner_comments`, `inner_comment_count`, `end_line` fields to `ASTBlockStmt`
- [x] `src/parser/ast.c` — `ast_block_stmt()` initializes new fields
- [x] `src/parser/statement.c` — Records `end_line` from closing `}` token
- [x] `src/parser/parser_comments.c` — `attach_comments_to_stmt` `STMT_BLOCK` case collects orphaned comments between last statement and `}` into `inner_comments`
- [x] `src/format/formatter.c` — `STMT_BLOCK` handler emits `inner_comments` before closing `}`

### Formatter: Blank Lines Between Imports
**Status**: ✅ Complete (v0.2.19)

Consecutive import declarations were separated by a blank line. They should be grouped together.

**Fixed in**:
- [x] `src/format/formatter.c` — `vj_formatter_format_program()` skips blank line insertion between consecutive `DECL_IMPORT` declarations

### Extension: Auto-discover vjfmt Binary
**Status**: ✅ Complete (v0.2.19)

The extension couldn't find `vjfmt` when it wasn't in PATH. Now auto-searches workspace build output directories.

**Fixed in**:
- [x] `vscode-vj/src/extension.ts` — `formatVJDocument()` checks `$VJ_ARTIFACT_ROOT/bin/vjfmt`, `build/vjfmt`, `bin/vjfmt` in workspace folders before falling back to PATH

---

**Last Updated**: 2026-03-01
