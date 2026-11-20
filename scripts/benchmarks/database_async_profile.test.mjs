import assert from "node:assert/strict";
import { test } from "node:test";
import { parseDatabaseAsyncProfile } from "./sqlite_profile_contract.mjs";

test("database profile captures component wake timings and native samples", () => {
  const profile = parseDatabaseAsyncProfile([
    "[VJ_HTTP_PROFILE] component_db_async owner=query drain_origin=wake_handler wake_blocker=none " +
      "publish_to_signal_ms=-0.467 signal_call_ms=0.001 signal_to_callback_ms=0.003 " +
      "queue_ms=0.008 acquire_ms=0.007 worker_ms=0.060 owner_after_ms=0.006",
    "[VJ_HTTP_PROFILE] native_db_async owner=exec queue_ms=0.009 acquire_ms=0.005 worker_ms=0.021 owner_after_ms=0.004",
    "[VJ_HTTP_PROFILE] native_db_i64_pair queue_ms=0.007 acquire_ms=0.006 worker_ms=0.025",
    "[VJ_HTTP_PROFILE] native_db_i64_pair owner_after_ms=0.005",
  ].join("\n"));
  const medians = group => Object.fromEntries(
    Object.entries(group).map(([field, value]) => {
      assert.equal(value.count, 1);
      return [field, value.p50Ms];
    }),
  );
  assert.deepEqual(medians(profile.query), {
    queue: 0.008, acquire: 0.007, worker: 0.060, ownerAfter: 0.006,
    publishToSignal: -0.467, signalCall: 0.001, signalToCallback: 0.003,
  });
  assert.deepEqual(medians(profile.exec), {
    queue: 0.009, acquire: 0.005, worker: 0.021, ownerAfter: 0.004,
  });
  assert.equal(profile.queue.p50Ms, 0.007);
  assert.equal(profile.ownerAfter.p50Ms, 0.005);
});
