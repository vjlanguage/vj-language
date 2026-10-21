import { spawn } from 'node:child_process';
import { request } from 'node:http';
import { writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { setTimeout as delay } from 'node:timers/promises';

const outputPath = process.env.NODE_COMPUTE_TRACE_OUTPUT;
if (!outputPath) throw new Error('NODE_COMPUTE_TRACE_OUTPUT is required');
const serverPath = fileURLToPath(new URL('../../../benchmarks/http/nodeComputeCancellationServer.mjs', import.meta.url));
const child = spawn(process.execPath, [serverPath], {
  env: { ...process.env, HTTP_COMPUTE_PORT: '0' },
  stdio: ['ignore', 'pipe', 'pipe'],
});
let output = '';
let error = '';
child.stdout.on('data', chunk => { output += chunk; });
child.stderr.on('data', chunk => { error += chunk; });
const exited = new Promise(resolve => child.once('close', (code, signal) => resolve({ code, signal })));
const waitFor = async pattern => {
  const deadline = Date.now() + 5000;
  while (!pattern.test(output)) {
    if (child.exitCode !== null || Date.now() >= deadline) {
      throw new Error('missing trace output: ' + pattern + '\n' + output + '\n' + error);
    }
    await delay(2);
  }
  return output.match(pattern);
};
const call = (port, path, method, body) => new Promise((resolve, reject) => {
  const req = request({
    host: '127.0.0.1', port, path, method,
    headers: body === undefined ? {} : { 'content-type': 'application/json' },
  }, response => {
    let text = '';
    response.setEncoding('utf8');
    response.on('data', chunk => { text += chunk; });
    response.once('end', () => resolve({ status: response.statusCode, body: text ? JSON.parse(text) : null }));
  });
  req.once('error', reject);
  if (body !== undefined) req.end(JSON.stringify(body));
  else req.end();
});
try {
  const port = Number((await waitFor(/LISTENING (\d+)/))[1]);
  if ((await call(port, '/health', 'GET')).status !== 200) throw new Error('health request failed');
  if ((await call(port, '/work', 'POST', 1000)).body !== 499500) throw new Error('finite response mismatch');
  if ((await call(port, '/work', 'POST', -1)).status !== 400) throw new Error('invalid response mismatch');
  const pending = request({ host: '127.0.0.1', port, path: '/work', method: 'POST' });
  pending.on('error', () => {});
  pending.end('1000000000');
  await waitFor(/work-started:1000000000/);
  pending.destroy();
  await waitFor(/cpp\.http\.request\.aborted/);
  if ((await call(port, '/health', 'GET')).status !== 200) throw new Error('recovery health request failed');
  if ((await call(port, '/health', 'GET')).status !== 200) throw new Error('after-reset health request failed');
  await waitFor(/cpp\.http\.request\.completed[^\n]*"value":6/);
  child.kill('SIGTERM');
  const result = await exited;
  if (result.code !== 0 || result.signal !== null) throw new Error('unexpected server exit: ' + JSON.stringify(result));
  writeFileSync(outputPath, output);
  if (process.env.NODE_COMPUTE_TRACE_RESULT) {
    writeFileSync(process.env.NODE_COMPUTE_TRACE_RESULT, JSON.stringify({
      schema: 'node-computation-trace-acquisition/v1',
      status: 'passed',
      exit: result,
      stderr: error,
    }, null, 2) + '\n');
  }
} catch (cause) {
  if (child.exitCode === null && child.signalCode === null) child.kill('SIGTERM');
  await exited;
  writeFileSync(outputPath, output);
  throw cause;
}
