import assert from "node:assert/strict";
import { createServer } from "node:http";
import test from "node:test";

import { createOSSClient } from "../../scripts/oss-credentials.mjs";

const roleArn = "acs:ram::1234567890123456:role/vjblog-test";
const prefix = "application/vjblog";

async function credentialFixture(t) {
  const assumptions = [];
  const objects = [];
  const controls = { rejectAssumption: false };
  const server = createServer(async (request, response) => {
    if (request.method === "POST" && request.url === "/sts") {
      let form = "";
      for await (const chunk of request) form += chunk;
      assumptions.push(new URLSearchParams(form));
      if (controls.rejectAssumption) {
        response.writeHead(403, { "Content-Type": "application/json" });
        response.end(JSON.stringify({ Code: "AccessDenied", Message: "source-test-key denied" }));
        return;
      }
      const generation = assumptions.length;
      response.writeHead(200, { "Content-Type": "application/json" });
      response.end(JSON.stringify({
        Credentials: {
          AccessKeyId: `session-key-${generation}`,
          AccessKeySecret: `session-secret-${generation}`,
          SecurityToken: `session-token-${generation}`,
          Expiration: new Date(Date.now() + 900_000).toISOString(),
        },
      }));
      return;
    }

    objects.push(request.headers);
    response.writeHead(200, { "Content-Length": "0" }).end();
  });
  await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
  t.after(() => {
    server.closeAllConnections();
    return new Promise((resolve) => server.close(resolve));
  });

  const endpoint = `http://127.0.0.1:${server.address().port}`;
  const configuration = {
    prefix,
    stsEndpoint: `${endpoint}/sts`,
    clientOptions: {
      endpoint,
      region: "oss-cn-hangzhou",
      bucket: "vjblog-test",
      accessKeyId: "source-test-key",
      accessKeySecret: "source-test-secret",
      authorizationV4: true,
    },
  };
  return { configuration, assumptions, objects, controls };
}

test("direct OSS credentials keep their existing signing path", async (t) => {
  const { configuration, assumptions, objects } = await credentialFixture(t);
  const client = await createOSSClient(configuration);
  await client.head(`${prefix}/image.png`);

  assert.equal(assumptions.length, 0);
  assert.match(objects[0].authorization, /Credential=source-test-key\//);
  assert.equal(objects[0]["x-oss-security-token"], undefined);
});

test("STS grants a scoped OSS session and renews it once for concurrent requests", async (t) => {
  let now = Date.now();
  t.mock.method(Date, "now", () => now);
  const { configuration, assumptions, objects } = await credentialFixture(t);
  const client = await createOSSClient({ ...configuration, roleArn });
  await client.head(`${prefix}/image.png`);

  assert.equal(assumptions.length, 1);
  const request = assumptions[0];
  assert.equal(request.get("Action"), "AssumeRole");
  assert.equal(request.get("RoleArn"), roleArn);
  assert.equal(request.get("DurationSeconds"), "900");
  assert.ok(request.get("Signature"));
  assert.deepEqual(JSON.parse(request.get("Policy")), {
    Version: "1",
    Statement: [{
      Effect: "Allow",
      Action: ["oss:PutObject", "oss:GetObject", "oss:DeleteObject"],
      Resource: ["acs:oss:*:*:vjblog-test/application/vjblog/*"],
    }],
  });
  assert.equal(objects[0]["x-oss-security-token"], "session-token-1");

  now += 841_000;
  await Promise.all([
    client.head(`${prefix}/image.png`),
    client.head(`${prefix}/another.png`),
  ]);
  assert.equal(assumptions.length, 2);
  for (const headers of objects.slice(1)) {
    assert.match(headers.authorization, /Credential=session-key-2\//);
    assert.equal(headers["x-oss-security-token"], "session-token-2");
  }
});

test("a failed STS refresh omits upstream credential details and remains retryable", async (t) => {
  let now = Date.now();
  t.mock.method(Date, "now", () => now);
  const { configuration, assumptions, objects, controls } = await credentialFixture(t);
  const client = await createOSSClient({ ...configuration, roleArn });

  now += 901_000;
  controls.rejectAssumption = true;
  await assert.rejects(client.head(`${prefix}/image.png`), {
    message: "Could not assume the OSS storage role.",
  });
  assert.equal(objects.length, 0);

  controls.rejectAssumption = false;
  await client.head(`${prefix}/image.png`);
  assert.equal(assumptions.length, 3);
  assert.equal(objects[0]["x-oss-security-token"], "session-token-3");
});
