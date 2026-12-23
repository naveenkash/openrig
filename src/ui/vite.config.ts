import tailwindcss from '@tailwindcss/vite';
import react from '@vitejs/plugin-react';
import { defineConfig } from 'vitest/config';
import { viteSingleFile } from 'vite-plugin-singlefile';

// The plugin serves the UI from memory, so everything is inlined into one
// index.html (see src/CMakeLists.txt).
// Every WebView the plugin runs in reads WOFF2, so the older WOFF copy of each
// font is not inlined beside it.
const woff2Only = {
  name: 'woff2-only',
  enforce: 'pre' as const,
  transform(code: string, id: string) {
    if (!id.includes('@fontsource') || !id.endsWith('.css')) return null;
    return code.replace(/,\s*url\([^)]*\.woff\)\s*format\('woff'\)/g, '');
  },
};

export default defineConfig({
  plugins: [woff2Only, react(), tailwindcss(), viteSingleFile()],
  // The pictures in public/art are compiled into the app on their own.
  build: { target: 'es2022', copyPublicDir: false, assetsInlineLimit: 100_000_000, chunkSizeWarningLimit: 4096 },
  // The mock backend reads the factory presets from ../../assets.
  server: { port: 5173, strictPort: true, fs: { allow: ['../..'] } },
  test: { environment: 'node' },
});
