import { render } from 'preact';

import { App } from './App';
import './styles.css';

render(<App />, document.getElementById('app')!);

// Offline use after the first visit (SPEC.md 8). Only in production builds.
if (import.meta.env.PROD && 'serviceWorker' in navigator) {
  navigator.serviceWorker.register('./sw.js').catch(() => {});
}
