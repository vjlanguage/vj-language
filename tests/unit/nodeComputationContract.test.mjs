import assert from 'node:assert/strict';
import { once } from 'node:events';
import http from 'node:http';
import { setTimeout as delay } from 'node:timers/promises';
import test from 'node:test';
import { createRuntime, encodeJson, parseLimit, total } from '../../benchmarks/http/nodeComputeCancellationServer.mjs';

test('integer token admission matches the checked Integer branch', () => {
    for (const raw of ['0', '-0', '1000', ' \t1000000000\r\n']) {
        assert.equal(parseLimit(raw), raw === '-0' ? 0 : Number(raw));
    }
    for (const raw of ['-1', '1000000001', '1.0', '1e3', '01', 'true', '[]', '{}', '\u00a01000', 'NaN']) {
        assert.equal(parseLimit(raw), null, raw);
    }
});

test('integer JSON output preserves values beyond Number precision', () => {
    assert.equal(encodeJson(499999999500000000n), '499999999500000000');
    assert.equal(encodeJson({ status: 'ok' }), '{"status":"ok"}');
});

test('the ordinary iterative computation remains cancellable', async () => {
    assert.equal(await total(1000, new AbortController().signal), 499500n);
    await assert.rejects(total(1000, AbortSignal.abort()), /aborted/);
});

test('shutdown preserves active work past the former forced-exit timer', { timeout: 10000 }, async (t) => {
    const events = [];
    const runtime = createRuntime({ trace: (event) => events.push(event), output: () => {} });
    runtime.server.listen(0, '127.0.0.1');
    await once(runtime.server, 'listening');
    const port = runtime.server.address().port;
    const pending = http.request({ host: '127.0.0.1', port, method: 'POST', path: '/work' });
    pending.on('error', () => {});
    pending.end('1000000000');
    t.after(() => {
        pending.destroy();
        runtime.server.close();
        runtime.server.closeAllConnections();
    });
    while (!events.some((event) => event.metric === 'cpp.http.request.admitted')) await delay(1);
    const closed = once(runtime.server, 'close');
    runtime.shutdown();
    await delay(350);
    assert.equal(runtime.server.listening, false);
    assert.equal(runtime.active.size, 1);
    assert.equal(events.some((event) => event.metric.endsWith('.aborted')), false);
    pending.destroy();
    await closed;
    while (runtime.active.size) await delay(1);
    assert.deepEqual(events.map((event) => event.metric), [
        'cpp.http.request.admitted', 'cpp.http.request.abort-observed', 'cpp.http.request.aborted',
    ]);
});

test('the transport rejects a body beyond the configured 1 MiB before dispatch', { timeout: 10000 }, async (t) => {
    const events = [];
    const runtime = createRuntime({ trace: (event) => events.push(event), output: () => {} });
    runtime.server.listen(0, '127.0.0.1');
    await once(runtime.server, 'listening');
    t.after(() => {
        runtime.server.close();
        runtime.server.closeAllConnections();
    });
    const body = ' '.repeat(1048576) + '0';
    const response = await new Promise((resolve, reject) => {
        const request = http.request({ host: '127.0.0.1', port: runtime.server.address().port,
            method: 'POST', path: '/work', headers: { 'content-length': Buffer.byteLength(body) } }, (reply) => {
            const chunks = [];
            reply.on('data', (chunk) => chunks.push(chunk));
            reply.on('end', () => resolve({ status: reply.statusCode, headers: reply.headers,
                body: Buffer.concat(chunks).toString() }));
            reply.on('error', reject);
        });
        request.on('error', reject);
        request.end(body);
    });
    assert.equal(response.status, 413);
    assert.equal(response.body, 'request body limit exceeded');
    assert.equal(response.headers['content-length'], '27');
    assert.equal(response.headers.connection, 'close');
    assert.deepEqual(events, []);
});
