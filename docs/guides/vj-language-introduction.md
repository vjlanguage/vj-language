# VJ Language Introduction and Gradual Typing

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Audience:** developers installing VJ for servers, games, tools, and native
products.  
**Owner task:** `VJLANG-LT-041.1`

## What VJ is

VJ is a gradual, general-purpose scripting language for servers, games, desktop
apps, compiler tools, automation, and performance-sensitive native products.
Web frameworks are one possible use, not the language identity.

Run programs with the public CLI:

```bash
vj run hello.vj
vj build hello.vj --emit exe -o hello
```

Source-checkout builds use `$VJ_ARTIFACT_ROOT/bin/vj`. Portable releases use the
unpacked bundle `bin/vj` (see Stage Five clean-install evidence).

## First program

```vj
func main() -> int {
    println("hello from vj")
    return 0
}

main()
```

Naming: VJ-facing source uses `camelCase` for functions/variables/modules and
`PascalCase` for types. Do not introduce new `snake_case` public VJ APIs.

## Gradual typing

VJ lets you start with inference and add types where they earn their keep.

```vj
import string from "std.string"

func add(a: int, b: int) -> int {
    return a + b
}

func greet(name: string) -> string {
    return "hi " + name
}

func main() -> int {
    let sum = add(2, 3)
    let message = greet("vj")
    println(message + " sum=" + string.str(sum))
    return 0
}

main()
```

Rules of thumb:

1. Prefer concrete types on public APIs and module exports.
2. Keep `any` at deliberate boundaries; narrow before use.
3. Typed errors and resource APIs fail closed — do not invent silent success.

## Where to go next

- Language reference: [`../reference/language-reference.md`](../reference/language-reference.md)
- Product tutorials: [`vj-product-tutorials.md`](vj-product-tutorials.md)
- Runtime boundaries: [`vj-runtime-boundaries.md`](vj-runtime-boundaries.md)
