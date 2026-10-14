import assert from 'node:assert/strict';
import http from 'node:http';
import { readFileSync, writeFileSync, createWriteStream, mkdirSync } from 'node:fs';
import { once } from 'node:events';
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';

export async function acquire(config) {
    assert(Number.isSafeInteger(config.repetitions) && config.repetitions > 0);
    assert(Number.isSafeInteger(config.concurrency) && config.concurrency > 0);
    assert(config.cases.length > 0);
    mkdirSync(config.output, { recursive: true });
    const agent = new http.Agent({ keepAlive: true, maxSockets: config.concurrency });
    let failure;
    const timeline = createWriteStream(join(config.output, 'requests.jsonl'), { flags: 'wx' });
    const timelineClosed = new Promise(resolve => timeline.once('close', resolve));
    timeline.on('error', error => { failure ??= error; agent.destroy(); });
    const total = config.repetitions * config.cases.length;
    const counts = config.cases.map(() => 0);
    const examples = new Set();
    const recorded = new Set();
    let next = 0;
    const startedEpochMs = Date.now();
    const phaseStarted = process.hrtime.bigint();

    async function request(sequence) {
        const index = sequence % config.cases.length;
        const expected = config.cases[index];
        const started = Date.now();
        const startedMonotonic = process.hrtime.bigint();
        const response = await new Promise((resolve, reject) => {
            let deadline;
            const req = http.get({ hostname: '127.0.0.1', port: config.port,
                path: expected.path, agent }, res => {
                const chunks = [];
                res.on('data', chunk => chunks.push(chunk));
                res.on('end', () => { clearTimeout(deadline); resolve({ status: res.statusCode,
                    rawHeaders: res.rawHeaders, bytes: Buffer.concat(chunks) }); });
                res.on('error', reject);
                res.on('aborted', () => reject(new Error('Incomplete response')));
            });
            deadline = setTimeout(() => req.destroy(new Error('Request timeout')), 20000);
            req.on('error', error => { clearTimeout(deadline); reject(error); });
        });
        const completed = Date.now();
        const completedMonotonic = process.hrtime.bigint();
        let error;
        try {
            assert.equal(response.status, expected.status);
            assert.deepEqual(JSON.parse(response.bytes.toString('utf8')), expected.body);
            const pairs = [];
            for (let n = 0; n < response.rawHeaders.length; n += 2)
                pairs.push([response.rawHeaders[n].toLowerCase(), response.rawHeaders[n + 1]]);
            for (const [name, value] of Object.entries(config.requiredHeaders))
                assert.deepEqual(pairs.filter(([key]) => key === name).map(([, item]) => item), [value]);
            const identities = pairs.filter(([key]) => key === 'x-request-id');
            assert(identities.length === 1 && identities[0][1].length > 0);
        } catch (caught) { error = String(caught); }
        if (!examples.has(index) || error) {
            const prefix = join(config.output, error ? `failed-${sequence}` : `case-${index}`);
            writeFileSync(prefix + '.bytes', response.bytes);
            writeFileSync(prefix + '.headers.json', JSON.stringify(response.rawHeaders));
            examples.add(index);
        }
        const line = JSON.stringify({ sequence, index, startedEpochMs: started,
            completedEpochMs: completed, startedMonotonicNanoseconds: startedMonotonic.toString(),
            completedMonotonicNanoseconds: completedMonotonic.toString(),
            latencyNanoseconds: Number(completedMonotonic - startedMonotonic),
            status: response.status, validated: !error, error }) + '\n';
        if (!timeline.write(line)) await once(timeline, 'drain');
        recorded.add(sequence);
        if (error) throw new Error(error);
        counts[index] += 1;
    }
    async function worker() {
        while (!failure && next < total) {
            const sequence = next++;
            try { await request(sequence); }
            catch (error) {
                failure ??= error;
                if (!recorded.has(sequence) && !timeline.destroyed)
                    timeline.write(JSON.stringify({ sequence, index: sequence % config.cases.length,
                        validated: false, error: String(error), failureObservedEpochMs: Date.now() }) + '\n');
            }
        }
    }
    try {
        await Promise.all(Array.from({ length: config.concurrency }, worker));
    } finally {
        agent.destroy();
        timeline.end();
        await timelineClosed;
        writeFileSync(join(config.output, 'result.json'), JSON.stringify({
            scoredPerformanceEvidence: false, startedEpochMs, endedEpochMs: Date.now(),
            phaseElapsedNanoseconds: Number(process.hrtime.bigint() - phaseStarted),
            total, validatedResponses: counts.reduce((a, b) => a + b, 0), counts,
            passed: !failure && counts.every(count => count === config.repetitions),
            error: failure && String(failure),
        }, null, 2) + '\n');
    }
    if (failure) throw failure;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
    acquire(JSON.parse(readFileSync(process.argv[2], 'utf8'))).catch(error => {
        console.error(error);
        process.exitCode = 1;
    });
}
