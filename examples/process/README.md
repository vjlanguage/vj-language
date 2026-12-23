# Child-process examples

These examples use the typed `std.process` API in the selected C++ product.

```bash
vj run examples/process/oneShotExchange.vj
vj run examples/process/cancelAndEof.vj
```

Both commands exit 0 on success. `oneShotExchange.vj` writes bytes, closes stdin, reads stdout, waits for exit, and closes the handle. `cancelAndEof.vj` distinguishes EOF from a byte chunk, then closes a second child while its stdout read is pending. Awaiting that cancelled read would raise `awaited Task was cancelled`.

See the [`std.process` reference](../../docs/reference/vj-process-api.md) for the complete API and limits.
