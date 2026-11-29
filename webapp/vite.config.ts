import preact from '@preact/preset-vite';
import { defineConfig } from 'vitest/config';

// The web app is a static page (GitHub Pages): relative base so it works from any sub-path.
export default defineConfig({
  base: './',
  plugins: [preact()],
  server: { fs: { allow: ['..'] } }, // profiles/ and schema/ live outside webapp/
  build: { target: 'es2022' },
  test: { environment: 'node', include: ['src/**/*.test.{ts,tsx}'] },
});
