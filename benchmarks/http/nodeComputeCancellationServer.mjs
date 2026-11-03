import http from 'node:http';
import { performance } from 'node:perf_hooks';
import { fileURLToPath } from 'node:url';

export function parseLimit(raw) {
    // VJ's checked JsonValue::Integer branch excludes Float/exponent tokens.
    const token = /^[\x20\t\r\n]*(-?(?:0|[1-9][0-9]*))[\x20\t\r\n]*$/.exec(raw);
    if (!token) return null;
    const value = BigInt(token[1]);
    return value < 0n || value > 1000000000n ? null : Number(value);
}

export function encodeJson(value) {
    return typeof value === 'bigint' ? value.toString() : JSON.stringify(value);
}

export async function total(limit, signal) {
    let sum = 0n;
    for (let index = 0; index < limit; index++) {
        sum += BigInt(index);
        if ((index & 0x3fff) === 0) {
            if (signal.aborted) throw new Error('aborted');
            await new Promise((resolve) => setImmediate(resolve));
        }
    }
    return sum;
}

function send(response, status, body) {
    if (response.destroyed) return false;
    const data = Buffer.from(encodeJson(body));
    response.writeHead(status, {
        'content-type': 'application/json; charset=utf-8',
        'content-length': data.length,
    });
    response.end(data);
    return true;
}

export function createRuntime({
    trace = (event) => process.stdout.write(JSON.stringify(event) + '\n'),
    output = (line) => process.stdout.write(line + '\n'),
} = {}) {
    const active = new Set();
    let requestId = 0;
    let draining = false;
    const emit = (metric, value) => trace({
        schema: 'vj.startup.v1', kind: 'metric', metric: 'cpp.http.request.' + metric,
        value, trace_pid: process.pid,
        observed_unix_us: Math.trunc((performance.timeOrigin + performance.now()) * 1000),
    });
    const server = http.createServer(async (request, response) => {
        const controller = new AbortController();
        const record = { controller, response, id: null, done: false };
        active.add(record);
        const abort = () => {
            if (!record.done && !controller.signal.aborted) {
                if (record.id !== null) emit('abort-observed', record.id);
                controller.abort();
            }
        };
        const complete = (status, body) => {
            if (!send(response, status, body)) {
                abort();
                throw new Error('aborted');
            }
            record.done = true;
            emit('completed', record.id);
        };
        request.once('aborted', abort);
        response.once('close', abort);
        try {
            const chunks = [];
            let receivedBytes = 0;
            for await (const chunk of request.iterator({ destroyOnReturn: false })) {
                receivedBytes += chunk.length;
                if (receivedBytes > 1048576) {
                    record.done = true;
                    response.writeHead(413, { 'content-length': '27', connection: 'close' });
                    response.end('request body limit exceeded');
                    request.resume();
                    return;
                }
                chunks.push(chunk);
            }
            record.id = ++requestId;
            emit('admitted', record.id);
            if (request.method === 'GET' && request.url === '/health') {
                complete(200, { status: 'ok' });
                return;
            }
            if (request.method !== 'POST' || request.url !== '/work') {
                complete(404, { error: 'not_found' });
                return;
            }
            const raw = Buffer.concat(chunks).toString();
            const limit = parseLimit(raw);
            if (limit === null) {
                complete(400, { error: 'invalid_limit' });
                return;
            }
            output(`work-started:${raw}`);
            const value = await total(limit, controller.signal);
            if (controller.signal.aborted) throw new Error('aborted');
            output(`work-finished:${raw}`);
            complete(200, value);
        } catch {
            if (!record.done) {
                if (controller.signal.aborted || response.destroyed) {
                    abort();
                    record.done = true;
                    if (record.id !== null) emit('aborted', record.id);
                } else {
                    complete(500, { error: 'internal_error' });
                }
            }
        } finally {
            request.off('aborted', abort);
            response.off('close', abort);
            active.delete(record);
        }
    });
    const shutdown = () => {
        if (draining) return;
        draining = true;
        // Stop admission and let active computation/abort cleanup retire naturally.
        // The external owner records any timeout as a failed forced retirement.
        server.close();
    };
    return { server, shutdown, active };
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
    const runtime = createRuntime();
    const port = Number(process.env.HTTP_COMPUTE_PORT ?? 39761);
    runtime.server.listen(port, '127.0.0.1', () => {
        process.stdout.write(`LISTENING ${runtime.server.address().port}\n`);
    });
    process.once('SIGTERM', runtime.shutdown);
    process.once('SIGINT', runtime.shutdown);
}
