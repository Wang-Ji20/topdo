// Runs the tests inside Cloudflare's local Workers runtime, with a test token and an in-memory
// bucket.
import { cloudflareTest } from "@cloudflare/vitest-plugin";
import { defineConfig } from "vitest/config";

export default defineConfig({
  plugins: [
    cloudflareTest({
      wrangler: { configPath: "./wrangler.toml" },
      miniflare: { bindings: { TOKEN: "test-token" } },
    }),
  ],
});
