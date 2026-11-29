import { useCallback, useSyncExternalStore } from 'react';

/** Light/dark theme: system by default, saved when the user picks one. */
function isDark(): boolean {
  return document.documentElement.classList.contains('dark');
}

const listeners = new Set<() => void>();

export function useTheme(): { dark: boolean; toggle: () => void } {
  const dark = useSyncExternalStore(
    (cb) => {
      listeners.add(cb);
      return () => void listeners.delete(cb);
    },
    isDark,
    () => false,
  );
  const toggle = useCallback(() => {
    const next = !isDark();
    document.documentElement.classList.toggle('dark', next);
    try {
      localStorage.setItem('theme', next ? 'dark' : 'light');
    } catch {
      /* storage may be blocked: the choice just is not remembered */
    }
    listeners.forEach((l) => l());
  }, []);
  return { dark, toggle };
}
