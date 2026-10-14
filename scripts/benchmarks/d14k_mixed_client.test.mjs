import assert from 'node:assert/strict';
import http from 'node:http';
import { mkdirSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import test from 'node:test';
import { acquire } from './d14k_mixed_client.mjs';

async function fixture(mutate, action) {
    let nextId = 14501;
    const posts = new Map();
    const server = http.createServer(async (req, res) => {
        const chunks = [];
        for await (const chunk of req) chunks.push(chunk);
        const form = chunks.length ? JSON.parse(Buffer.concat(chunks).toString()) : undefined;
        let status = 200, body;
        const stamp = () => new Date().toISOString().slice(0, 19).replace('T', ' ');
        if (req.url === '/health') body = { ok: true };
        else if (req.method === 'POST') {
            const id = String(nextId++);
            posts.set(id, { ...form, id, created_at: stamp(), updated_at: stamp() });
            body = { post: { id, slug: form.slug, status: form.status } };
            status = 201;
        } else if (req.method === 'PATCH') {
            const id = req.url.split('/').at(-1), old = posts.get(id);
            posts.set(id, { ...old, ...form, updated_at: stamp() });
            body = { post: { id, slug: form.slug, status: form.status } };
        } else if (req.method === 'DELETE') {
            const id = req.url.split('/').at(-1);
            posts.delete(id);
            body = { ok: true, id };
        } else {
            const slug = req.url.split('/').at(-1);
            const row = [...posts.values()].find(x => x.slug === slug);
            if (!row || !['published', 'scheduled'].includes(row.status)
                || row.published_at === '9999-01-01 00:00:00') {
                status = 404;
                body = { error: 'not_found', message: 'Post not found.' };
            } else body = { post: {
                id: row.id, title: row.title, slug: row.slug, excerpt: row.excerpt,
                published_at: row.published_at, author_username: 'admin', author_display_name: 'User 001',
                cover_media_id: '1', cover_storage_path: 'media/uploads/cover-0001.png',
                cover_alt_text: 'Cover 0001', cover_mime_type: 'image/png', updated_at: row.updated_at,
                body_html: '<p>Lifecycle body.</p>', created_at: row.created_at,
                cover_original_name: 'cover-0001.png', cover_size_bytes: '68',
                categories: [1, 2].map(n => ({ id: String(n), name: `Category 00${n}`,
                    slug: `category-00${n}`, description: `Category description 00${n}` })),
                tags: [3, 4].map(n => ({ id: String(n), name: `Tag 00${n}`,
                    slug: `tag-00${n}`, description: '' })),
            } };
        }
        ({ status, body } = mutate({ status, body, req }));
        res.writeHead(status, { 'content-type': 'application/json', 'x-request-id': 'fixture-request' });
        res.end(JSON.stringify(body));
    });
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    const output = mkdtempSync(join(tmpdir(), 'vj-mixed-client-'));
    try {
        await action({ port: server.address().port, output, writers: 2, cycles: 2,
            readers: 2, readRepetitions: 5, token: 'fixture-token',
            cases: [{ path: '/health', status: 200, body: { ok: true } }],
            requiredHeaders: { 'content-type': 'application/json' } }, posts);
    } finally {
        await new Promise(resolve => server.close(resolve));
        rmSync(output, { recursive: true, force: true });
    }
}

test('complete independent lifecycles and fixed reads are all counted', async () => {
    await fixture(x => x, async (config, posts) => {
        await acquire(config);
        const result = JSON.parse(readFileSync(join(config.output, 'result.json')));
        assert.equal(result.passed, true);
        assert.equal(result.completedLifecycles, 4);
        assert.equal(result.validatedResponses, 66);
        assert.equal(result.phaseElapsedNanoseconds, Number(BigInt(result.phaseEndedMonotonicNanoseconds)
            - BigInt(result.phaseStartedMonotonicNanoseconds)));
        assert.equal(posts.size, 0);
        const cycles = JSON.parse(readFileSync(join(config.output, 'lifecycles.json')));
        assert.equal(new Set(cycles.map(x => x.id)).size, 4);
        assert(cycles.every(x => x.phases.length === 6));
        const lifecycleSequences = cycles.flatMap(x => [
            ...x.phases.flatMap(p => [p.mutationSequence, p.publicReadSequence]),
            x.deletionSequence, x.deletedReadSequence]);
        assert.equal(lifecycleSequences.length, 56);
        assert.equal(new Set(lifecycleSequences).size, 56);
    });
});

test('always-empty public search cannot qualify visible transitions', async () => {
    await fixture(x => x.req.url.startsWith('/api/posts/')
        ? { ...x, status: 404, body: { error: 'not_found', message: 'Post not found.' } } : x,
    async config => {
        await assert.rejects(acquire(config), /Mixed lifecycle acquisition failed/);
        const result = JSON.parse(readFileSync(join(config.output, 'result.json')));
        assert.equal(result.passed, false);
        const receipts = readFileSync(join(config.output, 'requests.jsonl'), 'utf8').trim().split('\n').map(JSON.parse);
        assert(receipts.some(x => !x.validated && x.error && x.responseUtf8));
        assert(receipts.filter(x => !x.validated).every(x => x.failureObservedMonotonicNanoseconds
            && x.failureElapsedNanoseconds >= 0));
    });
});

test('incorrect mutation response is retained and fails acquisition', async () => {
    await fixture(x => x.req.method === 'POST'
        ? { ...x, body: { post: { ...x.body.post, slug: 'incorrect' } } } : x,
    async config => {
        await assert.rejects(acquire(config));
        const result = JSON.parse(readFileSync(join(config.output, 'result.json')));
        assert.equal(result.completedLifecycles, 0);
        assert.equal(result.passed, false);
        const receipts = readFileSync(join(config.output, 'attempts.jsonl'), 'utf8').trim().split('\n').map(JSON.parse);
        assert(receipts.some(x => x.method === 'POST' && x.requestBody.slug.startsWith('mixed-lifecycle-')));
    });
});

test('nonempty evidence directory cannot mix acquisitions', async () => {
    await fixture(x => x, async config => {
        await acquire(config);
        const original = readFileSync(join(config.output, 'attempts.jsonl'), 'utf8');
        await assert.rejects(acquire(config), /Evidence directory must be empty/);
        assert.equal(readFileSync(join(config.output, 'attempts.jsonl'), 'utf8'), original);
    });
});

test('outcome journal failure stops dispatch and retains the original validation error', async () => {
    let output, injected = false;
    await fixture(x => {
        if (!injected) {
            mkdirSync(join(output, 'outcomes.jsonl'));
            injected = true;
        }
        return x.req.method === 'POST'
            ? { ...x, body: { post: { ...x.body.post, slug: 'incorrect' } } } : x;
    }, async config => {
        output = config.output;
        await assert.rejects(acquire(config));
        const result = JSON.parse(readFileSync(join(config.output, 'result.json')));
        assert.equal(result.passed, false);
        assert(result.failures.some(x => x.includes('Evidence journal outcomes.jsonl')));
        assert(result.failures.some(x => x.includes('AssertionError')));
        const receipts = readFileSync(join(config.output, 'requests.jsonl'), 'utf8').trim().split('\n').map(JSON.parse);
        assert(receipts.length <= config.writers + config.readers);
        assert(receipts.some(x => x.error?.includes('AssertionError')));
    });
});
