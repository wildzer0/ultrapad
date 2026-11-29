import { useStore } from '../store';

export function Toasts() {
  const s = useStore();
  return (
    <div class="toasts" aria-live="polite">
      {s.toasts.map((t) => (
        <div class={`toast ${t.kind}`} key={t.id}>{t.text}</div>
      ))}
    </div>
  );
}
