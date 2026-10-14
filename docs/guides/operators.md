# Operator Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

> Complete reference for all VJ operators, their precedence, and associativity.

## Precedence Table

Operators are listed from highest precedence (binds tightest) to lowest.

| Prec | Category | Operators | Associativity |
|------|----------|-----------|---------------|
| 1 | Grouping / Access | `()` `[]` `.` `::` | Left-to-right |
| 2 | Unary | `!` `~` `++` `--` `-` (prefix) | Right-to-left |
| 3 | Exponentiation | `**` | Right-to-left |
| 4 | Multiplicative | `*` `/` `%` | Left-to-right |
| 5 | Additive | `+` `-` | Left-to-right |
| 6 | Shift | `<<` `>>` | Left-to-right |
| 7 | Relational | `<` `<=` `>` `>=` | Left-to-right |
| 8 | Equality | `==` `!=` | Left-to-right |
| 9 | Bitwise AND | `&` | Left-to-right |
| 10 | Bitwise XOR | `^` | Left-to-right |
| 11 | Bitwise OR | `\|` | Left-to-right |
| 12 | Logical AND | `&&` | Left-to-right |
| 13 | Logical OR | `\|\|` | Left-to-right |
| 14 | Ternary | `? :` | Right-to-left |
| 15 | Assignment | `=` `+=` `-=` `*=` `/=` `%=` `<<=` `>>=` `&=` `\|=` `^=` | Right-to-left |

---

## Arithmetic Operators

```vj
let a = 10 + 3     // 13    addition
let b = 10 - 3     // 7     subtraction
let c = 10 * 3     // 30    multiplication
let d = 10 / 3     // 3     integer division
let e = 10 % 3     // 1     modulo (remainder)
let f = 2 ** 8     // 256   exponentiation
```

Division by zero throws an exception that can be caught with `try`/`catch`.

---

## Comparison Operators

```vj
let eq  = a == b    // equal
let neq = a != b    // not equal
let lt  = a < b     // less than
let le  = a <= b    // less than or equal
let gt  = a > b     // greater than
let ge  = a >= b    // greater than or equal
```

All comparison operators return `bool`.

---

## Logical Operators

```vj
let and_result = true && false   // false (short-circuit AND)
let or_result  = true || false   // true  (short-circuit OR)
let not_result = !true           // false (logical NOT)
```

`&&` and `||` short-circuit: the right operand is not evaluated if the left determines the result.

---

## Bitwise Operators

```vj
let bw_and = 0b1100 & 0b1010    // 0b1000 (8)
let bw_or  = 0b1100 | 0b1010    // 0b1110 (14)
let bw_xor = 0b1100 ^ 0b1010    // 0b0110 (6)
let bw_not = ~0b1100             // bitwise complement
let lshift = 1 << 4              // 16
let rshift = 16 >> 2             // 4
```

---

## Unary Operators

```vj
let neg = -x        // arithmetic negation
let not = !flag     // logical negation
let inv = ~bits     // bitwise complement
```

### Increment / Decrement

```vj
let mut i = 0
i++                 // post-increment
i--                 // post-decrement
```

---

## Assignment Operators

```vj
let mut x = 10
x = 20        // simple assignment
x += 5        // x = x + 5
x -= 3        // x = x - 3
x *= 2        // x = x * 2
x /= 4        // x = x / 4
x %= 3        // x = x % 3
x <<= 1       // x = x << 1
x >>= 1       // x = x >> 1
x &= 0xFF     // x = x & 0xFF
x |= 0x01     // x = x | 0x01
x ^= 0x0F     // x = x ^ 0x0F
```

---

## Ternary Operator

```vj
let result = condition ? value_if_true : value_if_false
let abs_x = x >= 0 ? x : -x
```

---

## Access Operators

```vj
point.x              // member access
array[0]             // index access
Color::Red           // scope resolution (enum variant, module member)
```

---

## Range Operators

Used in `for` loops and pattern matching:

```vj
0..10       // exclusive range: 0, 1, 2, ..., 9
0..=10      // inclusive range: 0, 1, 2, ..., 10
```

```vj
for i in 0..5 {
    print(i)    // 0, 1, 2, 3, 4
}

match score {
    0..=59 => print("F"),
    60..=69 => print("D"),
    70..=79 => print("C"),
    80..=89 => print("B"),
    90..=100 => print("A"),
    _ => print("Invalid"),
}
```

---

## Operator Overloading

Structs can define custom operator behavior:

```vj
struct Vec2 {
    x: float,
    y: float,

    operator +(self, other: Vec2) -> Vec2 {
        return Vec2 { x: self.x + other.x, y: self.y + other.y }
    }

    operator -(self, other: Vec2) -> Vec2 {
        return Vec2 { x: self.x - other.x, y: self.y - other.y }
    }

    operator *(self, scalar: float) -> Vec2 {
        return Vec2 { x: self.x * scalar, y: self.y * scalar }
    }

    operator ==(self, other: Vec2) -> bool {
        return self.x == other.x && self.y == other.y
    }
}

fn main() {
    let a = Vec2 { x: 1.0, y: 2.0 }
    let b = Vec2 { x: 3.0, y: 4.0 }
    let c = a + b                       // Vec2 { x: 4.0, y: 6.0 }
    let d = a * 2.0                     // Vec2 { x: 2.0, y: 4.0 }
    let eq = a == b                     // false
}
```

Overloadable operators: `+`, `-`, `*`, `/`, `%`, `==`, `!=`, `<`, `>`, `<=`, `>=`, `[]`.
