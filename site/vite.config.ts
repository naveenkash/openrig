import tailwindcss from '@tailwindcss/vite';
import react from '@vitejs/plugin-react';
import { createServer, type Plugin } from 'vite';
import { defineConfig } from 'vitest/config';

// Writes the page's words into index.html, so search engines, link previews
// and anyone without JavaScript get the whole text. React then takes it over.
const prerender: Plugin = {
  name: 'prerender',
  transformIndexHtml: {
    order: 'post', // after Vite has dealt with the page's own files
    async handler(html, { server }) {
      const loader =
        server ??
        (await createServer({ configFile: false, plugins: [react()], server: { middlewareMode: true, ws: false }, appType: 'custom', logLevel: 'error' }));
      try {
        const { render } = (await loader.ssrLoadModule('/src/prerender.tsx')) as typeof import('./src/prerender');
        return html.replace('<!--app-->', () => render());
      } finally {
        if (!server) await loader.close();
      }
    },
  },
};

export default defineConfig({
  plugins: [react(), tailwindcss(), prerender],
  base: './', // works from any folder, such as a GitHub Pages project page
  build: { target: 'es2022' },
  server: { host: '127.0.0.1', port: 5188, strictPort: true },
  preview: { host: '127.0.0.1', port: 5188, strictPort: true },
  test: { environment: 'node' },
});
