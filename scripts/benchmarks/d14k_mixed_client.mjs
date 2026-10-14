import assert from 'node:assert/strict';
import http from 'node:http';
import { appendFileSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';

const phases = [
    ['draft', '', 'Created'], ['draft', '', 'Edited'],
    ['scheduled', '9999-01-01 00:00:00', 'Future'],
    ['scheduled', '2024-01-01 00:00:00', 'Due'],
    ['published', '2024-01-01 00:00:00', 'Published'], ['archived', '', 'Archived'],
];

export function validatePublic(body, status, form, id, interval, previousCreated) {
    const visible = ['published', 'scheduled'].includes(form.status)
        && form.published_at !== '9999-01-01 00:00:00';
    if (!visible) {
        assert.equal(status, 404);
        assert.deepEqual(body, { error: 'not_found', message: 'Post not found.' });
        return previousCreated;
    }
    assert.equal(status, 200);
    const post = body.post;
    assert(post && typeof post === 'object');
    for (const key of ['created_at', 'updated_at']) {
        assert.match(post[key], /^\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}$/);
        const timestamp = Date.parse(post[key].replace(' ', 'T') + 'Z');
        const bounds = key === 'created_at' ? interval.created : interval.updated;
        assert(timestamp >= bounds[0] - 1000 && timestamp <= bounds[1] + 1000);
    }
    if (previousCreated) assert.equal(post.created_at, previousCreated);
    const expected = {
        id, title: form.title, slug: form.slug, excerpt: form.excerpt,
        published_at: form.published_at, author_username: 'admin', author_display_name: 'User 001',
        cover_media_id: '1', cover_storage_path: 'media/uploads/cover-0001.png',
        cover_alt_text: 'Cover 0001', cover_mime_type: 'image/png', updated_at: post.updated_at,
        body_html: '<p>Lifecycle body.</p>', created_at: post.created_at,
        cover_original_name: 'cover-0001.png', cover_size_bytes: '68',
        categories: [1, 2].map(n => ({ id: String(n), name: `Category ${String(n).padStart(3, '0')}`,
            slug: `category-${String(n).padStart(3, '0')}`, description: `Category description ${String(n).padStart(3, '0')}` })),
        tags: [3, 4].map(n => ({ id: String(n), name: `Tag ${String(n).padStart(3, '0')}`,
            slug: `tag-${String(n).padStart(3, '0')}`, description: '' })),
    };
    assert.deepEqual(body, { post: expected });
    return post.created_at;
}

export async function acquire(config) {
    for (const name of ['writers', 'cycles', 'readRepetitions'])
        assert(Number.isSafeInteger(config[name]) && config[name] > 0);
    assert(Number.isSafeInteger(config.readers) && config.readers >= 0);
    assert(typeof config.token === 'string' && config.token.length > 0);
    assert(config.cases.length > 0);
    mkdirSync(config.output, { recursive: true });
    assert.equal(readdirSync(config.output).length, 0, 'Evidence directory must be empty');
    const agents = [];
    function workerAgent() {
        const agent = new http.Agent({ keepAlive: true, maxSockets: 1 });
        agents.push(agent);
        return agent;
    }
    const attempts = [], lifecycles = [], failures = [];
    let sequence = 0, stop = false;
    const started = process.hrtime.bigint();
    function journal(name, receipt) {
        try {
            appendFileSync(join(config.output, name), JSON.stringify(receipt) + '\n');
        } catch (error) {
            stop = true;
            const failure = new Error(`Evidence journal ${name}: ${String(error)}`);
            failures.push(String(failure));
            throw failure;
        }
    }
    async function request(agent, kind, method, path, body, check) {
        if (stop) throw new Error('Peer failure stopped request admission');
        const receipt = { sequence: sequence++, kind, method, path, validated: false,
            requestBody: body,
            startedEpochMs: Date.now(), startedMonotonicNanoseconds: process.hrtime.bigint().toString() };
        attempts.push(receipt);
        try {
            journal('attempts.jsonl', receipt);
            const payload = body === undefined ? undefined : Buffer.from(JSON.stringify(body));
            receipt.dispatchEpochMs = Date.now();
            receipt.dispatchMonotonicNanoseconds = process.hrtime.bigint().toString();
            const response = await new Promise((resolve, reject) => {
                let deadline;
                const req = http.request({ hostname: '127.0.0.1', port: config.port, path, method, agent,
                    headers: { authorization: 'Bearer ' + config.token,
                        ...(payload ? { 'content-type': 'application/json', 'content-length': payload.length } : {}) } }, res => {
                    const chunks = [];
                    res.on('data', chunk => chunks.push(chunk));
                    res.on('end', () => { clearTimeout(deadline); resolve({ status: res.statusCode,
                        headers: res.rawHeaders, bytes: Buffer.concat(chunks) }); });
                    res.on('error', error => { clearTimeout(deadline); reject(error); });
                    res.on('aborted', () => { clearTimeout(deadline); reject(new Error('Incomplete response')); });
                });
                deadline = setTimeout(() => req.destroy(new Error('Request timeout')), 20000);
                req.on('error', error => { clearTimeout(deadline); reject(error); });
                req.end(payload);
            });
            receipt.completedEpochMs = Date.now();
            receipt.completedMonotonicNanoseconds = process.hrtime.bigint().toString();
            receipt.latencyNanoseconds = Number(BigInt(receipt.completedMonotonicNanoseconds)
                - BigInt(receipt.dispatchMonotonicNanoseconds));
            receipt.status = response.status;
            receipt.headers = response.headers;
            receipt.responseBase64 = response.bytes.toString('base64');
            receipt.responseUtf8 = response.bytes.toString('utf8');
            const pairs = [];
            for (let n = 0; n < response.headers.length; n += 2)
                pairs.push([response.headers[n].toLowerCase(), response.headers[n + 1]]);
            for (const [name, value] of Object.entries(config.requiredHeaders))
                assert.deepEqual(pairs.filter(([key]) => key === name).map(([, item]) => item), [value]);
            const ids = pairs.filter(([key]) => key === 'x-request-id');
            assert(ids.length === 1 && ids[0][1]);
            const decoded = JSON.parse(receipt.responseUtf8);
            check(decoded, response.status, receipt);
            receipt.validated = true;
            return { body: decoded, receipt };
        } catch (error) {
            receipt.error = String(error);
            if (!failures.includes(receipt.error)) failures.push(receipt.error);
            receipt.failureObservedEpochMs = Date.now();
            receipt.failureObservedMonotonicNanoseconds = process.hrtime.bigint().toString();
            receipt.failureElapsedNanoseconds = Number(BigInt(receipt.failureObservedMonotonicNanoseconds)
                - BigInt(receipt.startedMonotonicNanoseconds));
            stop = true;
            throw error;
        } finally {
            journal('outcomes.jsonl', receipt);
        }
    }
    async function writer(worker) {
        const agent = workerAgent();
        for (let cycle = 0; cycle < config.cycles && !stop; cycle++) {
            const slug = `mixed-lifecycle-${worker}-${cycle}`;
            const life = { worker, cycle, slug, completed: false, phases: [] };
            lifecycles.push(life);
            let id, createdBounds, createdAt;
            for (let index = 0; index < phases.length; index++) {
                if (stop) throw new Error('Peer failure interrupted lifecycle');
                const [status, published, title] = phases[index];
                const form = { title, slug, excerpt: 'Lifecycle excerpt', body_source: 'Lifecycle body.',
                    status, published_at: published, cover_media_id: '1', category_ids: ['1', '2'],
                    tag_ids: ['3', '4'], seo_title: 'Lifecycle SEO', seo_description: 'Lifecycle description' };
                const mutation = await request(agent, 'write', index === 0 ? 'POST' : 'PATCH',
                    '/api/v1/admin/posts' + (index === 0 ? '' : '/' + id), form, (body, code) => {
                        assert.equal(code, index === 0 ? 201 : 200);
                        if (index === 0) {
                            assert.match(body.post?.id ?? '', /^[1-9]\d*$/);
                            id = body.post.id;
                            life.id = id;
                        }
                        assert.deepEqual(body, { post: { id, slug, status } });
                    });
                const updatedBounds = [mutation.receipt.dispatchEpochMs, mutation.receipt.completedEpochMs];
                if (index === 0) createdBounds = updatedBounds;
                const publicRead = await request(agent, 'lifecycle-read', 'GET', '/api/posts/' + slug, undefined, (body, code) => {
                    createdAt = validatePublic(body, code, form, id,
                        { created: createdBounds, updated: updatedBounds }, createdAt);
                });
                life.phases.push({ form, mutationSequence: mutation.receipt.sequence,
                    publicReadSequence: publicRead.receipt.sequence });
            }
            const deletion = await request(agent, 'write', 'DELETE', '/api/v1/admin/posts/' + id, undefined, (body, code) => {
                assert.equal(code, 200);
                assert.deepEqual(body, { ok: true, id });
            });
            const deletedRead = await request(agent, 'lifecycle-read', 'GET', '/api/posts/' + slug, undefined, (body, code) => {
                assert.equal(code, 404);
                assert.deepEqual(body, { error: 'not_found', message: 'Post not found.' });
            });
            life.deletionSequence = deletion.receipt.sequence;
            life.deletedReadSequence = deletedRead.receipt.sequence;
            life.completed = true;
        }
    }
    async function reader() {
        const agent = workerAgent();
        for (let sequence = 0; !stop && sequence < config.readRepetitions * config.cases.length; sequence++) {
            const index = sequence % config.cases.length;
            const expected = config.cases[index];
            await request(agent, 'background-read', 'GET', expected.path, undefined, (body, code) => {
                assert.equal(code, expected.status);
                assert.deepEqual(body, expected.body);
            });
        }
    }
    try {
        const tasks = [...Array.from({ length: config.writers }, (_, n) => writer(n)),
            ...Array.from({ length: config.readers }, () => reader())];
        const settled = await Promise.allSettled(tasks);
        for (const item of settled) if (item.status === 'rejected' && !failures.includes(String(item.reason)))
            failures.push(String(item.reason));
    } finally {
        const ended = process.hrtime.bigint();
        for (const agent of agents) agent.destroy();
        writeFileSync(join(config.output, 'requests.jsonl'), attempts.map(x => JSON.stringify(x) + '\n').join(''));
        writeFileSync(join(config.output, 'lifecycles.json'), JSON.stringify(lifecycles, null, 2) + '\n');
        const expectedReads = config.readers * config.readRepetitions * config.cases.length;
        const expectedCycles = config.writers * config.cycles;
        const passed = failures.length === 0 && lifecycles.length === expectedCycles
            && lifecycles.every(x => x.completed) && attempts.length === expectedCycles * 14 + expectedReads
            && attempts.every(x => x.validated);
        writeFileSync(join(config.output, 'result.json'), JSON.stringify({ passed, failures,
            phaseStartedMonotonicNanoseconds: started.toString(),
            phaseEndedMonotonicNanoseconds: ended.toString(),
            completedLifecycles: lifecycles.filter(x => x.completed).length,
            validatedResponses: attempts.filter(x => x.validated).length,
            phaseElapsedNanoseconds: Number(ended - started), expectedCycles, expectedReads }, null, 2) + '\n');
        if (!passed) throw new Error('Mixed lifecycle acquisition failed');
    }
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href)
    acquire(JSON.parse(readFileSync(process.argv[2], 'utf8'))).catch(error => {
        console.error(error);
        process.exitCode = 1;
    });
