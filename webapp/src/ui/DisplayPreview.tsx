/** Round preview of the pad's display (Home and Map) with the profile colours. */
import { useState } from 'preact/hooks';

import { ICON_GLYPHS } from '../model/profile';
import { useStore } from '../store';

export function DisplayPreview() {
  const s = useStore();
  const [view, setView] = useState<'home' | 'map' | 'fn'>('home');
  const d = s.draft;
  if (!d) return null;
  const color = d.color ?? '#4C8DFF';
  const style = s.settings?.home ?? 'icon';
  const fnLayer = view === 'fn';

  return (
    <div class="panel preview">
      <div class="tabs small">
        <button type="button" class={view === 'home' ? 'tab active' : 'tab'} onClick={() => setView('home')}>Home</button>
        <button type="button" class={view === 'map' ? 'tab active' : 'tab'} onClick={() => setView('map')}>Mappa</button>
        <button type="button" class={view === 'fn' ? 'tab active' : 'tab'} onClick={() => setView('fn')}>Mappa Fn</button>
      </div>
      <svg viewBox="0 0 240 240" class="lcd" role="img" aria-label="Anteprima del display">
        <circle cx="120" cy="120" r="120" fill="#000" />
        <circle cx="120" cy="120" r={fnLayer ? 116 : 116} fill="none" stroke={fnLayer ? '#F2A93B' : color} stroke-width="7" />
        {view === 'home' ? (
          <g text-anchor="middle" fill="#fff" font-family="system-ui, sans-serif">
            {style !== 'name' && (
              <text x="120" y={style === 'icon-large' ? 138 : 108} font-size={style === 'icon-large' ? 74 : 46} fill={color}>
                {ICON_GLYPHS[d.icon ?? 'keyboard'] ?? '⌨'}
              </text>
            )}
            {style !== 'icon-large' && (
              <text x="120" y={style === 'name' ? 132 : 150} font-size={d.name.length > 10 ? 22 : 30}>{d.name}</text>
            )}
            {style === 'icon' && d.encoder?.label && (
              <text x="120" y="188" font-size="13" fill="#7a7a7a">{d.encoder.label}</text>
            )}
          </g>
        ) : (
          <g font-family="system-ui, sans-serif" text-anchor="middle">
            {d.keys.map((k, i) => {
              const x = 120 + ((i % 3) - 1) * 58 - 27;
              const y = 112 + (Math.floor(i / 3) - 1) * 58 - 27 - 4;
              const fn = k.fn && k.fn.type !== 'none';
              const text = fnLayer ? (fn ? (k.fn!.type === 'profile' ? 'Next prof' : k.label) : '-') : k.label;
              return (
                <g>
                  <rect x={x} y={y} width="54" height="54" rx="8" fill={fnLayer ? '#F2A93B' : '#1c1c1c'} />
                  <text x={x + 27} y={y + 31} font-size="12" fill={fnLayer ? '#000' : '#fff'}>{text.slice(0, 8)}</text>
                </g>
              );
            })}
            <text x="120" y="204" font-size="12" fill="#7a7a7a">{d.encoder?.label ?? ''}</text>
          </g>
        )}
      </svg>
      <p class="hint">Anteprima approssimata: le icone sul pad sono simboli LVGL.</p>
    </div>
  );
}
