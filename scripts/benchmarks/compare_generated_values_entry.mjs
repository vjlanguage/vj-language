import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { resolve } from 'node:path';

const [original, specialized] = process.argv.slice(2);
assert(original && specialized,
    'Usage: node compare_generated_values_entry.mjs ORIGINAL_TEST_VM SPECIALIZED_TEST_VM');
const paths = [resolve(original), resolve(specialized)];
const env = { ...process.env };
for (const key of Object.keys(env)) {
    if (key.includes('TRACE') || key.endsWith('_COST_GATE')) delete env[key];
}
env.VJ_VM_TEST_FILTER = 'vm_mid_tier_executes_guarded_dynamic_call';
env.VJ_VM_GENERATED_VALUES_ENTRY_PROBE = '1';
const rows = [];
for (let pair = 0; pair < 11; pair++) {
    const elapsed = [];
    for (let order = 0; order < 2; order++) {
        const mode = (pair + order) % 2;
        const run = spawnSync(paths[mode], [], {
            env, encoding: 'utf8', timeout: 60000, maxBuffer: 4 * 1024 * 1024,
        });
        assert.equal(run.status, 0, `${paths[mode]}: ${run.error ?? ''}\n${run.stdout}\n${run.stderr}`);
        assert.match(run.stdout, /Tests passed: 1\/1/);
        const matches = [...run.stdout.matchAll(
            /generated-values-entry calls=100000 elapsed_ms=([\d.]+)/g)];
        assert.equal(matches.length, 1, 'Expected exactly one generated entry observation');
        elapsed[mode] = Number(matches[0][1]);
        assert(Number.isFinite(elapsed[mode]) && elapsed[mode] > 0);
    }
    const row = { pair, originalMs: elapsed[0], specializedMs: elapsed[1],
        ratio: elapsed[1] / elapsed[0] };
    rows.push(row);
    console.log(JSON.stringify(row));
}
const sorted = rows.map(row => row.ratio).sort((a, b) => a - b);
// Attribution only: no noisy elapsed threshold is a product completion gate.
console.log(JSON.stringify({ medianRatio: sorted[5], minimumRatio: sorted[0], maximumRatio: sorted[10] }));
