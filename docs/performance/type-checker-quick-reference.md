# Type Checker Performance - Quick Reference

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

## For Developers Using the Type Checker

### Basic Usage (No Changes Required)

The type checker automatically uses all optimizations. No code changes needed:

```c
TypeChecker checker;
type_checker_init(&checker, types, symbols, arena);

// Use as normal - caching happens automatically
Type* expr_type = type_check_expr(&checker, my_expr);

type_checker_destroy(&checker);
```

### Monitoring Performance

Print statistics after type checking:

```c
// After type checking is complete
type_checker_print_stats(&checker);
```

Example output:
```
=== Type Checker Performance Statistics ===
Total checks: 15234
Fast path hits: 8123 (53.3%)
Cache hits: 5432 (35.7%)
Cache misses: 1679 (11.0%)
...
```

### When to Clear Caches

Clear caches between independent compilation units:

```c
// After compiling one file, before starting next
type_checker_clear_caches(&checker);
```

Or reuse the same checker:

```c
// Reset for new compilation
type_checker_reset(&checker);  // Clears caches automatically
```

### Custom Cache Sizes (Advanced)

Modify cache sizes before initialization (in type_checker_init):

```c
// For embedded systems (reduce memory)
checker->type_cache_capacity = 32;
checker->expr_cache_capacity = 64;

// For large projects (increase cache)
checker->type_cache_capacity = 512;
checker->expr_cache_capacity = 1024;
```

## Performance Tips

### ✅ What Works Well

1. **Repeated type checks** - Automatically cached
2. **Complex types** - Structs, functions, unions benefit most
3. **Loop expressions** - Expression memoization shines here
4. **Large codebases** - More opportunities for cache hits

### ⚠️ What Doesn't Help

1. **One-time checks** - No benefit from caching
2. **Primitive-only code** - Fast path already optimal
3. **Unique expressions** - Each expression checked once anyway

### 🔧 Troubleshooting

**Low cache hit rate (<50%)**:
- Check if expressions are truly repeated
- Consider increasing cache size
- Review code structure (may have many unique expressions)

**High memory usage**:
- Reduce cache sizes
- Clear caches more frequently
- Check for memory leaks elsewhere

**Slow compilation despite caching**:
- Profile to find actual bottleneck
- May need to optimize other components
- Check symbol table performance

## API Reference

### Initialization
```c
bool type_checker_init(TypeChecker* checker, TypeContext* types, 
                       SymbolTable* symbols, Arena* arena);
```

### Type Checking (Cached)
```c
bool type_checker_types_compatible_cached(TypeChecker* checker,
                                          const Type* type1, 
                                          const Type* type2);
```

### Statistics
```c
const TypeCheckerStats* type_checker_get_stats(const TypeChecker* checker);
void type_checker_print_stats(const TypeChecker* checker);
```

### Cache Management
```c
void type_checker_clear_caches(TypeChecker* checker);
void type_checker_reset(TypeChecker* checker);
```

## Interpreting Statistics

### Good Performance Indicators
- Fast path hits: **>50%** of total checks
- Cache hit rate: **>70%** 
- Expression cache hits: **>40%**

### Excellent Performance
- Fast path hits: **>60%**
- Cache hit rate: **>80%**
- Expression cache hits: **>60%**

### Needs Investigation
- Fast path hits: **<40%**
- Cache hit rate: **<50%**
- High cache evictions

## Command Line Usage

Enable statistics output:
```bash
vjc compile program.vj --type-check-stats
```

Adjust cache sizes:
```bash
vjc compile program.vj --type-cache-size=512 --expr-cache-size=1024
```

## Related Documentation

- [Type Checker Optimizations](type-checker-optimizations.md) - Complete guide
- [Architecture](../design/architecture.md) - System design
- [Type System](../guides/type-system.md) - Type system specification

## Common Questions

**Q: Do I need to change my code?**  
A: No, optimizations are automatic.

**Q: How much memory do caches use?**  
A: ~64 KB at maximum (negligible).

**Q: Can I disable caching?**  
A: Yes, set cache capacities to 0 in init.

**Q: Is it thread-safe?**  
A: No, each thread needs its own TypeChecker.

**Q: Does it work with incremental compilation?**  
A: Not yet, but planned for future.

## Quick Checklist

- [x] Initialize type checker normally
- [x] Use type checking functions as usual
- [x] Print stats to monitor performance
- [x] Clear caches between files (optional)
- [x] Tune cache sizes if needed (rare)

---

**Last Updated**: January 13, 2026  
**For More Info**: See [type-checker-optimizations.md](type-checker-optimizations.md)
