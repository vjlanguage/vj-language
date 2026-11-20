import assert from "node:assert/strict";
import { test } from "node:test";
import { httpProfileEnabled, httpProfileSettings } from "./run_vjblog_api_promotion_lanes_vj_only_current.mjs";

test("HTTP request-sample collection is enabled only when the runtime enables profiling", () => {
  assert.equal(httpProfileEnabled(undefined), false);
  assert.equal(httpProfileEnabled(""), false);
  assert.equal(httpProfileEnabled("0"), false);
  assert.equal(httpProfileEnabled("1"), true);
  assert.equal(httpProfileEnabled("true"), true);
});

test("HTTP sample window covers the measured request tail within the runtime bound", () => {
  assert.deepEqual(httpProfileSettings(192), {
    VJ_HTTP_PROFILE: "1",
    VJ_HTTP_PROFILE_WINDOW_REQUESTS: "192",
  });
  assert.equal(httpProfileSettings(8192).VJ_HTTP_PROFILE_WINDOW_REQUESTS, "8192");
  assert.equal(httpProfileSettings(70000).VJ_HTTP_PROFILE_WINDOW_REQUESTS, "65536");
  assert.throws(() => httpProfileSettings(0), /positive request count/);
});
