# Blog publish worker owner map

The VJ worker implementation is `vjblog/src/services/publishWorker.vj`, launched by `vjblog/worker.vj`. `runOnce` owns and closes a database connection; `runLoop` keeps one connection for its loop, publishes due scheduled rows transactionally, then sleeps. `vjblog/tests/integration/testAdminPublishWorker.vj` covers due, future, draft, and idempotent behavior; `publishWorkerProductContract.vj` covers product effects and failures.

The Node reference worker is `benchmarks/http/nodeVjblogPublishWorker.mjs`, with publication behavior in `nodeVjblogPublishService.mjs`. `scripts/checks/product/check_vjblog_publish_worker_cross_runtime.py` compares source, program, and AOT lanes for publication effects, timestamps, and shutdown. Its timing contract is bounded completion, not performance acceptance. Producer-specific receipts are under `docs/plan/evidence/vjblog-ga-modules/`.
