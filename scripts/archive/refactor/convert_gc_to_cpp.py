#!/usr/bin/env python3
"""One-shot converter: src/runtime/gc.c -> src/runtime/gc.cpp (Day 56 migration)."""
from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
src = (ROOT / "src/runtime/gc.c").read_text()

header = '''/**
 * @file gc.cpp
 * @brief Garbage Collector implementation (C++20 migration, Day 56)
 *
 * Production build still uses gc.c until Week 12 validation completes.
 * Gate: zig build test-cpp20-runtime -Dcpp20_runtime=true
 */

extern "C" {
#include "vj/gc.hpp"
#include "vj/memory.hpp"
}

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <span>

namespace vj::gc {

inline void mark_root_locations(GC* gc, std::span<GCObject* const> roots) {
    for (GCObject* const obj : roots) {
        if (obj) {
            gc_mark_object(gc, obj);
        }
    }
}

inline void mark_registered_roots(GC* gc) {
    for (GCRoot* root = gc->roots; root; root = root->next) {
        if (root->location && *root->location) {
            gc_mark_object(gc, *root->location);
        }
    }
}

} // namespace vj::gc

'''

prefix = "// ============================================================================\n// Constants and Defaults"
if prefix not in src:
    raise SystemExit("unexpected gc.c layout")

body = src.split(prefix, 1)[1]
body = body.replace(
    '#include "vj/gc.hpp"\n'
    '#include "vj/memory.hpp"\n'
    '#include <stdlib.h>\n'
    '#include <string.h>\n'
    '#include <stdio.h>\n'
    '#include <stdarg.h>\n'
    '#include <assert.h>\n'
    '#include <time.h>\n',
    "",
    1,
)

body = body.replace("NULL", "nullptr")

old_mark_roots = """static void gc_mark_roots(GC* gc) {
    // Mark all roots
    GCRoot* root = gc->roots;
    while (root) {
        if (root->location && *root->location) {
            gc_mark_object(gc, *root->location);
        }
        root = root->next;
    }
    
    // Trace all references from marked objects
    gc_trace_references(gc);
}"""

new_mark_roots = """static void gc_mark_roots(GC* gc) {
    vj::gc::mark_registered_roots(gc);
    gc_trace_references(gc);
}"""

old_step_mark_roots = """static bool gc_step_mark_roots(GC* gc) {
    // Mark all root objects and push to gray stack
    GCRoot* root = gc->roots;
    while (root) {
        if (root->location && *root->location) {
            gc_mark_object(gc, *root->location);
        }
        root = root->next;
    }
    
    // Move to incremental marking phase
    gc->phase = GC_PHASE_MARK;
    return true; // More work to do
}"""

new_step_mark_roots = """static bool gc_step_mark_roots(GC* gc) {
    vj::gc::mark_registered_roots(gc);
    gc->phase = GC_PHASE_MARK;
    return true;
}"""

if old_mark_roots not in body:
    raise SystemExit("gc_mark_roots block not found")
if old_step_mark_roots not in body:
    raise SystemExit("gc_step_mark_roots block not found")

body = body.replace(old_mark_roots, new_mark_roots)
body = body.replace(old_step_mark_roots, new_step_mark_roots)

out = header + prefix + body
(ROOT / "src/runtime/gc.cpp").write_text(out)
print(f"wrote src/runtime/gc.cpp ({len(out.splitlines())} lines)")
