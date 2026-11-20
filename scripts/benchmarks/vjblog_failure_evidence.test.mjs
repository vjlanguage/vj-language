import assert from "node:assert/strict";
import { test } from "node:test";
import { failureReceipt } from "./run_vjblog_api_baseline.mjs";

test("failed request receipt links its isolated response evidence without copying request secrets", () => {
  const receipt = failureReceipt({
    error: new Error("response 500 for /api/v1/admin/posts/30003"),
    port: 16000,
    shutdown: { forced: false, exitCode: 0, signal: null },
    stdout: "",
    stderr: "scheduler rejected literal frame shape",
    logOverflow: false,
    failingRequest: {
      index: 115,
      client: 3,
      version: 29,
      path: "/api/v1/admin/posts/30003",
      method: "PUT",
      statusCode: 500,
      requestBody: { password: "must-not-copy" }
    },
    responseEvidence: {
      path: "/isolated/run/responses.json.gz",
      sha256: "evidence-digest",
      codec: "gzip-json",
      records: 116
    }
  });

  assert.deepEqual(receipt.failingRequest, {
    index: 115,
    client: 3,
    version: 29,
    path: "/api/v1/admin/posts/30003",
    method: "PUT",
    statusCode: 500
  });
  assert.deepEqual(receipt.responseEvidence, {
    path: "/isolated/run/responses.json.gz",
    sha256: "evidence-digest",
    codec: "gzip-json",
    records: 116
  });
  assert.equal(JSON.stringify(receipt).includes("must-not-copy"), false);
});

