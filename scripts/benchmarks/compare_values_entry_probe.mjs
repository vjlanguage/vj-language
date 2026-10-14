import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { resolve } from 'node:path';

const [original, candidate] = process.argv.slice(2);
assert(original && candidate, 'Usage: node compare_values_entry_probe.mjs ORIGINAL_TEST_VM CANDIDATE_TEST_VM');
const paths = [resolve(original), resolve(candidate)];
const env = { ...process.env };
for (const key of Object.keys(env)) {
    if (key.includes('TRACE') || key.endsWith('_COST_GATE')) delete env[key];
}
env.VJ_VM_TEST_FILTER = 'vm_compiled_child_values_avoid_temporary_cpp_allocation';
env.VJ_VM_VALUES_ENTRY_PROBE = '1';
const arities = ['0', '1', '7', '64'];
const median = values => [...values].sort((a, b) => a - b)[Math.floor(values.length / 2)];
const ratios = Object.fromEntries(arities.map(arity => [arity, []]));
for (let pair = 0; pair < 5; pair++) {
    const elapsed = [];
    for (let order = 0; order < 2; order++) {
        const mode = (pair + order) % 2;
        const run = spawnSync(paths[mode], [], {
            env, encoding: 'utf8', timeout: 60000, maxBuffer: 4 * 1024 * 1024,
        });
        assert.equal(run.status, 0, `${paths[mode]}: ${run.error ?? ''}\n${run.stdout}\n${run.stderr}`);
        assert.match(run.stdout, /Tests passed: 1\/1/);
        const rows = Object.fromEntries(arities.map(arity => [arity, []]));
        for (const match of run.stdout.matchAll(
            /values-entry-probe arity=(\d+) round=\d+ raw_ms=[\d.]+ entry_ms=([\d.]+)/g)) {
            assert(rows[match[1]], `Unexpected arity ${match[1]}`);
            rows[match[1]].push(Number(match[2]));
        }
        elapsed[mode] = {};
        for (const arity of arities) {
            assert.equal(rows[arity].length, 5, `Missing probe rows for ${arity}`);
            assert(rows[arity].every(value => Number.isFinite(value) && value > 0));
            elapsed[mode][arity] = median(rows[arity]);
        }
    }
    for (const arity of arities) ratios[arity].push(elapsed[1][arity] / elapsed[0][arity]);
    console.log(JSON.stringify({ pair, original: elapsed[0], candidate: elapsed[1] }));
}
const medians = Object.fromEntries(arities.map(arity => [arity, median(ratios[arity])]));
console.log(JSON.stringify({ ratios, medians }));
// A local boundary-cost gate, not an end-to-end throughput claim.
for (const arity of arities) assert(medians[arity] < 0.95,
    `Arity ${arity}: candidate/original ${medians[arity]} must be below 0.95`);
