/** The pad drawn as it is: 3x3 keys and the knob. Click a key to edit it. */
import { Layers3, RotateCcw, RotateCw } from 'lucide-react';

import { DisplayPreview } from '@/components/app/DisplayPreview';

import { Switch } from '@/components/ui/switch';
import { summary, typeMeta } from '@/lib/actionMeta';
import { cn } from '@/lib/utils';
import type { KeyBinding } from '@/model/types';
import { demoPress, select, setTestMode, useStore } from '@/store';

function KeyCap({ index, binding, selected, lit, onPick }: {
  index: number; binding: KeyBinding; selected: boolean; lit: boolean; onPick: () => void;
}) {
  const tap = binding.tap;
  const Icon = typeMeta(tap).icon;
  const text = summary(tap);
  const empty = !text;
  return (
    <button
      type="button"
      onClick={onPick}
      aria-pressed={selected}
      aria-label={`Tasto ${index + 1}${binding.label ? `, ${binding.label}` : ''}${text ? `: ${text}` : ', non configurato'}`}
      className={cn(
        'press group relative flex aspect-square min-w-0 flex-col items-start justify-between overflow-hidden rounded-2xl border bg-gradient-to-b from-card to-muted/60 p-2.5 text-left shadow-[0_1px_0_0_rgb(0_0_0/0.04),0_6px_14px_-8px_rgb(0_0_0/0.25)] outline-none focus-visible:ring-[3px] focus-visible:ring-ring sm:p-3.5',
        selected ? 'border-primary/60 ring-2 ring-primary/40' : 'hover:border-primary/30',
        lit && 'scale-[0.96] border-primary bg-primary/15 from-primary/20 to-primary/10',
      )}
    >
      <span className="tabular flex w-full items-center justify-between text-[10px] font-medium tracking-wide text-muted-foreground">
        K{index + 1}
        <span className="flex gap-1">
          {binding.hold && <span className="rounded bg-muted px-1 py-px" title="Ha una pressione lunga">LUNGA</span>}
          {binding.fn && <span className="rounded bg-primary/12 px-1 py-px text-primary" title="Ha un’azione con la manopola premuta">FN</span>}
        </span>
      </span>
      <span className="flex w-full min-w-0 flex-col gap-0.5">
        <span className={cn('truncate text-sm font-semibold sm:text-[15px]', !binding.label && empty && 'text-muted-foreground/60')}>
          {binding.label || (empty ? 'Vuoto' : text)}
        </span>
        <span className="flex items-start gap-1 text-[11px] leading-tight text-muted-foreground">
          <Icon className="mt-px size-3 shrink-0" />
          <span className="line-clamp-2 break-words">{empty ? 'Nessuna azione' : text}</span>
        </span>
      </span>
    </button>
  );
}

export function PadBoard() {
  const s = useStore();
  const d = s.draft;
  if (!d) return null;
  const enc = d.encoder;
  const encSelected = s.selection.kind === 'enc';

  return (
    <section aria-label="Il tuo pad" className="flex flex-col gap-5">
      <div className="flex items-center justify-between gap-3 rounded-xl border bg-card px-4 py-3">
        <div className="min-w-0">
          <p className="text-sm font-medium">Test dal vivo</p>
          <p className="text-xs text-muted-foreground">
            {s.testMode ? 'Premi i tasti del pad: si accendono qui e non scrivono nulla sul PC.' : 'Prova il pad senza che scriva sul PC.'}
          </p>
        </div>
        <Switch checked={s.testMode} onCheckedChange={(on) => void setTestMode(on)} aria-label="Test dal vivo" />
      </div>

      <div className="mx-auto grid w-full max-w-[560px] grid-cols-[1fr_auto] items-end gap-4 sm:gap-6">
        <div className="grid grid-cols-3 gap-2.5 sm:gap-3.5">
          {d.keys.map((k, i) => (
            <KeyCap
              key={i}
              index={i}
              binding={k}
              selected={s.selection.kind === 'key' && s.selection.index === i}
              lit={s.litKey === i}
              onPick={() => {
                select({ kind: 'key', index: i });
                if (s.demo && s.testMode) demoPress(i + 1);
              }}
            />
          ))}
        </div>

        <button
          type="button"
          onClick={() => select({ kind: 'enc' })}
          aria-pressed={encSelected}
          aria-label="Manopola"
          className={cn(
            'press relative flex size-28 flex-col items-center justify-center gap-1 rounded-full border bg-gradient-to-b from-card to-muted/70 text-center shadow-[0_8px_20px_-10px_rgb(0_0_0/0.35)] outline-none focus-visible:ring-[3px] focus-visible:ring-ring sm:size-36',
            encSelected ? 'border-primary/60 ring-2 ring-primary/40' : 'hover:border-primary/30',
          )}
        >
          <span
            className="pointer-events-none absolute inset-2 rounded-full border-2 border-dashed border-border transition-transform duration-300 ease-out"
            style={{ transform: s.litEnc ? `rotate(${s.litEnc * 40}deg)` : undefined }}
          />
          <span className="relative flex flex-col items-center gap-1 px-3">
            <span className="text-[11px] font-semibold tracking-wide text-muted-foreground">MANOPOLA</span>
            <span className="flex items-center gap-1 text-[11px]"><RotateCw className="size-3" /><span className="max-w-14 truncate">{summary(enc?.cw) || '—'}</span></span>
            <span className="flex items-center gap-1 text-[11px]"><RotateCcw className="size-3" /><span className="max-w-14 truncate">{summary(enc?.ccw) || '—'}</span></span>
          </span>
        </button>
      </div>

      <p className="mx-auto flex max-w-[560px] items-center gap-2 text-xs text-muted-foreground">
        <Layers3 className="size-3.5 shrink-0" />
        Tieni premuta la manopola e ruotala per scegliere il profilo; rilasciando lo attivi. Una pressione lunga senza ruotare apre il menu del display.
      </p>

      <DisplayPreview />
    </section>
  );
}
