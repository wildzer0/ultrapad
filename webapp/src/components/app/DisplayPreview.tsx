/** Round preview of the pad's display (Home and key map) with the profile colour. Approximate. */
import { useState } from 'react';

import { Tabs, TabsList, TabsTrigger } from '@/components/ui/tabs';
import { DEFAULT_COLOR, ICON_GLYPHS } from '@/model/profile';
import { useStore } from '@/store';

type View = 'home' | 'map' | 'fn';

export function DisplayPreview() {
  const s = useStore();
  const [view, setView] = useState<View>('home');
  const d = s.draft;
  if (!d) return null;
  const color = d.color ?? DEFAULT_COLOR;
  const style = s.settings?.home ?? 'icon';
  const fnLayer = view === 'fn';

  return (
    <div className="mx-auto flex w-full max-w-[560px] items-center gap-5 rounded-xl border bg-card p-4">
      <svg viewBox="0 0 240 240" className="size-36 shrink-0 sm:size-44" role="img" aria-label="Anteprima del display">
        <circle cx="120" cy="120" r="120" fill="#000" />
        <circle cx="120" cy="120" r="116" fill="none" stroke={fnLayer ? '#F2A93B' : color} strokeWidth="7" />
        {view === 'home' ? (
          <g textAnchor="middle" fill="#fff" fontFamily="system-ui, sans-serif">
            {style !== 'name' && (
              <text x="120" y={style === 'icon-large' ? 138 : 108} fontSize={style === 'icon-large' ? 74 : 46} fill={color}>
                {ICON_GLYPHS[d.icon ?? 'keyboard'] ?? '⌨'}
              </text>
            )}
            {style !== 'icon-large' && (
              <text x="120" y={style === 'name' ? 132 : 150} fontSize={d.name.length > 10 ? 22 : 30}>{d.name}</text>
            )}
            {style === 'icon' && d.encoder?.label && (
              <text x="120" y="188" fontSize="13" fill="#7a7a7a">{d.encoder.label}</text>
            )}
          </g>
        ) : (
          <g fontFamily="system-ui, sans-serif" textAnchor="middle">
            {d.keys.map((k, i) => {
              const x = 120 + ((i % 3) - 1) * 58 - 27;
              const y = 112 + (Math.floor(i / 3) - 1) * 58 - 27 - 4;
              const hasFn = !!k.fn && k.fn.type !== 'none';
              const text = fnLayer ? (hasFn ? (k.fn!.type === 'profile' ? 'Next prof' : k.label) : '-') : k.label;
              return (
                <g key={i}>
                  <rect x={x} y={y} width="54" height="54" rx="8" fill={fnLayer ? '#F2A93B' : '#1c1c1c'} />
                  <text x={x + 27} y={y + 31} fontSize="12" fill={fnLayer ? '#000' : '#fff'}>{text.slice(0, 8)}</text>
                </g>
              );
            })}
            <text x="120" y="204" fontSize="12" fill="#7a7a7a">{d.encoder?.label ?? ''}</text>
          </g>
        )}
      </svg>
      <div className="flex min-w-0 flex-1 flex-col gap-2">
        <p className="text-sm font-medium">Anteprima del display</p>
        <Tabs value={view} onValueChange={(v) => setView(v as View)}>
          <TabsList aria-label="Schermata">
            <TabsTrigger value="home">Home</TabsTrigger>
            <TabsTrigger value="map">Mappa</TabsTrigger>
            <TabsTrigger value="fn">Mappa Fn</TabsTrigger>
          </TabsList>
        </Tabs>
        <p className="text-xs text-muted-foreground">Approssimata: sul pad le icone sono simboli LVGL.</p>
      </div>
    </div>
  );
}
