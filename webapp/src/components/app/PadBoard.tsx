/** The pad drawn as it is: 3x3 keys and the knob. Click a key to edit it. */
import { DndContext, PointerSensor, useDraggable, useDroppable, useSensor, useSensors, type DragEndEvent } from '@dnd-kit/core';
import { Layers3, Plus, RotateCcw, RotateCw } from 'lucide-react';
import { useState } from 'react';

import { DisplayPreview } from '@/components/app/DisplayPreview';

import { Switch } from '@/components/ui/switch';
import { summary, typeMeta } from '@/lib/actionMeta';
import { cn } from '@/lib/utils';
import { hasAction } from '@/model/profile';
import type { KeyBinding } from '@/model/types';
import { Button } from '@/components/ui/button';
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select';
import { addCombo, demoPress, edit, MAX_COMBOS, select, setTestMode, swapKeys, useStore } from '@/store';

function KeyCap({ index, binding, selected, lit, onPick }: {
  index: number; binding: KeyBinding; selected: boolean; lit: boolean; onPick: () => void;
}) {
  const tap = binding.tap;
  const Icon = typeMeta(tap).icon;
  const text = summary(tap);
  const empty = !text;
  // Drag a key onto another to swap their configurations.
  const { attributes, listeners, setNodeRef: setDragRef, transform, isDragging } = useDraggable({ id: `key-${index}` });
  const { setNodeRef: setDropRef, isOver } = useDroppable({ id: `key-${index}` });
  return (
    <button
      type="button"
      ref={(el) => { setDragRef(el); setDropRef(el); }}
      style={transform ? { transform: `translate3d(${transform.x}px, ${transform.y}px, 0)`, zIndex: 20 } : undefined}
      {...attributes}
      {...listeners}
      onClick={onPick}
      aria-pressed={selected}
      aria-label={`Tasto ${index + 1}${binding.label ? `, ${binding.label}` : ''}${text ? `: ${text}` : ', non configurato'}`}
      className={cn(
        'press group relative flex aspect-square min-w-0 flex-col items-start justify-between overflow-hidden rounded-2xl border bg-gradient-to-b from-card to-muted/60 p-2.5 text-left shadow-[0_1px_0_0_rgb(0_0_0/0.04),0_6px_14px_-8px_rgb(0_0_0/0.25)] outline-none focus-visible:ring-[3px] focus-visible:ring-ring sm:p-3.5',
        selected ? 'border-primary/60 ring-2 ring-primary/40' : 'hover:border-primary/30',
        lit && 'scale-[0.96] border-primary bg-primary/15 from-primary/20 to-primary/10',
        isDragging && 'cursor-grabbing opacity-90 shadow-lg',
        isOver && !isDragging && 'border-primary bg-primary/10 ring-2 ring-primary/60',
      )}
    >
      <span className="tabular flex w-full items-center justify-between text-[10px] font-medium tracking-wide text-muted-foreground">
        K{index + 1}
        <span className="flex gap-1">
          {(hasAction(binding.tap2) || hasAction(binding.tap3)) && <span className="rounded bg-muted px-1 py-px" title={`Doppio o triplo tocco${binding.tap2_label ? ` — doppio: ${binding.tap2_label}` : ''}${binding.tap3_label ? ` — triplo: ${binding.tap3_label}` : ''}`}>{binding.tap3 ? '×3' : '×2'}</span>}
          {hasAction(binding.hold) && <span className="rounded bg-muted px-1 py-px" title={`Pressione lunga${binding.hold_label ? `: ${binding.hold_label}` : ''}`}>LUNGA</span>}
          {hasAction(binding.fn) && <span className="rounded bg-primary/12 px-1 py-px text-primary" title="Ha un’azione con la manopola premuta">FN</span>}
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
  const sensors = useSensors(useSensor(PointerSensor, { activationConstraint: { distance: 8 } }));
  const onDragEnd = (e: DragEndEvent) => {
    if (!e.over || e.active.id === e.over.id) return;
    swapKeys(Number(String(e.active.id).slice(4)), Number(String(e.over.id).slice(4)));
  };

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

      <div className="flex items-center justify-between gap-3 rounded-xl border bg-card px-4 py-3">
        <div className="min-w-0">
          <p className="text-sm font-medium">Esegui al rilascio</p>
          <p className="text-xs text-muted-foreground">
            {d.trigger === 'release'
              ? 'In questo profilo il display mostra cosa farà il tasto e l’azione parte quando lo rilasci; girando la manopola annulli. Un tasto tenuto non resta premuto.'
              : 'In questo profilo i tasti agiscono subito e restano premuti finché li tieni (serve per Pan, Shift e simili).'}
          </p>
        </div>
        <Switch
          checked={d.trigger === 'release'}
          onCheckedChange={(on) => edit((p) => { p.trigger = on ? 'release' : 'press'; })}
          aria-label="Esegui al rilascio"
        />
      </div>

      <div className="mx-auto grid w-full max-w-[560px] grid-cols-[1fr_auto] items-end gap-4 sm:gap-6">
        <DndContext sensors={sensors} onDragEnd={onDragEnd}>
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
        </DndContext>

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

      <CombosPanel />

      <p className="mx-auto flex max-w-[560px] items-center gap-2 text-xs text-muted-foreground">
        <Layers3 className="size-3.5 shrink-0" />
        Tieni premuta la manopola per vedere la mappa dei tasti (con un tasto in più premuto: azione “Con manopola”). Premi e ruota per scegliere il profilo: l’ultima posizione, l’ingranaggio, apre il menu.
      </p>

      <DisplayPreview />
    </section>
  );
}

/** The profile's combos: pairs of keys pressed together that act as one. */
function CombosPanel() {
  const s = useStore();
  const d = s.draft;
  const [first, setFirst] = useState('1');
  const [second, setSecond] = useState('2');
  if (!d) return null;
  const combos = d.combos ?? [];
  const keyItems = Array.from({ length: 9 }, (_, n) => <SelectItem key={n} value={String(n + 1)}>Tasto {n + 1}</SelectItem>);
  return (
    <section aria-label="Combinazioni" className="mx-auto flex w-full max-w-[560px] flex-col gap-2 rounded-xl border bg-card px-4 py-3">
      <div>
        <h3 className="text-sm font-medium">Combinazioni</h3>
        <p className="text-xs text-muted-foreground">Due tasti premuti insieme fanno una cosa sola (fino a {MAX_COMBOS} per profilo).</p>
      </div>
      {combos.length > 0 && (
        <ul className="flex flex-wrap gap-1.5">
          {combos.map((c, i) => {
            const on = s.selection.kind === 'combo' && s.selection.index === i;
            return (
              <li key={`${c.keys[0]}-${c.keys[1]}`}>
                <button
                  type="button" aria-pressed={on} onClick={() => select({ kind: 'combo', index: i })}
                  className={cn('press rounded-lg border px-2.5 py-1 text-xs outline-none focus-visible:ring-[3px] focus-visible:ring-ring',
                    on ? 'border-primary/50 bg-primary/10 font-medium text-primary' : 'bg-background hover:bg-accent')}
                >
                  K{c.keys[0]} + K{c.keys[1]}{summary(c.action) ? ` · ${summary(c.action)}` : ''}
                </button>
              </li>
            );
          })}
        </ul>
      )}
      {combos.length < MAX_COMBOS && (
        <div className="flex flex-wrap items-center gap-2">
          <Select value={first} onValueChange={setFirst}>
            <SelectTrigger className="w-28" aria-label="Primo tasto della combinazione"><SelectValue /></SelectTrigger>
            <SelectContent>{keyItems}</SelectContent>
          </Select>
          <span className="text-sm text-muted-foreground">+</span>
          <Select value={second} onValueChange={setSecond}>
            <SelectTrigger className="w-28" aria-label="Secondo tasto della combinazione"><SelectValue /></SelectTrigger>
            <SelectContent>{keyItems}</SelectContent>
          </Select>
          <Button variant="outline" size="sm" disabled={first === second} onClick={() => addCombo(Number(first) - 1, Number(second) - 1)}>
            <Plus />Aggiungi
          </Button>
        </div>
      )}
    </section>
  );
}
