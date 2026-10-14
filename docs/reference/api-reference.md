# VJ Language API Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Complete API documentation for the VJ Language standard library

## Table of Contents

1. [Built-in Functions](#built-in-functions)
2. [Global I/O Functions](#global-built-in-io-functions)
3. [Core Types](#core-types)
4. [std.math](#stdmath)
5. [std.string](#stdstring)
6. [std.array](api-reference.md) (retained section unavailable: `stdarray`)
7. [std.fs](#stdfs)
8. [std.time](#stdtime)
9. [std.json](#stdjson)
10. [std.http](#stdhttp)
11. [std.regex](#stdregex)
12. [std.crypto](#stdcrypto)
13. [std.collections](#stdcollections)
14. [std.reflect](#stdreflect)
15. [Test execution](api-reference.md) (retained section unavailable: `test-execution`)

---

## Built-in Functions

These functions are available globally without any imports.

### print

```vj
func print(values: any...) -> void
```

Prints values to standard output without a trailing newline.

**Parameters:**
- `values` - Any number of values to print

**Example:**
```vj
print("Hello")
print(" ")
print("World")  // Output: Hello World
```

---

### println

```vj
func println(values: any...) -> void
```

Prints values to standard output with a trailing newline.

**Parameters:**
- `values` - Any number of values to print

**Example:**
```vj
println("Hello, World!")
println(42, "items")  // Output: 42 items
```

---

### Reserved Grammar Keywords

`typeof`, `instanceof`, `new`, and `delete` are reserved expression keywords,
not callable built-in functions. The current parser accepts them only to emit
stable diagnostics, and they are not part of the executable standard-library or
global API surface.

The stable diagnostics are:

- `typeof`, `new`, and `delete`: `typeof, new, and delete expressions are reserved but not implemented`
- `instanceof`: `instanceof expressions are reserved but not implemented`

---

## std.reflect

`std.reflect` provides read-only runtime introspection over metadata retained by
the compiled artifact. Type IDs and function IDs are runtime handles; names are
diagnostic or lookup inputs and must not be used as persistent identity.

The current surface includes:

```vj
func typeOf(value: any) -> int
func typeName(value: any) -> string
func typeDocumentation(typeId: int) -> string
func typeSourceStartOffset(typeId: int) -> int
func typeSourceEndOffset(typeId: int) -> int
func kindOf(value: any) -> string
func typeByName(name: string) -> int
func fieldCount(typeId: int) -> int
func fieldName(typeId: int, index: int) -> string
func fieldDocumentation(typeId: int, index: int) -> string
func fieldDefaultKind(typeId: int, index: int) -> int
func fieldDefaultSourceLine(typeId: int, index: int) -> int
func fieldDefaultSourceColumn(typeId: int, index: int) -> int
func fieldDefaultSourceOffset(typeId: int, index: int) -> int
func methodDocumentation(typeId: int, index: int) -> string
func fieldTypeId(typeId: int, index: int) -> int
func argumentCount(typeId: int) -> int
func argumentTypeId(typeId: int, index: int) -> int
func typeReachableCount(typeId: int) -> int
func typeReachableIdAt(typeId: int, index: int) -> int
func functionByName(name: string) -> int
func functionDocumentation(functionId: int) -> string
func functionSourceStartOffset(functionId: int) -> int
func functionSourceEndOffset(functionId: int) -> int
func functionParameterCount(functionId: int) -> int
func functionParameterDefaultKind(functionId: int, index: int) -> int
func functionParameterDefaultSourceLine(functionId: int, index: int) -> int
func functionParameterDefaultSourceColumn(functionId: int, index: int) -> int
func functionParameterDefaultSourceOffset(functionId: int, index: int) -> int
func moduleDocumentation(moduleId: int) -> string
func moduleSourceLength(moduleId: int) -> int
func moduleSourceIdentity(moduleId: int) -> int
func moduleSourceSlice(moduleId: int, start: int, end: int) -> string
func frameCount() -> int
func frameFunctionId(depth: int) -> int
func frameName(depth: int) -> string
func frameSourceFile(depth: int) -> string
func functionCallCount(functionId: int) -> int
func functionTotalTimeNs(functionId: int) -> int
func fieldGet(typeId: int, index: int, receiver: any) -> any
func authorizedFieldGet(typeId: int, index: int, receiver: any) -> any
```

Applied generic arguments are returned in declaration order. A missing or
profile-erased descriptor is reported as unavailable; the runtime never infers
generic arguments from a formatted type name.

`functionParameterDefaultKind` reports `0` for no default, `1` through `5` for
`null`, `bool`, `int`, `float`, and `string` safe literals, and `6` when a
default expression exists but is not retained as a safe literal. Reflection
does not evaluate arbitrary default expressions or execute source text.

`typeDocumentation` and `functionDocumentation` return the normalized leading
`///` or `/**` declaration comment retained by a `full` metadata artifact. They
return an empty string when the descriptor has no retained documentation or
when the artifact profile is `minimal` or `standard`; reflection never reads
source files at runtime.

`fieldDocumentation` follows the same full-profile rule for a field's leading
`///` or `/**` comment. `moduleDocumentation` returns the leading file
documentation written with `//!` or the bang block form. Field, method, and
module documentation is not retained in `minimal` or `standard` artifacts.

The `fieldDefault*` queries follow the same full-profile boundary. Their kind
encoding is `0` through `6` for `none`, `null`, `bool`, `int`, `float`,
`string`, and `unsupported`; the three source-position queries return zero
when no full-profile field default is retained. Reflection never evaluates a
default expression or exposes executable AST.

The three `functionParameterDefaultSource*` queries return the retained source
location of a parameter default expression in a `full` artifact. They return
zero for required parameters, profiles without full metadata, and invalid
parameter indexes. The location is diagnostic metadata; it is not permission
to read or evaluate source text.

`typeSourceStartOffset`, `typeSourceEndOffset`,
`functionSourceStartOffset`, and `functionSourceEndOffset` return a half-open
byte range `[start, end)` only for declarations retained in a `full` artifact.
They return zero in `minimal` and `standard` artifacts. A span identifies a
location in the artifact's recorded source file; it does not grant source-file
access or source evaluation.

`typeInfo(value)` returns a read-only `std.reflect.TypeInfo` summary containing
the stable type ID, diagnostic name and kind, owning module ID, and indexed
field, method, parameter, variant, and applied-generic counts, plus canonical
element/key/value and parent edges. The existing ID-returning APIs stay
available for hot-path identity; `TypeInfo.id` is the same canonical ID.
`typeInfoById(typeId)` reconstructs the same summary from a public canonical ID,
so discovery by `typeByName` and discovery from a runtime value share one
descriptor path. Invalid or inaccessible IDs return an empty/unknown summary.
`typeInfoByName(name)` is the convenience form for name-based discovery and
returns that same summary directly; `typeByName` remains the ID-oriented API.
`typeElementId`, `typeKeyId`, `typeValueId`, and `typeParentId` expose the
read-only graph edges for derived descriptors. Array and pointer element edges
are currently populated, including key/value slots for compiler-owned generic
`Map<K, V>` descriptors. Interface parent edges are available through the
parent-count and parent-ID queries.
`typeReachableCount` and `typeReachableIdAt` provide a deterministic, read-only
walk over the public type graph. The root is returned at index zero; field,
derived-type, parent, generic-argument, and enum-payload edges are visited in
declaration order. IDs are de-duplicated, so recursive types terminate safely.

`frameCount`, `frameFunctionId`, `frameName`, and `frameSourceFile` expose a
read-only snapshot of the active VJ call stack when the current artifact has
the `full` metadata profile. Depth zero is the executing function. VM and
native builds maintain the snapshot at function entry and return boundaries;
out-of-range depths, private/unregistered function IDs, and non-full artifacts
return `0` or an empty string. `frameLocalCount`, `frameLocalName`, and
`frameLocalValue` expose full-profile local descriptors; VM values are read
from validated slots, while native scalar local values come from generated
read-only local-store snapshots; aggregate and opaque values remain
unavailable. `frameCaptureCount`,
`frameCaptureName`, and `frameCaptureValue` expose logical closure captures;
native scalar capture values are read-only entry snapshots. Reflection never
exposes native machine addresses or mutable frame handles.

The debugger/profiler C API `vj_introspection_function_profile` and the
`std.reflect` counter queries expose canonical function call counts and
inclusive elapsed nanoseconds only for a `full` metadata descriptor. VM
call-stack frames and native generated entry frames update the same registry
counters, including logical tail-call frame replacement. Minimal and standard
profiles return zero; the counters never evaluate source or expose addresses.

Debugger metadata frames additionally carry the canonical `function_id` and
`artifact_identity` alongside their display name and source location. A zero
identity is intentional for synthetic frames or artifacts without a matching
retained descriptor; consumers must not reconstruct identity from display
strings.

Ordinary `std.reflect` never resolves private source declarations. Embedders
and debugger integrations that already possess definition-module authority may
use `vj_introspection_type_id_by_name_authorized` and the corresponding
authorized descriptor/field queries with the exact defining module name. A
different module name returns no descriptor; VJ code cannot forge this
authority token. `authorizedFieldGet` is the read-only VJ-facing operation for
the same current defining-module authority; ordinary `fieldGet` continues to
reject private fields.

`moduleSourceLength`, `moduleSourceIdentity`, and `moduleSourceSlice` are
available only for a `full` artifact that embeds a bounded source snapshot.
The slice uses byte offsets in the half-open range `[start, end)` and returns
an empty string for invalid or out-of-bounds ranges. It reads only embedded
artifact bytes; runtime reflection never opens the recorded module path.

Metadata is profile-dependent. `minimal` artifacts intentionally omit the
declaration graph, `standard` retains public declaration metadata, and `full`
also retains source/debug data when available. Code must handle explicit
missing-metadata errors rather than assuming that every artifact is reflective.

Tools can consume the compiler-owned graph without parsing the binary format:
`vj inspect-metadata --json <artifact.vjbc|metadata.bin>` emits the validated
manifest with canonical type/function IDs, export provenance, and full-profile
source spans. The VS Code server uses this through `vj.metadata.path` together
with `vj.compiler.path`.

### len

```vj
func len(value: string | array) -> int
```

Returns the length of a string or array.

**Parameters:**
- `value` - A string or array

**Returns:** Length as an integer

**Example:**
```vj
println(len("hello"))      // 5
println(len([1, 2, 3]))    // 3
```

---

### str

```vj
func str(value: any) -> string
```

Converts any value to its string representation.

**Parameters:**
- `value` - Any value

**Returns:** String representation

**Example:**
```vj
let s = str(42)         // "42"
let f = str(3.14)       // "3.14"
let b = str(true)       // "true"
```

---

### Numeric conversions

There is no callable `int(value)` or `float(value)` conversion API in the current
language surface. `int` and `float` are type names; conversion calls are rejected
until an explicit conversion contract and implementation are added.

---

### assert

```vj
func assert(condition: bool, message: string = "") -> void
```

Asserts that a condition is true. Panics if false.

**Parameters:**
- `condition` - Boolean condition to check
- `message` - Optional error message

**Example:**
```vj
assert(x > 0, "x must be positive")
assert(list.length > 0)
```

---

### panic

```vj
func panic(message: string) -> never
```

Terminates the program with an error message.

**Parameters:**
- `message` - Error message to display

**Example:**
```vj
if critical_error {
    panic("Fatal error occurred")
}
```

---

## Core Types

### int

64-bit signed integer.

**Range:** -9,223,372,036,854,775,808 to 9,223,372,036,854,775,807

**Methods:**

| Method | Description |
|--------|-------------|
| `abs()` | Returns absolute value |
| `toString()` | Converts to string |
| `toBinary()` | Returns binary string representation |
| `toHex()` | Returns hexadecimal string representation |

---

### float

64-bit floating-point number (IEEE 754 double precision).

**Methods:**

| Method | Description |
|--------|-------------|
| `floor()` | Returns largest integer ≤ value |
| `ceil()` | Returns smallest integer ≥ value |
| `round()` | Returns nearest integer |
| `abs()` | Returns absolute value |
| `toString()` | Converts to string |
| `toFixed(digits)` | Formats with fixed decimal places |

---

### string

UTF-8 encoded immutable string.

**Properties:**

| Property | Type | Description |
|----------|------|-------------|
| `length` | int | Number of characters |

**Methods:**

| Method | Returns | Description |
|--------|---------|-------------|
| `charAt(index)` | string | Character at index |
| `charCodeAt(index)` | int | Unicode code point at index |
| `concat(str)` | string | Concatenates strings |
| `contains(substr)` | bool | Checks if contains substring |
| `startsWith(prefix)` | bool | Checks if starts with prefix |
| `endsWith(suffix)` | bool | Checks if ends with suffix |
| `indexOf(substr)` | int | First index of substring (-1 if not found) |
| `lastIndexOf(substr)` | int | Last index of substring |
| `split(delimiter)` | [string] | Splits into array |
| `slice(start, end?)` | string | Extracts a section |
| `substring(start, end?)` | string | Returns substring |
| `toLowerCase()` | string | Converts to lowercase |
| `toUpperCase()` | string | Converts to uppercase |
| `trim()` | string | Removes whitespace from both ends |
| `trimStart()` | string | Removes leading whitespace |
| `trimEnd()` | string | Removes trailing whitespace |
| `replace(old, new)` | string | Replaces first occurrence |
| `replaceAll(old, new)` | string | Replaces all occurrences |
| `repeat(count)` | string | Repeats string n times |
| `padStart(len, char)` | string | Pads start to length |
| `padEnd(len, char)` | string | Pads end to length |

**Example:**
```vj
let s = "Hello, World!"
println(s.length)                    // 13
println(s.toLowerCase())             // "hello, world!"
println(s.split(", "))               // ["Hello", "World!"]
println("  hello  ".trim())          // "hello"
println(s.contains("World"))         // true
println(s.replace("World", "VJ"))    // "Hello, VJ!"
```

---

### bool

Boolean value: `true` or `false`.

**Methods:**

| Method | Description |
|--------|-------------|
| `toString()` | Returns `"true"` or `"false"` |

---

### Arrays

VJ supports inferred and explicitly typed arrays. The current executable API is
function-based; arrays do not have JavaScript-style instance properties or methods.

**Core syntax:**

| Operation | Returns | Description |
|-----------|---------|-------------|
| `len(array)` | int | Number of elements |
| `array[index]` | element | Reads an element |
| `array[index] = value` | value | Writes a compatible element on a mutable binding |

**`std.array` functions:**

| Function | Returns | Description |
|----------|---------|-------------|
| `newArray()` | `[any]` | Creates an empty dynamic array |
| `len<T>(array: [T])` | `int` | Returns the number of elements |
| `reserve<T>(array: [T], capacity: int)` | `[T]` | Ensures capacity without changing length |
| `push<T>(array: [T], value: T)` | `[T]` | Appends a compatible value |
| `pop<T>(array: [T])` | `T?` | Removes the final value, or returns `null` when empty |
| `getAt<T>(array: [T], index: int)` | `T` | Reads by index and throws on an out-of-bounds index |
| `at<T>(array: [T], index: int)` | `T` | Reads through the generic runtime accessor and throws out of bounds |
| `set<T>(array: [T], index: int, value: T)` | `[T]` | Replaces a compatible value |
| `contains<T>(array: [T], value: T)` | `bool` | Tests equality membership |
| `reverse<T>(array: [T])` | `[T]` | Reverses element order |
| `sort<T>(array: [T])` | `[T]` | Sorts using the runtime order |

**Example:**
```vj
import arrays from "std.array";

let nums = arrays.push([1, 2, 3], 4)
let first = arrays.getAt(nums, 0)
assert(len(nums) == 4, "push appends one element")
assert(first == 1, "getAt preserves the element type")
```

`map`, `filter`, `reduce`, `find`, `every`, `some`, `flat`, and `flatMap` are
future collection APIs. They are not part of the current executable language contract.

---

## std.math

Mathematical functions and constants.

### Constants

| Constant | Value | Description |
|----------|-------|-------------|
| `PI` | 3.14159265358979323846 | Pi (π) |
| `E` | 2.71828182845904523536 | Euler's number (e) |
| `TAU` | 6.28318530717958647692 | Tau (2π) |
| `INFINITY` | ∞ | Positive infinity |
| `NEG_INFINITY` | -∞ | Negative infinity |
| `NAN` | NaN | Not a Number |

### Functions

#### abs

```vj
func abs(x: int | float) -> int | float
```

Returns the absolute value.

```vj
abs(-5)     // 5
abs(-3.14)  // 3.14
```

---

#### min / max

```vj
func min(values: number...) -> number
func max(values: number...) -> number
```

Returns minimum/maximum of values.

```vj
min(1, 2, 3)      // 1
max(1, 2, 3)      // 3
min([5, 2, 8]...) // 2
```

---

#### floor / ceil / round

```vj
func floor(x: float) -> int
func ceil(x: float) -> int
func round(x: float) -> int
```

Rounding functions.

```vj
floor(3.7)  // 3
ceil(3.2)   // 4
round(3.5)  // 4
round(3.4)  // 3
```

---

#### pow / sqrt / cbrt

```vj
func pow(base: float, exponent: float) -> float
func sqrt(x: float) -> float
func cbrt(x: float) -> float
```

Power and root functions.

```vj
pow(2, 10)  // 1024
sqrt(16)    // 4
cbrt(27)    // 3
```

---

#### exp / log / log10 / log2

```vj
func exp(x: float) -> float
func log(x: float) -> float
func log10(x: float) -> float
func log2(x: float) -> float
```

Exponential and logarithmic functions.

```vj
exp(1)      // 2.718... (e)
log(E)      // 1
log10(100)  // 2
log2(8)     // 3
```

---

#### Trigonometric Functions

```vj
func sin(x: float) -> float
func cos(x: float) -> float
func tan(x: float) -> float
func asin(x: float) -> float
func acos(x: float) -> float
func atan(x: float) -> float
func atan2(y: float, x: float) -> float
func sinh(x: float) -> float
func cosh(x: float) -> float
func tanh(x: float) -> float
```

All angles are in radians.

```vj
sin(PI / 2)     // 1
cos(0)          // 1
tan(PI / 4)     // 1
atan2(1, 1)     // PI / 4
```

---

#### random

```vj
func random() -> float
func randomInt(min: int, max: int) -> int
func randomChoice<T>(arr: [T]) -> T
func shuffle<T>(arr: [T]) -> [T]
```

Random number generation.

```vj
random()              // 0.0 to 1.0
randomInt(1, 100)     // 1 to 100 (inclusive)
randomChoice([1,2,3]) // Random element
shuffle([1,2,3,4,5])  // Shuffled array
```

---

#### clamp

```vj
func clamp(x: number, min: number, max: number) -> number
```

Constrains a value to a range.

```vj
clamp(15, 0, 10)   // 10
clamp(-5, 0, 10)   // 0
clamp(5, 0, 10)    // 5
```

---

#### lerp

```vj
func lerp(a: float, b: float, t: float) -> float
```

Linear interpolation between two values.

```vj
lerp(0, 100, 0.5)  // 50
lerp(0, 100, 0.25) // 25
```

---

## std.string

Extended string utilities.

### Functions

#### format

```vj
func format(template: string, args: any...) -> string
```

Formats a string with placeholders.

```vj
format("Hello, {}!", "World")           // "Hello, World!"
format("{} + {} = {}", 2, 3, 5)         // "2 + 3 = 5"
format("{name} is {age}", name: "Alice", age: 25)  // Named args
```

---

#### repeat

```vj
func repeat(s: string, count: int) -> string
```

Repeats a string.

```vj
repeat("ab", 3)  // "ababab"
repeat("-", 10)  // "----------"
```

---

#### reverse

```vj
func reverse(s: string) -> string
```

Reverses a string.

```vj
reverse("hello")  // "olleh"
```

---

#### capitalize

```vj
func capitalize(s: string) -> string
func capitalizeWords(s: string) -> string
```

Capitalizes strings.

```vj
capitalize("hello")           // "Hello"
capitalizeWords("hello world") // "Hello World"
```

---

## Global Built-in I/O Functions

Input/output operations are available as **global built-in functions** (no import required).

### stdin

```vj
func readln() -> string  // Read line from stdin, strips newline
```

**Example:**
```vj
println("Enter your name: ")
let name = readln()
println("Hello, " + name + "!")
```

---

### stdout / stderr

```vj
func print(values: any...) -> void      // Print to stdout
func println(values: any...) -> void    // Print to stdout with newline
func eprint(values: any...) -> void     // Print to stderr
func eprintln(values: any...) -> void   // Print to stderr with newline
func flush() -> void                    // Flush stdout buffer
func clear() -> void                    // Clear screen (ANSI escape codes)
```

**Example:**
```vj
println("Normal output")
eprint("Error: ")
eprintln("something went wrong")
flush()
```

**Note:** These functions are built into the language runtime and do not require any module import.

---

## std.fs

File system operations.

The maintained VJ surface is provided by `stdlib/std/fs.vj` and uses
camelCase names. The foundational operations include `read`, `write`,
`append`, `listDir`, `mkdirAll`, `permissions`, `setPermissions`,
`tempFile`, `tempDir`, and `tempPath`. The corresponding `*Checked` wrappers
throw an `IOError` with an owned filesystem error payload instead of returning
the compatibility sentinel on failure.

### File Operations

```vj
func readFile(path: string) -> string
func readFileBytes(path: string) -> [byte]
func writeFile(path: string, content: string) -> void
func writeFileBytes(path: string, data: [byte]) -> void
func appendFile(path: string, content: string) -> void
func deleteFile(path: string) -> void
func copyFile(src: string, dest: string) -> void
func moveFile(src: string, dest: string) -> void
```

**Example:**
```vj
import { readFile, writeFile } from "std.fs"

let content = readFile("data.txt")
writeFile("output.txt", content.toUpperCase())
```

---

### Directory Operations

```vj
func createDir(path: string) -> void
func createDirAll(path: string) -> void
func deleteDir(path: string) -> void
func deleteDirAll(path: string) -> void
func readDir(path: string) -> [DirEntry]
func walkDir(path: string) -> [DirEntry]
```

---

### Path Utilities

```vj
func exists(path: string) -> bool
func isFile(path: string) -> bool
func isDir(path: string) -> bool
func absolute(path: string) -> string
func join(parts: string...) -> string
func dirname(path: string) -> string
func basename(path: string) -> string
func extension(path: string) -> string
```

**Example:**
```vj
import { exists, join, basename } from "std.fs"

if exists("/path/to/file.txt") {
    let name = basename("/path/to/file.txt")  // "file.txt"
    let dir = dirname("/path/to/file.txt")    // "/path/to"
}

let path = join("home", "user", "docs")       // "home/user/docs"
```

---

### FileInfo

```vj
struct FileInfo {
    name: string
    path: string
    size: int
    isDirectory: bool
    isFile: bool
    modifiedAt: DateTime
    createdAt: DateTime
}

func stat(path: string) -> FileInfo
```

---

## std.time

Date and time utilities.

### DateTime

```vj
struct DateTime {
    year: int
    month: int
    day: int
    hour: int
    minute: int
    second: int
    millisecond: int
    timezone: string
}
```

### Functions

```vj
func now() -> DateTime
func today() -> DateTime
func utcNow() -> DateTime
func parse(s: string, format: string = "") -> DateTime
func timestamp() -> int  // Unix timestamp in seconds
func timestampMs() -> int  // Unix timestamp in milliseconds
```

**Example:**
```vj
import { now, timestamp } from "std.time"

let current = now()
println("Year: ${current.year}")
println("Month: ${current.month}")
println("Timestamp: ${timestamp()}")
```

---

### DateTime Methods

| Method | Returns | Description |
|--------|---------|-------------|
| `format(pattern)` | string | Formats date/time |
| `add(duration)` | DateTime | Adds duration |
| `subtract(duration)` | DateTime | Subtracts duration |
| `diff(other)` | Duration | Difference between dates |
| `isBefore(other)` | bool | Comparison |
| `isAfter(other)` | bool | Comparison |
| `toTimestamp()` | int | Unix timestamp |
| `toISOString()` | string | ISO 8601 format |

---

### Duration

```vj
struct Duration {
    days: int
    hours: int
    minutes: int
    seconds: int
    milliseconds: int
}

func days(n: int) -> Duration
func hours(n: int) -> Duration
func minutes(n: int) -> Duration
func seconds(n: int) -> Duration
func milliseconds(n: int) -> Duration
```

---

### sleep

```vj
func sleep(duration: Duration | int) -> void
```

Pauses execution.

```vj
import { sleep, seconds } from "std.time"

sleep(seconds(2))  // Sleep for 2 seconds
sleep(1000)        // Sleep for 1000 milliseconds
```

---

## std.json

JSON parsing and serialization.

### Functions

```vj,pseudocode
func parse<T>(json: string) -> T
func stringify(value: any, indent: int = 0) -> string
```

**Example:**
```vj,pseudocode
import { parse, stringify } from "std.json"

// Parsing
let data = parse<{ name: string, age: int }>('{"name": "Alice", "age": 25}')
println(data.name)  // "Alice"

// Stringifying
let json = stringify({ x: 1, y: 2 })           // '{"x":1,"y":2}'
let pretty = stringify({ x: 1, y: 2 }, 2)      // Pretty-printed
```

---

## std.http

HTTP client and server.

### HTTP Client

```vj,pseudocode
struct Response {
    status: int
    statusText: string
    headers: Map<string, string>
    body: string
}

struct RequestOptions {
    method: string
    headers: Map<string, string>
    body: string?
    timeout: int
}

func get(url: string, options: RequestOptions? = null) -> Response
func post(url: string, body: any, options: RequestOptions? = null) -> Response
func put(url: string, body: any, options: RequestOptions? = null) -> Response
func delete(url: string, options: RequestOptions? = null) -> Response
func fetch(url: string, options: RequestOptions) -> Response
```

**Example:**
```vj
import { get, post } from "std.http"

// GET request
let response = await get("https://api.example.com/users")
println(response.status)
println(response.body)

// POST request
let result = await post("https://api.example.com/users", {
    name: "Alice",
    email: "alice@example.com"
})
```

---

### HTTP Server

```vj,pseudocode
struct Server {
    func new(port: int = 8080) -> Server
    func use(middleware: Middleware) -> void
    func get(path: string, handler: Handler) -> void
    func post(path: string, handler: Handler) -> void
    func put(path: string, handler: Handler) -> void
    func delete(path: string, handler: Handler) -> void
    func listen(port: int) -> void
    func close() -> void
}

type Handler = (Request, Response) -> void
type Middleware = (Request, Response, () -> void) -> void

struct Request {
    method: string
    path: string
    params: Map<string, string>
    query: Map<string, string>
    headers: Map<string, string>
    body: string
}

struct Response {
    func status(code: int) -> Response
    func header(name: string, value: string) -> Response
    func send(body: string) -> void
    func json(data: any) -> void
    func html(content: string) -> void
    func redirect(url: string) -> void
}
```

**Example:**
```vj
import { Server } from "std.http"

let server = Server.new()

server.get("/", (req, res) => {
    res.html("<h1>Hello, World!</h1>")
})

server.get("/api/users/:id", (req, res) => {
    let id = req.params["id"]
    res.json({ id: id, name: "User " + id })
})

server.listen(8080)
```

---

## std.regex

Regular expressions.

### Regex

```vj
struct Regex {
    func new(pattern: string, flags: string = "") -> Regex
    func test(s: string) -> bool
    func match(s: string) -> Match?
    func matchAll(s: string) -> [Match]
    func replace(s: string, replacement: string) -> string
    func split(s: string) -> [string]
}

struct Match {
    value: string
    index: int
    groups: [string]
}
```

**Example:**
```vj
import { Regex } from "std.regex"

let emailRegex = Regex.new(r"[a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,}")

if emailRegex.test("user@example.com") {
    println("Valid email")
}

let match = emailRegex.match("Contact: user@example.com")
println(match.value)  // "user@example.com"
println(match.index)  // 9

let text = "abc 123 def 456"
let numbers = Regex.new(r"\d+").matchAll(text)
// [Match{value: "123"}, Match{value: "456"}]
```

---

## std.crypto

Cryptographic functions.

### Hashing

```vj
func md5(data: string | [byte]) -> string
func sha1(data: string | [byte]) -> string
func sha256(data: string | [byte]) -> string
func sha512(data: string | [byte]) -> string
func hmac(algorithm: string, key: string, data: string) -> string
```

**Example:**
```vj
import { sha256, hmac } from "std.crypto"

let hash = sha256("password")
println(hash)  // Hex string

let signature = hmac("sha256", "secret-key", "message")
```

---

### Encryption

```vj
func encrypt(data: string, key: string, algorithm: string = "aes-256-gcm") -> [byte]
func decrypt(data: [byte], key: string, algorithm: string = "aes-256-gcm") -> string
```

---

### Random

```vj
func randomBytes(length: int) -> [byte]
func randomHex(length: int) -> string
func uuid() -> string
```

**Example:**
```vj
import { randomBytes, uuid } from "std.crypto"

let bytes = randomBytes(32)
let id = uuid()  // "550e8400-e29b-41d4-a716-446655440000"
```

---

## std.collections

Advanced data structures.

The current executable collection contract is handle-based and string-only;
generic `Map<K, V>`, `Set<T>`, `Queue<T>`, and `Stack<T>` values are planned
and are not active VJ types. Use the following functions from
`std.collections` instead:

| Function family | Contract |
|---|---|
| `mapNew`, `mapSet`, `mapGet`, `mapHas`, `mapRemove`, `mapSize`, `mapKeys`, `mapValues`, `mapClear`, `mapFree` | String-key/string-value map handles |
| `setNew`, `setAdd`, `setHas`, `setRemove`, `setSize`, `setValues`, `setClear`, `setFree` | String-value set handles |
| `vecNew`, `vecPush`, `vecPop`, `vecGet`, `vecSet`, `vecSize`, `vecRemove`, `vecClear`, `vecContains`, `vecCapacity`, `vecFree` | String-value vector handles |

Complex values should use `std.json` native object/array handles. Generic map/set
types and queue/stack APIs require a separate language/runtime contract before
they can be documented as executable syntax.

---


## Error Reference

### Built-in Error Types

| Error Type | Description |
|------------|-------------|
| `Error` | Base error type |
| `TypeError` | Type mismatch |
| `ValueError` | Invalid value |
| `RangeError` | Value out of range |
| `IndexError` | Array index out of bounds |
| `KeyError` | Map key not found |
| `IOError` | Input/output error |
| `NetworkError` | Network operation failed |
| `ParseError` | Parsing failed |
| `AssertionError` | Assertion failed |

---

## See Also

- [Language Reference](language-reference.md) - Complete syntax guide
- [Tutorials](../guides/TUTORIALS.md) - Step-by-step learning
- [Examples](../../examples) - Code examples
- [Performance Guide](../performance/performance-guide.md) - Optimization tips

---

*Last updated: January 2026*
*VJ Language Version: 1.0.0*
