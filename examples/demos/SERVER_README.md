# VJ Language HTTP Server Demo

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This directory contains HTTP server examples for the VJ language using the `std.net` library.

## Files

- `server_demo_v2.vj` - Full-featured HTTP server demo with detailed logging
- `server_test.vj` - Minimal server test for debugging
- `server_demo.vj` - Original implementation with JSON parsing
- `server_demo_simple.vj` - Simplified version

## Quick Start

```bash
# Run the server demo
$VJ_ARTIFACT_ROOT/bin/vj run examples/demos/moduleDemo.vj
```

The server will listen on **port 6002** and respond to HTTP requests with:
```json
{"message":"helloworld","status":"ok","timestamp":"2026-02-28"}
```

## Usage

Once the server is running, you can test it with:

```bash
# Using curl
curl http://localhost:6002

# Using a web browser
open http://localhost:6002
```

##Features

✅ HTTP server on customizable port (default: 6002)  
✅ JSON response with "helloworld" message  
✅ Event-driven architecture using `std.net` library  
✅ Request counting and detailed logging  
✅ CORS support with Access-Control headers  

## API Usage

The server uses the following `std.net` library functions:

```vj
// Start server
let server = net.listen("http://0.0.0.0:6002")

// Poll for events
let event = net.serverPoll(server, 100)

// Send response
net.serverReply(server, conn_id, status, headers, body)
```

## Troubleshooting

### "Operands must be numbers or strings" Error

**Fixed!** This error occurred when comparing `null` with a number. The code now checks for null properly:

```vj
let server = net.listen("http://0.0.0.0:6002")
let server_str = str(server)
if server_str == "null" || server_str == "-1" {
    // Handle failure
}
```

### Server returns `null` or fails to start

The `net.listen()` function returns `null` if:

1. **Network capabilities are disabled in sandbox**  
   The VJ runtime uses a sandbox that may restrict network operations by default.

2. **Port is already in use**  
   Try a different port:
   ```vj
   let server = net.listen("http://0.0.0.0:8080")  // Try 8080
   ```

3. **Mongoose library not initialized**  
   The underlying mongoose HTTP server may require additional setup.

### Common ports to try

- `6002` - Default in these examples
- `8080` - Common alternative HTTP port
- `3000` - Node.js convention
- `4000` - Alternative development port

## Technical Implementation

### Grammar Reference

The code follows the VJ Language Grammar Specification (v1.2):

- Import syntax: `import net from "std.net"` or selective `import { listen } from "std.net"`
- Module aliasing uses the same default-import form: `import net from "std.net"`
- Mutable variables: `let mut count = 0` (required for loop counters)
- While loops: Must modify variables used in conditions to satisfy semantic analyzer
- String operations: Use `std.string` functions (`len`, `substring`, `index_of`, `concat`)

### Known Issues

1. **Semantic Analyzer Loop Restrictions**  
   All variables used in `while` loop conditions must be declared with `mut` and must be modified within the loop. This sometimes requires adding extra control variables like `keep_going` flags.

2. **JSON Parsing Limitations**  
   The `json.get()` function cannot be used because `get` is a reserved keyword in VJ. Use string operations for manual parsing or wait for language updates.

3. **Division Type Coercion**  
   Division always returns `float` in VJ, and implicit float-to-int coercion isn't fully implemented. Store division results in intermediate variables when needed.

## Dependencies

- **std.io** - For `println()` output
- **std.net** - For HTTP server functions  
- **std.string** - For string manipulation

## Future Enhancements

- [ ] Parse connection ID from JSON events properly
- [ ] Add routing for different URI paths  
- [ ] Support POST request body parsing
- [ ] WebSocket support using `net.wsSend()`
- [ ] Static file serving is not part of the current `std.net` contract
- [ ] Multi-client connection handling
- [ ] Request logging to file

## Contributing

When modifying the server code, ensure:

1. All loop variables are declared with `mut`
2. Loop conditions use variables that are modified in the loop body
3. String operations use `std.string` functions (no direct string indexing)
4. JSON responses are properly formatted
5. Error handling for null returns

## License

Part of the VJ Language project.
