import test from 'node:test';
import assert from 'node:assert/strict';
import http from 'node:http';
import { mkdtempSync, readFileSync, writeFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { once } from 'node:events';
import { acquire } from './d14k_profile_client.mjs';

async function fixture(handler, run) {
    const output = mkdtempSync(join(tmpdir(), 'd14k-client-test-'));
    const server = http.createServer(handler);
    server.listen(0, '127.0.0.1');
    await once(server, 'listening');
    try { await run({ port: server.address().port, output, repetitions: 3,
        concurrency: 2, cases: [{ path: '/ok', status: 200, body: { value: 1 } },
            { path: '/missing', status: 404, body: { error: 'missing' } }],
        requiredHeaders: { 'content-type': 'application/json' } }); }
    finally { server.closeAllConnections(); await new Promise(resolve => server.close(resolve));
        rmSync(output, { recursive: true }); }
}

test('counts every oracle response including specified errors', async () => {
    await fixture((req, res) => {
        res.setHeader('content-type', 'application/json');
        res.setHeader('x-request-id', 'test-identity');
        res.statusCode = req.url === '/ok' ? 200 : 404;
        res.end(JSON.stringify(req.url === '/ok' ? { value: 1 } : { error: 'missing' }));
    }, async config => {
        await acquire(config);
        const result = JSON.parse(readFileSync(join(config.output, 'result.json')));
        assert.equal(result.passed, true);
        assert.deepEqual(result.counts, [3, 3]);
        assert.equal(result.validatedResponses, 6);
        assert(result.phaseElapsedNanoseconds > 0);
        const lines = readFileSync(join(config.output, 'requests.jsonl'), 'utf8').trim().split('\n');
        assert.equal(lines.length, 6);
        assert(lines.map(JSON.parse).every(item => item.validated && item.completedEpochMs >= item.startedEpochMs));
        assert(lines.map(JSON.parse).every(item => item.latencyNanoseconds >= 0 &&
            BigInt(item.completedMonotonicNanoseconds) - BigInt(item.startedMonotonicNanoseconds) === BigInt(item.latencyNanoseconds)));
    });
});

test('wrong response content cannot publish a passing capture', async () => {
    await fixture((req, res) => {
        res.setHeader('content-type', 'application/json');
        res.setHeader('x-request-id', 'test-identity');
        res.end('{"wrong":true}');
    }, async config => {
        await assert.rejects(acquire(config));
        const result = JSON.parse(readFileSync(join(config.output, 'result.json')));
        assert.equal(result.passed, false);
        assert.equal(result.validatedResponses, 0);
        assert(readFileSync(join(config.output, 'failed-0.bytes')).length > 0);
    });
});

test('transport failure retains failed request evidence', async () => {
    await fixture((req, res) => req.socket.destroy(), async config => {
        await assert.rejects(acquire(config));
        assert.equal(JSON.parse(readFileSync(join(config.output, 'result.json'))).passed, false);
        const lines = readFileSync(join(config.output, 'requests.jsonl'), 'utf8').trim().split('\n');
        assert(lines.map(JSON.parse).every(item => item.validated === false));
    });
});

test('timeline open failure produces failed result without an unhandled error', async () => {
    await fixture((req, res) => res.end('{}'), async config => {
        writeFileSync(join(config.output, 'requests.jsonl'), 'existing evidence');
        await assert.rejects(acquire(config));
        assert.equal(JSON.parse(readFileSync(join(config.output, 'result.json'))).passed, false);
        assert.equal(readFileSync(join(config.output, 'requests.jsonl'), 'utf8'), 'existing evidence');
    });
});
