import assert from 'node:assert/strict'
import { test } from 'node:test'
import { readResource } from '../src/lib/public-resource.ts'

const load = (signal = new AbortController().signal) => readResource('/api/public/posts', signal, value => Array.isArray(value.items))

for (const [name, status, body, expected] of [
  ['ready', 200, '{"items":[]}', { status: 'ready', value: { items: [] } }],
  ['missing', 404, '', { status: 'missing' }],
  ['server error', 503, '', { status: 'error' }],
  ['HTML fallback', 200, '<html>', { status: 'error' }],
  ['malformed JSON', 200, '{"items":', { status: 'error' }],
  ['missing collection', 200, '{}', { status: 'error' }],
  ['null response', 200, 'null', { status: 'error' }],
]) {
  test(name, async t => {
    t.mock.method(globalThis, 'fetch', async () => new Response(body, { status }))
    assert.deepEqual(await load(), expected)
  })
}

test('offline', async t => {
  t.mock.method(globalThis, 'fetch', async () => { throw new TypeError('offline') })
  assert.deepEqual(await load(), { status: 'error' })
})

for (const reason of ['timeout', 'navigation']) {
  test(reason, async t => {
    const navigation = new AbortController()
    const timeout = new AbortController()
    t.mock.method(AbortSignal, 'timeout', () => timeout.signal)
    t.mock.method(globalThis, 'fetch', (_, { signal }) => new Promise((resolve, reject) => {
      signal.addEventListener('abort', () => reject(signal.reason), { once: true })
    }))
    const pending = load(navigation.signal)
    if (reason === 'timeout') timeout.abort()
    else navigation.abort()
    assert.deepEqual(await pending, { status: 'error' })
  })
}
