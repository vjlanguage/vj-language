export function quantile(sortedValues, probability) {
  if (!Array.isArray(sortedValues) || sortedValues.length === 0) {
    throw new Error("quantile requires at least one value");
  }
  if (!(probability >= 0 && probability <= 1)) throw new Error("probability must be between 0 and 1");
  const rank = (sortedValues.length - 1) * probability;
  const lower = Math.floor(rank);
  const upper = Math.ceil(rank);
  const fraction = rank - lower;
  return sortedValues[lower] + (sortedValues[upper] - sortedValues[lower]) * fraction;
}

function numericSamples(samples) {
  if (!Array.isArray(samples)) throw new TypeError("samples must be an array");
  return samples.filter(value => typeof value === "number" && Number.isFinite(value)).sort((a, b) => a - b);
}

function createRandom(seed) {
  let state = (Number(seed) >>> 0) || 0x6d2b79f5;
  return () => {
    state += 0x6d2b79f5;
    let value = state;
    value = Math.imul(value ^ (value >>> 15), value | 1);
    value ^= value + Math.imul(value ^ (value >>> 7), value | 61);
    return ((value ^ (value >>> 14)) >>> 0) / 4294967296;
  };
}

function percentileInterval(values) {
  const sorted = [...values].sort((a, b) => a - b);
  return { low: quantile(sorted, 0.025), high: quantile(sorted, 0.975) };
}

function summarize(values, { seed = 20260927, bootstrapSamples = 10_000 } = {}) {
  const sorted = numericSamples(values);
  if (!sorted.length) return { n: 0, min: null, q1: null, median: null, q3: null, max: null, iqr: null, confidence95: null, bootstrapSamples: 0, seed };
  if (!Number.isInteger(bootstrapSamples) || bootstrapSamples < 1) throw new Error("bootstrapSamples must be a positive integer");
  const median = quantile(sorted, 0.5);
  const random = createRandom(seed);
  const bootstrapped = new Array(bootstrapSamples);
  for (let sample = 0; sample < bootstrapSamples; sample += 1) {
    const resample = new Array(sorted.length);
    for (let index = 0; index < sorted.length; index += 1) {
      resample[index] = sorted[Math.floor(random() * sorted.length)];
    }
    resample.sort((a, b) => a - b);
    bootstrapped[sample] = quantile(resample, 0.5);
  }
  const q1 = quantile(sorted, 0.25);
  const q3 = quantile(sorted, 0.75);
  return {
    n: sorted.length, min: sorted[0], q1, median, q3, max: sorted.at(-1), iqr: q3 - q1,
    confidence95: percentileInterval(bootstrapped), bootstrapSamples, seed,
  };
}

export function summarizeSamples(samples, options) {
  return summarize(samples, options);
}

export function summarizePairedRatio(numerators, denominators, options) {
  if (!Array.isArray(numerators) || !Array.isArray(denominators) || numerators.length !== denominators.length) {
    throw new Error("paired ratio requires the same number of samples");
  }
  const ratios = [];
  for (let index = 0; index < numerators.length; index += 1) {
    const numerator = numerators[index];
    const denominator = denominators[index];
    if (typeof numerator !== "number" || !Number.isFinite(numerator) ||
        typeof denominator !== "number" || !Number.isFinite(denominator)) continue;
    if (denominator === 0) continue;
    ratios.push(numerator / denominator);
  }
  return summarize(ratios, options);
}
