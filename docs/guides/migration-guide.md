# VJ Language Migration Guides

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Guides for migrating to VJ Language from other languages

## Table of Contents

1. [Migrating from JavaScript/TypeScript](#migrating-from-javascripttypescript)
2. [Migrating from Python](#migrating-from-python)
3. [Migrating from C/C++](#migrating-from-cc)
4. [Migrating from Go](#migrating-from-go)
5. [Migrating from Rust](#migrating-from-rust)
6. [Version Migration](#version-migration)

---

## Migrating from JavaScript/TypeScript

VJ Language shares many syntactic similarities with JavaScript and TypeScript, making the transition smooth for JS/TS developers.

### Syntax Comparison

#### Variables

```javascript
// JavaScript
let x = 42;
const PI = 3.14;
var oldStyle = "deprecated";

// Mutable
let counter = 0;
counter++;
```

```vj
// VJ
let x = 42
const PI = 3.14
// No 'var' - use 'let' or 'mut'

// Mutable
mut counter = 0
counter++
```

**Key Differences:**
- Semicolons are optional in VJ
- Use `mut` instead of `let` for mutable variables
- No `var` keyword - VJ has proper block scoping

---

#### Functions

```javascript
// JavaScript
function add(a, b) {
    return a + b;
}

const multiply = (a, b) => a * b;

// With types (TypeScript)
function greet(name: string): string {
    return `Hello, ${name}!`;
}
```

```vj
// VJ
func add(a: int, b: int) -> int {
    return a + b
}

let multiply = (a: int, b: int) => a * b

func greet(name: string) -> string {
    return "Hello, ${name}!"
}
```

**Key Differences:**
- Use `func` keyword instead of `function`
- Return type uses `->` arrow syntax
- Type annotations are required (or inferred)

---

#### Classes vs Structs

```javascript
// JavaScript
class Point {
    constructor(x, y) {
        this.x = x;
        this.y = y;
    }
    
    distance(other) {
        const dx = other.x - this.x;
        const dy = other.y - this.y;
        return Math.sqrt(dx * dx + dy * dy);
    }
}
```

```vj
// VJ
struct Point {
    x: float
    y: float
    
    func distance(this, other: Point) -> float {
        let dx = other.x - this.x
        let dy = other.y - this.y
        return sqrt(dx * dx + dy * dy)
    }
}

// Creating instances
let p = Point { x: 1.0, y: 2.0 }
```

**Key Differences:**
- VJ uses `struct` instead of `class`
- No constructor - use struct literal syntax
- Methods explicitly take `this` as first parameter

---

#### Arrays

```javascript
// JavaScript
const arr = [1, 2, 3, 4, 5];
arr.push(6);
const doubled = arr.map(x => x * 2);
const sum = arr.reduce((a, b) => a + b, 0);
```

```vj
// VJ
import array from "std/array"
let arr = [1, 2, 3, 4, 5]
let extended = array.push(arr, 6)
mut doubled: [int] = []
mut sum = 0
mut i = 0
while i < len(extended) {
    let value = extended[i]
    doubled = array.push(doubled, value * 2)
    sum = sum + value
    i = i + 1
}
```

**Key Differences:**
- Array operations use `std.array` functions and indexing rather than
  JavaScript-style instance methods.
- Type inference is similar for the supported subset.

---

#### Async/Await

```javascript
// JavaScript
async function fetchData(url) {
    const response = await fetch(url);
    return response.json();
}
```

```vj
// VJ
async func fetchData(url: string) -> any {
    let response = await fetch(url)
    return response.json()
}
```

**Key Differences:**
- Very similar syntax
- VJ requires type annotations

---

### Common Migration Patterns

| JavaScript | VJ | Notes |
|------------|-----|-------|
| `let x = 1;` | `let x = 1` | Optional semicolons |
| `const x = 1;` | `let x = 1` or `const X = 1` | `let` is immutable by default |
| `var x = 1;` | `mut x = 1` | Use `mut` for mutable |
| `function f() {}` | `func f() {}` | Different keyword |
| `class C {}` | `struct C {}` | Structs instead of classes |
| `null` | `null` | Same |
| `undefined` | `null` | VJ uses `null` for both |
| `===` | `==` | VJ has no loose equality |
| `typeof x` | No executable equivalent | `typeof` is reserved and rejected; it is not a function call |

---

## Migrating from Python

VJ Language offers Python-like simplicity with static typing and better performance.

### Syntax Comparison

#### Variables

```python
# Python
x = 42
name = "Alice"
pi = 3.14

# Type hints (Python 3.5+)
age: int = 25
```

```vj
// VJ
let x = 42
let name = "Alice"
let pi = 3.14

// Type annotations
let age: int = 25
```

**Key Differences:**
- VJ uses `let` for variable declaration
- Type annotations use `:` (similar to Python type hints)
- VJ variables are immutable by default

---

#### Control Flow

```python
# Python
if score >= 90:
    grade = "A"
elif score >= 80:
    grade = "B"
else:
    grade = "C"

for i in range(10):
    print(i)

while count > 0:
    count -= 1
```

```vj
// VJ
if score >= 90 {
    grade = "A"
} elif score >= 80 {
    grade = "B"
} else {
    grade = "C"
}

for i = 0; i < 10; i++ {
    println(i)
}

while count > 0 {
    count -= 1
}
```

**Key Differences:**
- VJ uses braces `{}` instead of indentation
- `elif` keyword is the same
- For loops use C-style syntax

---

#### Functions

```python
# Python
def add(a: int, b: int) -> int:
    return a + b

def greet(name: str, greeting: str = "Hello") -> None:
    print(f"{greeting}, {name}!")

# Lambda
square = lambda x: x * x
```

```vj
// VJ
func add(a: int, b: int) -> int {
    return a + b
}

func greet(name: string, greeting: string = "Hello") {
    println("${greeting}, ${name}!")
}

// Lambda
let square = (x: int) => x * x
```

**Key Differences:**
- Use `func` instead of `def`
- Use `=>` for lambdas instead of `lambda`
- String type is `string` not `str`

---

#### Classes vs Structs

```python
# Python
class Point:
    def __init__(self, x: float, y: float):
        self.x = x
        self.y = y
    
    def distance(self, other: 'Point') -> float:
        dx = other.x - self.x
        dy = other.y - self.y
        return math.sqrt(dx * dx + dy * dy)
```

```vj
// VJ
struct Point {
    x: float
    y: float
    
    func distance(this, other: Point) -> float {
        let dx = other.x - this.x
        let dy = other.y - this.y
        return sqrt(dx * dx + dy * dy)
    }
}

let p = Point { x: 1.0, y: 2.0 }
```

**Key Differences:**
- VJ uses `struct` instead of `class`
- No `__init__` - use struct literal syntax
- `this` instead of `self`

---

#### Lists/Arrays

```python
# Python
numbers = [1, 2, 3, 4, 5]
numbers.append(6)
doubled = [x * 2 for x in numbers]
evens = [x for x in numbers if x % 2 == 0]
```

```vj,pseudocode
// VJ
let numbers = [1, 2, 3, 4, 5]
// `map()` and `filter()` are planned collection APIs; use an explicit loop today.
```

**Key Differences:**
- Use `push()` instead of `append()`
- `map()`/`filter()` are planned collection APIs; use an explicit loop today

---

#### Dictionaries/Maps

```python
# Python
ages = {"Alice": 25, "Bob": 30}
ages["Charlie"] = 35
if "Alice" in ages:
    print(ages["Alice"])
```

```vj,pseudocode
// VJ
// Generic Map<K, V> values are planned. The current executable contract uses
// string-key/string-value handles from std.collections.
import * as collections from "std.collections"
let ages = collections.mapNew()
collections.mapSet(ages, "Alice", "25")
collections.mapSet(ages, "Bob", "30")
collections.mapSet(ages, "Charlie", "35")
if collections.mapHas(ages, "Alice") {
    println(collections.mapGet(ages, "Alice"))
}
collections.mapFree(ages)
```

**Key Differences:**
- Generic `Map<K, V>` values are planned, not an active type
- The current API uses `mapSet()`, `mapGet()`, and `mapHas()` handle functions
- Use `std.collections` for string-key/string-value maps

---

### Common Migration Patterns

| Python | VJ | Notes |
|--------|-----|-------|
| `x = 1` | `let x = 1` | Explicit declaration |
| `def f():` | `func f() {` | Different syntax |
| `self.x` | `this.x` | Different keyword |
| `print()` | `println()` | Different name |
| `len(x)` | `x.length` or `len(x)` | Both work |
| `str(x)` | `str(x)` | Same |
| `int(x)` | `int(x)` | Same |
| `True`/`False` | `true`/`false` | Lowercase |
| `None` | `null` | Different keyword |
| `f"Hello {x}"` | `"Hello ${x}"` | Different syntax |
| `# comment` | `// comment` | Different style |

---

## Migrating from C/C++

VJ Language provides modern features while maintaining C-like performance characteristics.

### Syntax Comparison

#### Variables

```c
// C/C++
int x = 42;
const double PI = 3.14159;
char* name = "Alice";

// C++11
auto value = 100;
```

```vj
// VJ
let x = 42
const PI = 3.14159
let name = "Alice"

// Type inference
let value = 100
```

**Key Differences:**
- VJ uses `let` for variable declaration
- Type comes after variable name with `:`
- No pointers - VJ manages memory automatically

---

#### Functions

```c
// C
int add(int a, int b) {
    return a + b;
}

// C++
auto multiply(int a, int b) -> int {
    return a * b;
}
```

```vj
// VJ
func add(a: int, b: int) -> int {
    return a + b
}

func multiply(a: int, b: int) -> int {
    return a * b
}
```

**Key Differences:**
- Use `func` keyword
- Parameters use `name: type` syntax
- Return type after `->` (similar to C++11)

---

#### Structs

```c
// C
typedef struct {
    float x;
    float y;
} Point;

Point p = {1.0f, 2.0f};

// C++
struct Point {
    float x, y;
    
    float distance(const Point& other) const {
        float dx = other.x - x;
        float dy = other.y - y;
        return sqrt(dx * dx + dy * dy);
    }
};
```

```vj
// VJ
struct Point {
    x: float
    y: float
    
    func distance(this, other: Point) -> float {
        let dx = other.x - this.x
        let dy = other.y - this.y
        return sqrt(dx * dx + dy * dy)
    }
}

let p = Point { x: 1.0, y: 2.0 }
```

**Key Differences:**
- VJ structs can have methods
- No need for `typedef`
- Named field initialization

---

#### Memory Management

```c
// C
int* arr = malloc(10 * sizeof(int));
// ... use array ...
free(arr);

// C++
std::vector<int> vec = {1, 2, 3};
// Automatic cleanup with RAII
```

```vj
// VJ - Garbage collected
let arr = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10]
// No manual memory management needed
```

**Key Differences:**
- VJ uses garbage collection
- No `malloc`/`free` or `new`/`delete`
- Arrays are dynamic by default

---

### Common Migration Patterns

| C/C++ | VJ | Notes |
|-------|-----|-------|
| `int x = 1;` | `let x: int = 1` | Type annotation syntax |
| `int x = 1;` | `let x = 1` | Type inferred |
| `const int X = 1;` | `const X = 1` | Constants |
| `int* ptr` | N/A | No raw pointers |
| `malloc`/`free` | N/A | Garbage collected |
| `NULL` | `null` | Null value |
| `sizeof(T)` | `sizeof(T)` | Same |
| `printf()` | `println()` | Different function |
| `//` comment | `//` | Same |
| `/* */` | `/* */` | Same |

---

## Migrating from Go

VJ Language shares some design philosophy with Go but with a different syntax.

### Syntax Comparison

#### Variables

```go
// Go
var x int = 42
x := 42  // Short declaration
const PI = 3.14159
```

```vj
// VJ
let x: int = 42
let x = 42  // Type inference
const PI = 3.14159
```

**Key Differences:**
- VJ uses `let` instead of `var` or `:=`
- Similar constant syntax

---

#### Functions

```go
// Go
func add(a, b int) int {
    return a + b
}

func divide(a, b int) (int, error) {
    if b == 0 {
        return 0, errors.New("division by zero")
    }
    return a / b, nil
}
```

```vj
// VJ
func add(a: int, b: int) -> int {
    return a + b
}

func divide(a: int, b: int) -> int {
    if b == 0 {
        throw Error("division by zero")
    }
    return a / b
}
```

**Key Differences:**
- VJ uses `->` for return type
- VJ uses exceptions instead of error returns
- Each parameter needs its own type annotation

---

#### Structs

```go
// Go
type Point struct {
    X float64
    Y float64
}

func (p Point) Distance(other Point) float64 {
    dx := other.X - p.X
    dy := other.Y - p.Y
    return math.Sqrt(dx*dx + dy*dy)
}
```

```vj
// VJ
struct Point {
    x: float
    y: float
    
    func distance(this, other: Point) -> float {
        let dx = other.x - this.x
        let dy = other.y - this.y
        return sqrt(dx * dx + dy * dy)
    }
}
```

**Key Differences:**
- VJ methods are inside the struct
- Use `this` instead of receiver

---

#### Goroutines vs Async

```go
// Go
go func() {
    // Concurrent work
}()

ch := make(chan int)
ch <- 42
x := <-ch
```

```vj
// VJ
async {
    // Concurrent work
}

let ch = Channel<int>()
ch.send(42)
let x = ch.receive()
```

**Key Differences:**
- VJ uses `async` blocks instead of `go`
- Channel operations use method syntax

---

## Migrating from Rust

VJ Language offers simpler syntax while still providing strong typing.

### Syntax Comparison

#### Variables

```rust
// Rust
let x = 42;
let mut counter = 0;
const PI: f64 = 3.14159;
```

```vj
// VJ
let x = 42
mut counter = 0
const PI = 3.14159
```

**Key Differences:**
- VJ uses `mut` as keyword, not modifier
- Similar immutable-by-default philosophy

---

#### Functions

```rust
// Rust
fn add(a: i32, b: i32) -> i32 {
    a + b  // Implicit return
}

fn greet(name: &str) {
    println!("Hello, {}!", name);
}
```

```vj
// VJ
func add(a: int, b: int) -> int {
    return a + b  // Explicit return
}

func greet(name: string) {
    println("Hello, ${name}!")
}
```

**Key Differences:**
- Use `func` instead of `fn`
- VJ requires explicit `return`
- No borrow checker - VJ is garbage collected

---

#### Structs

```rust
// Rust
struct Point {
    x: f64,
    y: f64,
}

impl Point {
    fn distance(&self, other: &Point) -> f64 {
        let dx = other.x - self.x;
        let dy = other.y - self.y;
        (dx * dx + dy * dy).sqrt()
    }
}
```

```vj
// VJ
struct Point {
    x: float
    y: float
    
    func distance(this, other: Point) -> float {
        let dx = other.x - this.x
        let dy = other.y - this.y
        return sqrt(dx * dx + dy * dy)
    }
}
```

**Key Differences:**
- VJ methods are inside struct definition
- No `impl` blocks
- No borrow annotations (`&`, `&mut`)

---

#### Pattern Matching

```rust
// Rust
match value {
    0 => println!("zero"),
    1..=9 => println!("single digit"),
    _ => println!("other"),
}
```

```vj
// VJ
match value {
    0 => println("zero"),
    1..9 => println("single digit"),
    _ => println("other")
}
```

**Key Differences:**
- Very similar syntax
- VJ uses `..` instead of `..=` for inclusive ranges

---

### Common Migration Patterns

| Rust | VJ | Notes |
|------|-----|-------|
| `let x = 1;` | `let x = 1` | Same |
| `let mut x = 1;` | `mut x = 1` | Different syntax |
| `fn f()` | `func f()` | Different keyword |
| `&self` | `this` | No borrowing |
| `String` | `string` | Simpler type |
| `Vec<T>` | `[T]` | Array syntax |
| `Option<T>` | `T?` | Nullable type |
| `Result<T, E>` | Exceptions | Different model |
| `println!()` | `println()` | No macro |

---

## Version Migration

### Migrating Between VJ Versions

#### From v0.x to v1.0

**Breaking Changes:**

1. **Removed `var` keyword**
   ```vj
   // Before (v0.x)
   var x = 42
   
   // After (v1.0)
   mut x = 42
   ```

2. **Changed array initialization**
   ```vj
   // Before (v0.x)
   let arr = new Array<int>(10)
   
   // After (v1.0)
   let arr: [int] = []
   ```

3. **Updated import syntax**
   ```vj
   // Before (v0.x)
   import math
   
   // After (v1.0)
   import { sin, cos } from "std.math"
   ```

---

### Automated Migration

Use the VJ migration tool:

```bash
vj migrate --from 0.9 --to 1.0 src/
```

This will:
1. Scan all `.vj` files
2. Apply automated fixes
3. Report manual fixes needed

---

### Compatibility Mode

Run older code with compatibility mode:

```bash
vj run --compat 0.9 old_code.vj
```

---

## Migration Checklist

Use this checklist when migrating to VJ:

- [ ] Review syntax differences
- [ ] Update variable declarations (`let`, `mut`, `const`)
- [ ] Convert functions to `func` syntax
- [ ] Replace classes with structs
- [ ] Update import statements
- [ ] Convert string formatting
- [ ] Update error handling
- [ ] Review async/await patterns
- [ ] Run tests
- [ ] Check for deprecation warnings

---

## Getting Help

- [Language Reference](../reference/language-reference.md)
- [FAQ](FAQ.md)
- [Troubleshooting Guide](TROUBLESHOOTING.md)
- [Community Discord](https://discord.gg/vjlang)
- [GitHub Issues](https://github.com/vjlang/vjlanguage/issues)

---

*Last updated: January 2026*
*VJ Language Version: 1.0.0*
