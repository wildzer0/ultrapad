import react from '@vitejs/plugin-react';
import tailwindcss from '@tailwindcss/vite';
import { fileURLToPath } from 'node:url';
import { defineConfig } from 'vitest/config';

// The web app is a static page (GitHub Pages): relative base so it works from any sub-path.
export default defineConfig({
  base: './',
  plugins: [react(), tailwindcss()],
  resolve: { alias: { '@': fileURLToPath(new URL('./src', import.meta.url)) } },
  server: { fs: { allow: ['..'] } }, // profiles/ and schema/ live outside webapp/
  build: { target: 'es2022' },
  test: { environment: 'node', include: ['src/**/*.test.{ts,tsx}'] },
});
