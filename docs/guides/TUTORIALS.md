# VJ Language Tutorials

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Learn VJ Language from beginner to advanced with hands-on examples

> **Tutorial environment.** The setup below is a source-checkout workflow and
> therefore requires Zig and the repository build prerequisites. It is not the
> portable-release installation path; a promoted portable archive runs through
> its bundle `bin/vj` executable instead.

## Table of Contents

1. [Getting Started](#getting-started)
2. [Tutorial 1: Your First Program](#tutorial-1-your-first-program)
3. [Tutorial 2: Variables and Types](#tutorial-2-variables-and-types)
4. [Tutorial 3: Control Flow](#tutorial-3-control-flow)
5. [Tutorial 4: Functions](#tutorial-4-functions)
6. [Tutorial 5: Data Structures](#tutorial-5-data-structures)
7. [Tutorial 6: Structs and Methods](#tutorial-6-structs-and-methods)
8. [Tutorial 7: Error Handling](#tutorial-7-error-handling)
9. [Tutorial 8: Modules and Packages](#tutorial-8-modules-and-packages)
10. [Tutorial 9: Generics](#tutorial-9-generics)
11. [Tutorial 10: Concurrency](#tutorial-10-concurrency)
12. [Tutorial 11: Building a CLI Application](#tutorial-11-building-a-cli-application)
13. [Tutorial 12: Building a Web Server](#tutorial-12-building-a-web-server)

---

## Getting Started

### Prerequisites

Before starting, ensure you have:

1. **Zig 0.16.0+** installed: [Download Zig](https://ziglang.org/download/)
2. **Git** for cloning the repository
3. A code editor (VS Code with VJ extension recommended)

### Installation

```bash
# Clone the repository
git clone https://github.com/vjlang/vjlanguage.git
cd vjlanguage

# Build the compiler
zig build -Doptimize=ReleaseFast

# Verify installation
$VJ_ARTIFACT_ROOT/bin/vj --version
```

### Editor Setup

For VS Code:
1. Install the "VJ Language" extension
2. Open your project folder
3. Create a new `.vj` file

---

## Tutorial 1: Your First Program

### Hello World

Create a file named `hello.vj`:

```vj
func main() {
    println("Hello, VJ Language!")
}
```

Run it:

```bash
$VJ_ARTIFACT_ROOT/bin/vj run hello.vj
```

Output:
```
Hello, VJ Language!
```

### Understanding the Code

- `func main()` - Every VJ program starts with a `main` function
- `println()` - Built-in function to print with a newline
- Strings use double quotes `"..."`
- No semicolons required (but allowed)

### Exercises

1. Modify the program to print your name
2. Print multiple lines using multiple `println` statements
3. Try using `print()` instead of `println()` - what's the difference?

---

## Tutorial 2: Variables and Types

### Declaring Variables

```vj
func main() {
    // Immutable variable (default)
    let name = "Alice"
    let age = 25
    let height = 1.75
    let isStudent = true
    
    println("Name: ${name}")
    println("Age: ${age}")
    println("Height: ${height}m")
    println("Student: ${isStudent}")
}
```

### Mutable Variables

```vj
func main() {
    // Mutable variable - can be changed
    mut counter = 0
    println("Counter: ${counter}")
    
    counter = counter + 1
    println("Counter: ${counter}")
    
    counter += 1  // Shorthand
    println("Counter: ${counter}")
}
```

### Type Annotations

```vj
func main() {
    // Explicit type annotations
    let x: int = 42
    let pi: float = 3.14159
    let message: string = "Hello"
    let flag: bool = true
    
    // Type is inferred when not specified
    let inferred = 100  // int
}
```

### Constants

```vj
// Constants are defined outside functions
const MAX_USERS = 1000
const APP_NAME = "MyApp"
const PI = 3.14159

func main() {
    println("App: ${APP_NAME}")
    println("Max users: ${MAX_USERS}")
}
```

### Number Formats

```vj
func main() {
    let decimal = 42
    let hex = 0xFF           // 255
    let binary = 0b1010      // 10
    let octal = 0o755        // 493
    let readable = 1_000_000 // Underscores for readability
    
    println("Decimal: ${decimal}")
    println("Hex: ${hex}")
    println("Binary: ${binary}")
    println("Octal: ${octal}")
    println("Big number: ${readable}")
}
```

### Exercises

1. Create variables for a person's profile (name, age, email, isPremium)
2. Create a mutable counter that counts from 1 to 5
3. Experiment with different number formats

---

## Tutorial 3: Control Flow

### If Statements

```vj
func main() {
    let score = 85
    
    if score >= 90 {
        println("Grade: A")
    } else if score >= 80 {
        println("Grade: B")
    } else if score >= 70 {
        println("Grade: C")
    } else {
        println("Grade: F")
    }
}
```

### Ternary Operator

```vj
func main() {
    let age = 20
    let status = age >= 18 ? "Adult" : "Minor"
    println("Status: ${status}")
    
    let x = 10
    let y = 20
    let max = x > y ? x : y
    println("Max: ${max}")
}
```

### While Loops

```vj
func main() {
    mut i = 1
    
    while i <= 5 {
        println("Count: ${i}")
        i++
    }
    
    // Sum 1 to 100
    mut sum = 0
    mut n = 1
    while n <= 100 {
        sum += n
        n++
    }
    println("Sum 1-100: ${sum}")
}
```

### For Loops

```vj
func main() {
    // C-style for loop
    for i = 0; i < 5; i++ {
        println("i = ${i}")
    }
    
    // Countdown
    for i = 10; i >= 0; i-- {
        println("${i}...")
    }
    println("Blast off!")
    
    // Multiplication table
    for i = 1; i <= 10; i++ {
        for j = 1; j <= 10; j++ {
            print("${i * j}\t")
        }
        println("")
    }
}
```

### Break and Continue

```vj
func main() {
    // Find first multiple of 7 greater than 50
    for i = 1; i < 100; i++ {
        if i > 50 && i % 7 == 0 {
            println("Found: ${i}")
            break
        }
    }
    
    // Print odd numbers only
    for i = 1; i <= 10; i++ {
        if i % 2 == 0 {
            continue
        }
        println("Odd: ${i}")
    }
}
```

### Exercises

1. Write a program that prints "Fizz" for multiples of 3, "Buzz" for 5, and "FizzBuzz" for both
2. Calculate factorial of a number using a while loop
3. Find all prime numbers between 1 and 100

---

## Tutorial 4: Functions

### Basic Functions

```vj
func greet(name: string) {
    println("Hello, ${name}!")
}

func add(a: int, b: int) -> int {
    return a + b
}

func main() {
    greet("Alice")
    greet("Bob")
    
    let result = add(5, 3)
    println("5 + 3 = ${result}")
}
```

### Multiple Return Values (Using Structs)

```vj
struct MinMax {
    min: int
    max: int
}

func findMinMax(numbers: [int]) -> MinMax {
    mut min = numbers[0]
    mut max = numbers[0]
    
    for i = 1; i < numbers.length; i++ {
        if numbers[i] < min {
            min = numbers[i]
        }
        if numbers[i] > max {
            max = numbers[i]
        }
    }
    
    return MinMax { min: min, max: max }
}

func main() {
    let nums = [3, 1, 4, 1, 5, 9, 2, 6]
    let result = findMinMax(nums)
    println("Min: ${result.min}, Max: ${result.max}")
}
```

### Default Parameters

```vj
func greet(name: string, greeting: string = "Hello") {
    println("${greeting}, ${name}!")
}

func createUser(name: string, age: int = 0, active: bool = true) {
    println("User: ${name}, Age: ${age}, Active: ${active}")
}

func main() {
    greet("Alice")              // Hello, Alice!
    greet("Bob", "Hi")          // Hi, Bob!
    
    createUser("Charlie")
    createUser("Diana", 25)
    createUser("Eve", 30, false)
}
```

### Lambda Functions

```vj
func main() {
    // Simple lambda
    let square = (x: int) => x * x
    println("5² = ${square(5)}")
    
    // Lambda with block body
    let factorial = (n: int) => {
        if n <= 1 {
            return 1
        }
        mut result = 1
        for i = 2; i <= n; i++ {
            result *= i
        }
        return result
    }
    
    println("5! = ${factorial(5)}")
}
```

### Higher-Order Functions

```vj
func applyTwice(f: (int) -> int, x: int) -> int {
    return f(f(x))
}

func map(arr: [int], f: (int) -> int) -> [int] {
    mut result: [int] = []
    for i = 0; i < arr.length; i++ {
        result.push(f(arr[i]))
    }
    return result
}

func main() {
    let double = (x: int) => x * 2
    println("Double twice of 3: ${applyTwice(double, 3)}")  // 12
    
    let numbers = [1, 2, 3, 4, 5]
    let doubled = map(numbers, double)
    println("Doubled: ${doubled}")  // [2, 4, 6, 8, 10]
}
```

### Exercises

1. Write a function that calculates the nth Fibonacci number
2. Create a function that reverses a string
3. Implement a simple calculator with add, subtract, multiply, divide functions

---

## Tutorial 5: Data Structures

### Arrays

```vj
func main() {
    // Creating arrays
    let numbers = [1, 2, 3, 4, 5]
    let names: [string] = ["Alice", "Bob", "Charlie"]
    mut scores: [int] = []
    
    // Accessing elements
    println("First: ${numbers[0]}")
    println("Last: ${numbers[numbers.length - 1]}")
    
    // Modifying arrays
    scores.push(85)
    scores.push(92)
    scores.push(78)
    println("Scores: ${scores}")
    
    // Iterating
    for i = 0; i < names.length; i++ {
        println("Name ${i}: ${names[i]}")
    }
}
```

### Array Methods

```vj
import array from "std/array"

func main() {
    mut items = [3, 1, 4, 1, 5, 9, 2, 6]
    
    // Length
    println("Length: ${array.len(items)}")
    
    // Push/Pop
    items = array.push(items, 5)
    let last = array.pop(items)
    
    // Map, Filter, Reduce equivalents use an explicit loop today.
    mut doubled: [int] = []
    mut evens: [int] = []
    mut sum = 0
    mut i = 0
    while i < array.len(items) {
        let value = items[i]
        doubled = array.push(doubled, value * 2)
        if value % 2 == 0 {
            evens = array.push(evens, value)
        }
        sum = sum + value
        i = i + 1
    }
    
    println("Doubled: ${doubled}")
    println("Evens: ${evens}")
    println("Sum: ${sum}")
}
```

### Strings

```vj
func main() {
    let text = "Hello, VJ Language!"
    
    // String properties
    println("Length: ${text.length}")
    println("Char at 0: ${text[0]}")
    
    // String methods
    let upper = text.toUpperCase()
    let lower = text.toLowerCase()
    let trimmed = "  hello  ".trim()
    
    println("Upper: ${upper}")
    println("Lower: ${lower}")
    println("Trimmed: '${trimmed}'")
    
    // Split and join
    let words = "apple,banana,cherry".split(",")
    println("Words: ${words}")
    
    // `join()` is not an active array method; concatenate explicitly.
    // Requires: import string from "std/string"
    mut joined = ""
    mut i = 0
    while i < len(words) {
        if i > 0 {
            joined = string.concat(joined, " - ")
        }
        joined = string.concat(joined, words[i])
        i = i + 1
    }
    println("Joined: ${joined}")
    
    // Contains, starts/ends with
    if text.contains("VJ") {
        println("Contains VJ!")
    }
}
```

### Maps/Dictionaries

```vj,pseudocode
func main() {
    // Generic Map<K, V> is planned. The current executable API is a
    // string-key/string-value handle in std.collections.
    import * as collections from "std.collections"
    let ages = collections.mapNew()
    
    // Adding entries
    collections.mapSet(ages, "Alice", "25")
    collections.mapSet(ages, "Bob", "30")
    collections.mapSet(ages, "Charlie", "35")
    
    // Getting values
    println("Alice's age: ${collections.mapGet(ages, "Alice")}")
    
    // Checking existence
    if collections.mapHas(ages, "Bob") {
        println("Bob is in the map")
    }
    
    // Iterating
    for key, value in ages {
        println("${key}: ${value}")
    }
    
    // Size
    println("Number of entries: ${ages.size()}")
}
```

### Exercises

1. Implement a function that finds duplicates in an array
2. Write a word counter that counts occurrences of each word in a text
3. Create a simple phone book using a Map

---

## Tutorial 6: Structs and Methods

### Defining Structs

```vj
struct Person {
    name: string
    age: int
    email: string
}

struct Rectangle {
    width: float
    height: float
}

func main() {
    let alice = Person {
        name: "Alice",
        age: 25,
        email: "alice@example.com"
    }
    
    println("Name: ${alice.name}")
    println("Age: ${alice.age}")
}
```

### Methods

```vj
struct Rectangle {
    width: float
    height: float
    
    func area(this) -> float {
        return this.width * this.height
    }
    
    func perimeter(this) -> float {
        return 2 * (this.width + this.height)
    }
    
    func isSquare(this) -> bool {
        return this.width == this.height
    }
    
    func scale(this, factor: float) -> Rectangle {
        return Rectangle {
            width: this.width * factor,
            height: this.height * factor
        }
    }
}

func main() {
    let rect = Rectangle { width: 10, height: 5 }
    
    println("Area: ${rect.area()}")
    println("Perimeter: ${rect.perimeter()}")
    println("Is square: ${rect.isSquare()}")
    
    let bigger = rect.scale(2)
    println("Bigger area: ${bigger.area()}")
}
```

### Nested Structs

```vj
struct Address {
    street: string
    city: string
    country: string
}

struct Company {
    name: string
    address: Address
    employees: int
}

func main() {
    let company = Company {
        name: "TechCorp",
        address: Address {
            street: "123 Main St",
            city: "San Francisco",
            country: "USA"
        },
        employees: 100
    }
    
    println("Company: ${company.name}")
    println("City: ${company.address.city}")
}
```

### Generic Structs

```vj
struct Box<T> {
    value: T
    
    func get(this) -> T {
        return this.value
    }
    
    func map<U>(this, f: (T) -> U) -> Box<U> {
        return Box<U> { value: f(this.value) }
    }
}

struct Pair<A, B> {
    first: A
    second: B
    
    func swap(this) -> Pair<B, A> {
        return Pair<B, A> { first: this.second, second: this.first }
    }
}

func main() {
    let intBox = Box<int> { value: 42 }
    println("Box value: ${intBox.get()}")
    
    // Higher-order Box.map is planned, but is not an active VJ API.
    println("Mapped: Number: ${intBox.get()}")
    
    let pair = Pair<string, int> { first: "age", second: 25 }
    let swapped = pair.swap()
    println("Swapped: ${swapped.first}, ${swapped.second}")
}
```

### Exercises

1. Create a `Circle` struct with methods for area and circumference
2. Build a `BankAccount` struct with deposit, withdraw, and balance methods
3. Implement a `LinkedList` struct with add, remove, and contains methods

---

## Tutorial 7: Error Handling

### Try-Catch Basics

```vj
func divide(a: int, b: int) -> int {
    if b == 0 {
        throw Error("Division by zero")
    }
    return a / b
}

func main() {
    try {
        let result = divide(10, 2)
        println("Result: ${result}")
        
        let bad = divide(10, 0)  // This throws
        println("This won't print")
    } catch (e: Error) {
        println("Error caught: ${e.message}")
    }
}
```

### Finally Block

```vj
func processFile(path: string) {
    let file = openFile(path)
    
    try {
        let content = file.read()
        process(content)
    } catch (e: Error) {
        println("Error: ${e.message}")
    } finally {
        file.close()  // Always runs
        println("File closed")
    }
}
```

### Custom Error Types

```vj
struct ValidationError {
    field: string
    message: string
}

struct NetworkError {
    code: int
    message: string
}

func validateAge(age: int) {
    if age < 0 {
        throw ValidationError {
            field: "age",
            message: "Age cannot be negative"
        }
    }
    if age > 150 {
        throw ValidationError {
            field: "age",
            message: "Age seems unrealistic"
        }
    }
}

func main() {
    try {
        validateAge(-5)
    } catch (e: ValidationError) {
        println("Validation failed for '${e.field}': ${e.message}")
    }
}
```

### Result Types

```vj
struct Result<T, E> {
    value: T?
    error: E?
    isOk: bool
}

func ok<T, E>(value: T) -> Result<T, E> {
    return Result<T, E> { value: value, error: null, isOk: true }
}

func err<T, E>(error: E) -> Result<T, E> {
    return Result<T, E> { value: null, error: error, isOk: false }
}

func parseInt(s: string) -> Result<int, string> {
    // Simplified example
    if s == "" {
        return err<int, string>("Empty string")
    }
    // Parse logic here...
    return ok<int, string>(42)
}

func main() {
    let result = parseInt("123")
    
    if result.isOk {
        println("Parsed: ${result.value}")
    } else {
        println("Error: ${result.error}")
    }
}
```

### Exercises

1. Create a function that reads a file and handles "file not found" errors
2. Implement a simple JSON parser with error handling
3. Build a form validator that collects multiple validation errors

---

## Tutorial 8: Modules and Packages

### Creating a Module

File: `math/operations.vj`
```vj
/// Basic math operations module

export const PI = 3.14159
export const E = 2.71828

export func add(a: float, b: float) -> float {
    return a + b
}

export func multiply(a: float, b: float) -> float {
    return a * b
}

export func power(base: float, exp: int) -> float {
    mut result = 1.0
    for i = 0; i < exp; i++ {
        result *= base
    }
    return result
}

// Not exported - internal use only
func validate(x: float) -> bool {
    return !isNaN(x) && !isInfinite(x)
}
```

### Importing Modules

File: `main.vj`
```vj
// Import specific items
import { add, multiply, PI } from "./math/operations"

// Import with alias
import { power as pow } from "./math/operations"

// Import all as namespace
import * as math from "./math/operations"

func main() {
    println("PI = ${PI}")
    println("2 + 3 = ${add(2, 3)}")
    println("4 * 5 = ${multiply(4, 5)}")
    println("2^10 = ${pow(2, 10)}")
    
    // Using namespace
    println("Via namespace: ${math.add(10, 20)}")
}
```

### Module Organization

```
my_project/
├── main.vj
├── config.vj
├── utils/
│   ├── mod.vj          # Module index
│   ├── string.vj
│   └── validation.vj
├── models/
│   ├── mod.vj
│   ├── user.vj
│   └── product.vj
└── handlers/
    ├── mod.vj
    ├── auth.vj
    └── api.vj
```

File: `utils/mod.vj`
```vj
// Re-export from submodules
export { capitalize, trim, split } from "./string"
export { validateEmail, validatePhone } from "./validation"
```

File: `main.vj`
```vj
import { capitalize, validateEmail } from "./utils"
import { User } from "./models"
import { handleAuth } from "./handlers"
```

### Using Packages

File: `vj.toml`
```toml
[package]
name = "my-app"
version = "1.0.0"

[dependencies]
http = "1.2.0"
json = "2.0.1"
database = { version = "3.1.0", features = ["postgres"] }
```

```vj
import { Server, Request, Response } from "http"
import { parse, stringify } from "json"
import { connect } from "database"

func main() {
    let server = Server.new(8080)
    // ...
}
```

### Exercises

1. Create a utilities module with common helper functions
2. Build a project with multiple modules for a todo list application
3. Create a reusable library package

---

## Tutorial 9: Generics

### Generic Functions

```vj
func identity<T>(value: T) -> T {
    return value
}

func swap<T>(a: T, b: T) -> (T, T) {
    return (b, a)
}

func first<T>(arr: [T]) -> T? {
    if arr.length == 0 {
        return null
    }
    return arr[0]
}

func main() {
    println(identity<int>(42))
    println(identity<string>("hello"))
    
    // Type inference
    println(identity(3.14))  // float inferred
}
```

### Generic Structs

```vj,pseudocode
struct Stack<T> {
    items: [T]
    
    func new() -> Stack<T> {
        return Stack<T> { items: [] }
    }
    
    func push(this, item: T) {
        this.items.push(item)
    }
    
    func pop(this) -> T? {
        if this.items.length == 0 {
            return null
        }
        return this.items.pop()
    }
    
    func peek(this) -> T? {
        if this.items.length == 0 {
            return null
        }
        return this.items[this.items.length - 1]
    }
    
    func isEmpty(this) -> bool {
        return this.items.length == 0
    }
}

func main() {
    mut stack = Stack<int>.new()
    stack.push(1)
    stack.push(2)
    stack.push(3)
    
    while !stack.isEmpty() {
        println(stack.pop())
    }
}
```

### Multiple Type Parameters

```vj,pseudocode
struct HashMap<K, V> {
    keys: [K]
    values: [V]
    
    func set(this, key: K, value: V) {
        // Find or add
        for i = 0; i < this.keys.length; i++ {
            if this.keys[i] == key {
                this.values[i] = value
                return
            }
        }
        this.keys.push(key)
        this.values.push(value)
    }
    
    func get(this, key: K) -> V? {
        for i = 0; i < this.keys.length; i++ {
            if this.keys[i] == key {
                return this.values[i]
            }
        }
        return null
    }
}

func main() {
    mut map = HashMap<string, int> { keys: [], values: [] }
    map.set("one", 1)
    map.set("two", 2)
    map.set("three", 3)
    
    println("two = ${map.get('two')}")
}
```

### Generic Constraints

```vj
// Constraint: T must be comparable
func max<T: Comparable>(a: T, b: T) -> T {
    return a > b ? a : b
}

// Constraint: T must be printable
func printAll<T: Printable>(items: [T]) {
    for item in items {
        println(item.toString())
    }
}
```

### Exercises

1. Implement a generic Queue data structure
2. Create a generic binary tree with insert, find, and traverse methods
3. Build a generic cache with expiration

---

## Tutorial 10: Concurrency

### Async/Await Basics

```vj
async func fetchUser(id: int) -> User {
    let response = await http.get("https://api.example.com/users/${id}")
    return User.fromJson(response.body)
}

async func main() {
    let user = await fetchUser(123)
    println("User: ${user.name}")
}
```

### Parallel Execution

```vj
async func fetchAllData() {
    // Run concurrently
    let userFuture = fetchUser(1)
    let productsFuture = fetchProducts()
    let ordersFuture = fetchOrders()
    
    // Wait for all
    let user = await userFuture
    let products = await productsFuture
    let orders = await ordersFuture
    
    println("Got ${products.length} products and ${orders.length} orders for ${user.name}")
}
```

### Channels

```vj
func main() {
    let ch = Channel<int>()
    
    // Producer
    async {
        for i = 0; i < 10; i++ {
            ch.send(i)
            sleep(100)  // 100ms
        }
        ch.close()
    }
    
    // Consumer
    for value in ch {
        println("Received: ${value}")
    }
}
```

### Worker Pool

```vj
async func processItems(items: [string], workers: int) -> [Result] {
    let inputCh = Channel<string>(workers * 2)
    let outputCh = Channel<Result>(workers * 2)
    
    // Start workers
    for i = 0; i < workers; i++ {
        async {
            for item in inputCh {
                let result = await processItem(item)
                outputCh.send(result)
            }
        }
    }
    
    // Feed items
    async {
        for item in items {
            inputCh.send(item)
        }
        inputCh.close()
    }
    
    // Collect results
    mut results: [Result] = []
    for i = 0; i < items.length; i++ {
        results.push(outputCh.receive())
    }
    
    return results
}
```

### Exercises

1. Build a concurrent web scraper
2. Implement a producer-consumer pattern with multiple producers
3. Create a rate limiter using channels

---

## Tutorial 11: Building a CLI Application

### Project Structure

```
todo-cli/
├── main.vj
├── commands/
│   ├── add.vj
│   ├── list.vj
│   ├── complete.vj
│   └── delete.vj
├── models/
│   └── todo.vj
└── storage/
    └── file.vj
```

### Todo Model

File: `models/todo.vj`
```vj
export struct Todo {
    id: int
    title: string
    completed: bool
    createdAt: string
}

export func createTodo(id: int, title: string) -> Todo {
    return Todo {
        id: id,
        title: title,
        completed: false,
        createdAt: now().toString()
    }
}
```

### File Storage

File: `storage/file.vj`
```vj
import { Todo } from "../models/todo"
import { readFile, writeFile, exists } from "std.fs"
import { parse, stringify } from "std.json"

const STORAGE_PATH = "./todos.json"

export func loadTodos() -> [Todo] {
    if !exists(STORAGE_PATH) {
        return []
    }
    
    let content = readFile(STORAGE_PATH)
    return parse<[Todo]>(content)
}

export func saveTodos(todos: [Todo]) {
    let content = stringify(todos, 2)
    writeFile(STORAGE_PATH, content)
}
```

### Commands

File: `commands/add.vj`
```vj
import { createTodo } from "../models/todo"
import { loadTodos, saveTodos } from "../storage/file"

export func addTodo(title: string) {
    mut todos = loadTodos()
    
    let id = todos.length > 0 
        ? todos[todos.length - 1].id + 1 
        : 1
    
    let todo = createTodo(id, title)
    todos.push(todo)
    saveTodos(todos)
    
    println("✓ Added: ${title} (id: ${id})")
}
```

File: `commands/list.vj`
```vj
import { loadTodos } from "../storage/file"

export func listTodos(showCompleted: bool = true) {
    let todos = loadTodos()
    
    if todos.length == 0 {
        println("No todos yet. Add one with 'todo add <title>'")
        return
    }
    
    println("\n📋 Your Todos:\n")
    
    for todo in todos {
        if !showCompleted && todo.completed {
            continue
        }
        
        let status = todo.completed ? "✓" : " "
        let style = todo.completed ? "~~" : ""
        println("  [${status}] ${todo.id}. ${style}${todo.title}${style}")
    }
    
    println("")
}
```

### Main Entry Point

File: `main.vj`
```vj
import { addTodo } from "./commands/add"
import { listTodos } from "./commands/list"
import { completeTodo } from "./commands/complete"
import { deleteTodo } from "./commands/delete"

func printHelp() {
    println("Todo CLI - Manage your tasks\n")
    println("Usage: todo <command> [arguments]\n")
    println("Commands:")
    println("  add <title>      Add a new todo")
    println("  list             List all todos")
    println("  complete <id>    Mark a todo as complete")
    println("  delete <id>      Delete a todo")
    println("  help             Show this help message")
}

func main(args: [string]) {
    if args.length < 2 {
        printHelp()
        return
    }
    
    let command = args[1]
    
    match command {
        "add" => {
            if args.length < 3 {
                println("Usage: todo add <title>")
                return
            }
            mut title = ""
            mut i = 2
            while i < len(args) {
                if len(title) > 0 {
                    // Requires: import string from "std/string"
                    title = string.concat(title, " ")
                }
                title = string.concat(title, args[i])
                i = i + 1
            }
            addTodo(title)
        },
        "list" => listTodos(),
        "complete" => {
            if args.length < 3 {
                println("Usage: todo complete <id>")
                return
            }
            completeTodo(parseInt(args[2]))
        },
        "delete" => {
            if args.length < 3 {
                println("Usage: todo delete <id>")
                return
            }
            deleteTodo(parseInt(args[2]))
        },
        "help" => printHelp(),
        _ => {
            println("Unknown command: ${command}")
            printHelp()
        }
    }
}
```

---

## Tutorial 12: Building a Web Server

### Simple HTTP Server

```vj
import { Server, Request, Response } from "std.http"

func handleRoot(req: Request, res: Response) {
    res.html("<h1>Welcome to VJ Web Server!</h1>")
}

func handleApi(req: Request, res: Response) {
    res.json({ message: "Hello from API", timestamp: now() })
}

func main() {
    let server = Server.new()
    
    server.get("/", handleRoot)
    server.get("/api", handleApi)
    
    println("Server running on http://localhost:8080")
    server.listen(8080)
}
```

### REST API

```vj
import { Server, Request, Response } from "std.http"
import { parse, stringify } from "std.json"

struct User {
    id: int
    name: string
    email: string
}

mut users: [User] = []
mut nextId = 1

func getUsers(req: Request, res: Response) {
    res.json(users)
}

func getUser(req: Request, res: Response) {
    let id = parseInt(req.params["id"])
    
    for user in users {
        if user.id == id {
            res.json(user)
            return
        }
    }
    
    res.status(404).json({ error: "User not found" })
}

func createUser(req: Request, res: Response) {
    let body = parse<{ name: string, email: string }>(req.body)
    
    let user = User {
        id: nextId++,
        name: body.name,
        email: body.email
    }
    
    users.push(user)
    res.status(201).json(user)
}

func main() {
    let server = Server.new()
    
    server.get("/users", getUsers)
    server.get("/users/:id", getUser)
    server.post("/users", createUser)
    
    println("API server running on http://localhost:8080")
    server.listen(8080)
}
```

### Middleware

```vj
import { Server, Request, Response, Next } from "std.http"

func logger(req: Request, res: Response, next: Next) {
    let start = now()
    next()
    let duration = now() - start
    println("${req.method} ${req.path} - ${res.statusCode} (${duration}ms)")
}

func cors(req: Request, res: Response, next: Next) {
    res.header("Access-Control-Allow-Origin", "*")
    res.header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE")
    next()
}

func auth(req: Request, res: Response, next: Next) {
    let token = req.headers["Authorization"]
    
    if token == null {
        res.status(401).json({ error: "Unauthorized" })
        return
    }
    
    // Validate token...
    next()
}

func main() {
    let server = Server.new()
    
    // Global middleware
    server.use(logger)
    server.use(cors)
    
    // Protected routes
    server.get("/api/private", auth, handlePrivate)
    
    server.listen(8080)
}
```

---

## Next Steps

Congratulations on completing the tutorials! Here are some suggestions for further learning:

1. **Explore the Standard Library** - Read the [API Documentation](../reference/api-reference.md)
2. **Build Real Projects** - Practice with larger applications
3. **Contribute** - Check out [CONTRIBUTING.md](../CONTRIBUTING.md)
4. **Join the Community** - Discord, forums, and mailing lists

### Additional Resources

- [Language Reference](../reference/language-reference.md) - Complete syntax reference
- [Performance Guide](../performance/performance-guide.md) - Optimization tips
- [FAQ](FAQ.md) - Common questions answered
- [Examples](../../examples/) - More code examples

---

*Happy coding with VJ Language!*
