# VJ Code Block Test

<!-- VJ-DOC-SCOPE: component-snapshot; reviewed 2026-10-02 -->
> **Applicability:** Component snapshot. The retained body describes this component at its recorded scope; commands, examples, versions, and feature lists have not been requalified for the current language direction. It is not a current release or language-support promise.
> Use the [accepted product direction](../../docs/design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../../docs/design/vj-current-state-2026-10-02.md) for current entry points.

This is a test to verify VJ syntax highlighting in Markdown.

## Example 1: Basic Function

```vj
func main() {
    let name = "World"
    println("Hello, " + name + "!")
}
```

## Example 2: Struct with Methods

```vj
struct Point {
    x: float;
    y: float;
}

impl Point {
    func distance(other: Point) -> float {
        let dx = this.x - other.x
        let dy = this.y - other.y
        return sqrt(dx * dx + dy * dy)
    }
}
```

## Example 3: Pattern Matching

```vj
enum Status {
    Active,
    Paused,
    Stopped
}

match status {
    Status::Active => println("Running"),
    Status::Paused => println("Paused"),
    Status::Stopped => println("Done"),
}
```

## Example 4: Interface Implementation

```vj
interface Drawable {
    func draw() -> void;
}

struct Circle {
    radius: float;
}

impl Drawable for Circle {
    func draw() {
        println("Drawing circle with radius: " + str(this.radius))
    }
}
```

The syntax highlighting should work in all code blocks marked with `vj`.
