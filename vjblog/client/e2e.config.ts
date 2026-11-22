import type { E2EConfig } from "e2e";
import { mobile } from "@e2e-dev/mobile";

const device = process.env.VJBLOG_MOBILE_E2E_DEVICE ?? "PLD110";
const browser = process.env.VJBLOG_MOBILE_E2E_BROWSER ?? "com.heytap.browser";

export default {
  tests: "tests/mobile/**/*.e2e.ts",
  workers: 1,
  retries: 0,
  timeout: 180_000,
  assertionTimeout: 15_000,
  output: ".e2e/mobile",
  reporters: ["list", "junit"],
  trace: "retain-on-failure",
  targets: [
    {
      name: "android-oppo",
      engine: mobile({
        platform: "android",
        device,
        session: "vjblog-mobile-e2e",
        transition: 1500,
      }),
      app: { bundleId: browser },
    },
  ],
} satisfies E2EConfig;
