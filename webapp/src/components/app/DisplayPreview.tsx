/** Round preview of the pad's display (Home and key map) with the profile colour. Approximate. */
import { useEffect, useState } from 'react';

import { Tabs, TabsList, TabsTrigger } from '@/components/ui/tabs';
import { iconDataUrl } from '@/lib/iconRender';
import { ICON_BITMAPS } from '@/model/iconBitmaps';
import { customIconId } from '@/model/padIcons';
import { DEFAULT_COLOR, ICON_GLYPHS } from '@/model/profile';
import { loadIcon, useStore } from '@/store';

type View = 'home' | 'map' | 'fn';

export function DisplayPreview() {
  const s = useStore();
  const [view, setView] = useState<View>('home');
  const d = s.draft;
  if (!d) return null;
  const color = d.color ?? DEFAULT_COLOR;
  const fnLayer = view === 'fn';
  const iconName = d.icon ?? 'keyboard';
  const customId = customIconId(iconName);
  const customIcon = customId ? s.iconData[customId] : undefined;
  useEffect(() => {
    if (customId) void loadIcon(customId);
  }, [customId, s.icons]);
  // A custom mask is drawn like the built-in bitmaps (in the profile colour); a colour icon as it is.
  const bitmap = customIcon ? (customIcon.format === 'mask' ? iconDataUrl(customIcon) : undefined) : ICON_BITMAPS[iconName];
  const colorIcon = customIcon?.format === 'color' ? iconDataUrl(customIcon) : '';
  const iconSize = 40; // same size as the pad (px on its 240 px screen)
  const iconCenterY = 92;
  const profileCount = s.metas.length;
  const profileIndex = Math.max(0, s.metas.findIndex((m) => m.id === d.id));

  return (
    <div className="mx-auto flex w-full max-w-[560px] items-center gap-5 rounded-xl border bg-card p-4">
      <svg viewBox="0 0 240 240" className="size-36 shrink-0 sm:size-44" role="img" aria-label="Anteprima del display">
        <circle cx="120" cy="120" r="120" fill="#000" />
        <circle cx="120" cy="120" r="116" fill="none" stroke={fnLayer ? '#F2A93B' : color} strokeWidth="7" />
        {view === 'home' ? (
          <g textAnchor="middle" fill="#fff" fontFamily="system-ui, sans-serif">
            {bitmap && (
              <>
                <defs>
                  <mask id="icon-mask" maskUnits="userSpaceOnUse" x="0" y="0" width="240" height="240">
                    <image href={bitmap} x={120 - iconSize / 2} y={iconCenterY - iconSize / 2} width={iconSize} height={iconSize} />
                  </mask>
                </defs>
                <rect x="0" y="0" width="240" height="240" fill={color} mask="url(#icon-mask)" />
              </>
            )}
            {colorIcon && (
              <image href={colorIcon} x={120 - iconSize / 2} y={iconCenterY - iconSize / 2} width={iconSize} height={iconSize} />
            )}
            {!bitmap && !colorIcon && (
              <text x="120" y="108" fontSize="46" fill={color}>
                {ICON_GLYPHS[iconName] ?? '⌨'}
              </text>
            )}
            <text x="120" y="150" fontSize={d.name.length > 10 ? 22 : 30}>{d.name}</text>
            {profileCount > 1 && Array.from({ length: profileCount }, (_, i) => (
              <circle key={i} cx={120 + (i - (profileCount - 1) / 2) * 14} cy="38" r={i === profileIndex ? 5 : 3} fill={i === profileIndex ? color : '#4a4a4a'} />
            ))}
            {d.encoder?.label && (
              <text x="120" y="188" fontSize="13" fill="#7a7a7a">{d.encoder.label}</text>
            )}
          </g>
        ) : (
          <g fontFamily="system-ui, sans-serif" textAnchor="middle">
            <text x="120" y="44" fontSize="15" fill="#fff">{d.name}</text>
            {d.keys.map((k, i) => {
              const x = 120 + ((i % 3) - 1) * 58 - 27;
              const y = 112 + (Math.floor(i / 3) - 1) * 58 - 27 - 4;
              const hasFn = !!k.fn && k.fn.type !== 'none';
              const text = fnLayer ? (hasFn ? (k.fn!.type === 'profile' ? 'Next prof' : k.label) : '-') : k.label;
              return (
                <g key={i}>
                  <rect x={x} y={y} width="54" height="54" rx="8" fill={fnLayer ? '#F2A93B' : '#1c1c1c'} />
                  {!fnLayer && k.color && <rect x={x} y={y} width="54" height="54" rx="8" fill={k.color} opacity="0.45" />}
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
            <TabsTrigger value="map">Manopola tenuta</TabsTrigger>
            <TabsTrigger value="fn">+ tasto (Fn)</TabsTrigger>
          </TabsList>
        </Tabs>
        <p className="text-xs text-muted-foreground">Approssimata: sul pad le icone sono simboli LVGL.</p>
      </div>
    </div>
  );
}
