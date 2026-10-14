const { performance } = require("node:perf_hooks");

const mode = process.argv[2];
let result = 0;
const start = performance.now();

if (mode === "hot") {
  function hotValue() {
    return 73;
  }

  for (let i = 0; i <= 250000; i += 1) {
    result = hotValue();
  }
} else if (mode === "cold") {
  result = 73;
} else {
  process.exitCode = 2;
  throw new Error("expected cold or hot workload");
}

console.log(JSON.stringify({
  result,
  workload_ms: performance.now() - start,
  rss_bytes: process.memoryUsage().rss,
  heap_used_bytes: process.memoryUsage().heapUsed,
}));
