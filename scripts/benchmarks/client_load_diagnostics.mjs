import { monitorEventLoopDelay, performance, PerformanceObserver } from "node:perf_hooks";

const percentile = (sorted, fraction) => sorted.length
  ? sorted[Math.min(sorted.length - 1, Math.floor(sorted.length * fraction))] : null;

// Instrumented acquisition only. Never use these observations to subtract
// client stalls from latency or to replace an uninstrumented product score.
export class ClientLoadDiagnostics {
  constructor({ windowMs = 100, maxWindows = 2000, maxGcEvents = 10000,
    maxWindowSamples = 100000, captureRequestSpans = false, maxRequestSpans = 100000 } = {}) {
    for (const value of [windowMs, maxWindows, maxGcEvents, maxWindowSamples])
      if (!Number.isSafeInteger(value) || value <= 0) throw new Error("Invalid client diagnostic bound");
    this.started = performance.now();
    if (typeof captureRequestSpans !== "boolean" || !Number.isSafeInteger(maxRequestSpans)
      || maxRequestSpans <= 0) throw new Error("Invalid request diagnostic bound");
    this.captureRequestSpans = captureRequestSpans;
    this.maxRequestSpans = maxRequestSpans;
    this.requestSpans = [];
    this.droppedRequestSpans = 0;
    this.previousTime = this.started;
    this.cpuStart = process.cpuUsage();
    this.previousCpu = this.cpuStart;
    this.previousUtilization = performance.eventLoopUtilization();
    this.maxWindows = maxWindows;
    this.maxGcEvents = maxGcEvents;
    this.maxWindowSamples = maxWindowSamples;
    this.windows = [];
    this.gcEvents = [];
    this.latencies = [];
    this.totalResponses = 0;
    this.windowResponses = 0;
    this.droppedLatencySamples = 0;
    this.droppedWindows = 0;
    this.droppedGcEvents = 0;
    this.summary = null;
    this.histogram = monitorEventLoopDelay({ resolution: 1 });
    this.observer = new PerformanceObserver(list => this.collectGc(list.getEntries()));
    this.observer.observe({ entryTypes: ["gc"] });
    this.histogram.enable();
    this.timer = setInterval(() => this.flush(performance.now()), windowMs);
    this.timer.unref();
  }

  collectGc(entries, stopped = Infinity) {
    for (const entry of entries) {
      if (entry.startTime < this.started || entry.startTime > stopped) continue;
      if (this.gcEvents.length >= this.maxGcEvents) { this.droppedGcEvents++; continue; }
      this.gcEvents.push({ offsetMs: entry.startTime - this.started,
        durationMs: entry.duration, kind: entry.detail.kind, flags: entry.detail.flags });
    }
  }

  record(latencyMs, span = null) {
    if (this.summary) throw new Error("Client diagnostics already stopped");
    if (!Number.isFinite(latencyMs) || latencyMs < 0) throw new Error("Invalid diagnostic latency");
    if (this.captureRequestSpans) {
      if (!span || !Number.isSafeInteger(span.index) || span.index < 0 || typeof span.path !== "string"
        || typeof span.startNs !== "bigint" || typeof span.endNs !== "bigint"
        || span.startNs < 0n || span.endNs < span.startNs
        || Number(span.endNs - span.startNs) / 1e6 !== latencyMs)
        throw new Error("Invalid diagnostic request span");
      if (this.requestSpans.length < this.maxRequestSpans) this.requestSpans.push({
        index: span.index, path: span.path, startNs: span.startNs.toString(),
        endNs: span.endNs.toString(), latencyMs,
      });
      else this.droppedRequestSpans++;
    }
    if (this.latencies.length < this.maxWindowSamples) this.latencies.push(latencyMs);
    else this.droppedLatencySamples++;
    this.windowResponses++;
    this.totalResponses++;
  }

  flush(stopped) {
    const cpu = process.cpuUsage();
    const utilization = performance.eventLoopUtilization();
    const delta = performance.eventLoopUtilization(utilization, this.previousUtilization);
    const sorted = this.latencies.sort((a, b) => a - b);
    const row = { startOffsetMs: this.previousTime - this.started,
      endOffsetMs: stopped - this.started, completedResponses: this.windowResponses,
      latencySamples: sorted.length,
      latencyMs: { p50: percentile(sorted, 0.5), p95: percentile(sorted, 0.95),
        p99: percentile(sorted, 0.99), max: sorted.at(-1) ?? null },
      clientCpuMs: { user: (cpu.user - this.previousCpu.user) / 1000,
        system: (cpu.system - this.previousCpu.system) / 1000 },
      eventLoop: { utilization: delta.utilization, activeMs: delta.active, idleMs: delta.idle,
        delaySamples: this.histogram.count,
        delayP99Ms: this.histogram.count ? this.histogram.percentile(99) / 1e6 : null,
        delayMaxMs: this.histogram.count ? this.histogram.max / 1e6 : null } };
    if (this.windows.length < this.maxWindows) this.windows.push(row);
    else this.droppedWindows++;
    this.latencies = [];
    this.windowResponses = 0;
    this.histogram.reset();
    this.previousTime = stopped;
    this.previousCpu = cpu;
    this.previousUtilization = utilization;
  }

  stop() {
    if (this.summary) return this.summary;
    const stopped = performance.now();
    clearInterval(this.timer);
    this.collectGc(this.observer.takeRecords(), stopped);
    this.observer.disconnect();
    this.flush(stopped);
    this.histogram.disable();
    const cpu = process.cpuUsage(this.cpuStart);
    this.summary = { schema: "vj.client-load-diagnostics.v1", instrumented: true,
      scope: "Load-generator process during sustained load; not server CPU or corrected latency",
      durationMs: stopped - this.started, completedResponses: this.totalResponses,
      clientCpuMs: { user: cpu.user / 1000, system: cpu.system / 1000 },
      droppedWindows: this.droppedWindows, droppedGcEvents: this.droppedGcEvents,
      droppedLatencySamples: this.droppedLatencySamples,
      requestSpanClock: this.captureRequestSpans ? "process.hrtime.bigint" : null,
      droppedRequestSpans: this.droppedRequestSpans,
      requestSpans: this.requestSpans,
      windows: this.windows, gcEvents: this.gcEvents };
    return this.summary;
  }
}
