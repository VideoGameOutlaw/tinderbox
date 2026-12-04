import { defineConfig } from '@playwright/test';
export default defineConfig({
  testDir: 'e2e',
  timeout: 60000,
  workers: 2,
  webServer: { command: 'node scripts/serve.mjs 8957', url: 'http://127.0.0.1:8957/', reuseExistingServer: false },
  use: { baseURL: 'http://127.0.0.1:8957/' },
});
