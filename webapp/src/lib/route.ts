/** The manual lives at the page address: #manual, #manual/cheatsheet, #manual/<section>. Anything else is the app. */
import { useEffect, useState } from 'react';

export interface ManualRoute {
  tab: 'manual' | 'cheatsheet';
  /** A section or sub-section id to scroll to. */
  anchor?: string;
}

export function parseRoute(hash: string): ManualRoute | null {
  const match = /^#manual(?:\/([a-z0-9-]+))?$/.exec(hash);
  if (!match) return null;
  if (match[1] === 'cheatsheet') return { tab: 'cheatsheet' };
  return { tab: 'manual', anchor: match[1] };
}

export function useManualRoute(): ManualRoute | null {
  const [route, setRoute] = useState<ManualRoute | null>(() => (typeof window === 'undefined' ? null : parseRoute(window.location.hash)));
  useEffect(() => {
    const update = () => setRoute(parseRoute(window.location.hash));
    window.addEventListener('hashchange', update);
    update();
    return () => window.removeEventListener('hashchange', update);
  }, []);
  return route;
}
