import react from '@vitejs/plugin-react';
import { defineConfig } from 'vitest/config';
import { viteSingleFile } from 'vite-plugin-singlefile';

// The plugin serves the UI from memory, so everything is inlined into one
// index.html (see src/CMakeLists.txt).
export default defineConfig({
  plugins: [react(), viteSingleFile()],
  build: { target: 'es2022', assetsInlineLimit: 100_000_000, chunkSizeWarningLimit: 4096 },
  // The mock backend reads the factory presets from ../assets.
  server: { port: 5173, strictPort: true, fs: { allow: ['..'] } },
  test: { environment: 'node' },
});
