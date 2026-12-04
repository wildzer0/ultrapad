/** Editor of the selected key or of the knob: slot tabs + the action form. */
import { useState } from 'react';

import { ActionForm } from '@/components/app/ActionForm';
import { IconPicker } from '@/components/app/IconPicker';
import { ProfileIcon } from '@/components/app/ProfileIcon';
import { Input } from '@/components/ui/input';
import { Label } from '@/components/ui/label';
import { Tabs, TabsList, TabsTrigger } from '@/components/ui/tabs';
import { cn } from '@/lib/utils';
import { Button } from '@/components/ui/button';
import { summary } from '@/lib/actionMeta';
import { QUICK_GROUPS } from '@/lib/quickPicks';
import { hasAction } from '@/model/profile';
import type { Action } from '@/model/types';
import { currentAction, edit, removeCombo, select, setCurrentAction, setSlot, swapKeys, useStore, type Slot } from '@/store';
import { DropdownMenu, DropdownMenuContent, DropdownMenuItem, DropdownMenuTrigger } from '@/components/ui/dropdown-menu';
import { ArrowLeftRight, Trash2 } from 'lucide-react';

const KEY_SLOTS: { slot: Slot; label: string; hint: string }[] = [
  { slot: 'tap', label: 'Tocco', hint: 'Cosa succede quando premi il tasto.' },
  { slot: 'tap2', label: 'Doppio', hint: 'Due tocchi veloci. Se lo imposti, il tocco singolo parte con un piccolo ritardo (il tempo si regola nelle Impostazioni).' },
  { slot: 'tap3', label: 'Triplo', hint: 'Tre tocchi veloci. Con il triplo (o il doppio) impostato, il tocco singolo parte con un piccolo ritardo e non resta premuto.' },
  { slot: 'hold', label: 'Lunga', hint: 'Se la imposti, il tocco parte al rilascio e questa dopo 0,4 s di pressione.' },
  { slot: 'fn', label: 'Con manopola', hint: 'Tieni premuta la manopola e premi il tasto: sul display compare la mappa e questa è l’azione del tasto.' },
];
type NamedSlot = 'hold' | 'tap2' | 'tap3' | 'fn';
/** The slots that can have their own name (the first one, Tocco, is named by the key's name). */
const NAMED_SLOTS: string[] = ['hold', 'tap2', 'tap3', 'fn'];
const ENC_SLOTS: { slot: Slot; label: string; hint: string }[] = [
  { slot: 'cw', label: 'Orario', hint: 'Cosa succede ruotando la manopola in senso orario, a ogni scatto.' },
  { slot: 'ccw', label: 'Antiorario', hint: 'Cosa succede ruotando la manopola in senso antiorario, a ogni scatto.' },
  { slot: 'click', label: 'Click', hint: 'Cosa succede premendo e rilasciando la manopola (senza tenerla premuta e senza ruotare).' },
];

export function Editor({ className }: { className?: string }) {
  const s = useStore();
  const [showAdvanced, setShowAdvanced] = useState(false);
  const d = s.draft;
  if (!d) return null;

  if (s.selection.kind === 'combo') return <ComboEditor index={s.selection.index} className={className} />;
  const isKey = s.selection.kind === 'key';
  const index = s.selection.kind === 'key' ? s.selection.index : -1;
  const key = isKey ? d.keys[index] : null;
  // Double tap, triple tap and the Fn layer ("with knob") are advanced: they appear once set, or when asked for
  // (double and triple delay the single tap).
  const isSet = hasAction;
  const usesAdvanced = !!key && (isSet(key.tap2) || isSet(key.tap3) || isSet(key.fn));
  const advancedShown = showAdvanced || usesAdvanced || s.slot === 'tap2' || s.slot === 'tap3' || s.slot === 'fn';
  const ADVANCED = ['tap2', 'tap3', 'fn'];
  const slots = isKey ? KEY_SLOTS.filter((x) => advancedShown || !ADVANCED.includes(x.slot)) : ENC_SLOTS;
  const slot = slots.find((x) => x.slot === s.slot) ?? slots[0];
  const action = currentAction({ ...s, slot: slot.slot });

  return (
    <div className={cn('flex flex-col gap-5', className)}>
      <div>
        <div className="flex items-center justify-between gap-2">
          <h2 className="text-base font-semibold">{isKey ? `Tasto ${index + 1}` : 'Manopola'}</h2>
          {isKey && (
            <DropdownMenu>
              <DropdownMenuTrigger asChild>
                <Button variant="outline" size="sm"><ArrowLeftRight />Scambia con…</Button>
              </DropdownMenuTrigger>
              <DropdownMenuContent align="end">
                {d.keys.map((k, i) => i === index ? null : (
                  <DropdownMenuItem key={i} onSelect={() => swapKeys(index, i)}>
                    K{i + 1}{k.label ? ` · ${k.label}` : ''}
                  </DropdownMenuItem>
                ))}
              </DropdownMenuContent>
            </DropdownMenu>
          )}
        </div>
        <p className="text-xs text-muted-foreground">{isKey ? 'Scegli cosa fa questo tasto.' : 'Ruota e premi per le azioni del profilo. Tienila premuta per vedere la mappa dei tasti; premi e ruota per cambiare profilo o aprire il menu.'}</p>
      </div>

      {key && (
        <div className="flex flex-col gap-1.5">
          <Label htmlFor="key-label">Nome (max 10 caratteri)</Label>
          <Input
            id="key-label" maxLength={10} value={key.label} placeholder={`K${index + 1}`}
            onChange={(e) => edit((p) => (p.keys[index].label = e.target.value))}
          />
        </div>
      )}

      {key && <KeyLook index={index} />}

      {!isKey && (
        <div className="flex flex-col gap-1.5">
          <Label htmlFor="enc-label">Cosa fa la manopola (max 10 caratteri)</Label>
          <Input
            id="enc-label" maxLength={10} value={d.encoder?.label ?? ''} placeholder="es. Volume"
            onChange={(e) => edit((p) => { p.encoder = { ...(p.encoder ?? {}), label: e.target.value }; })}
          />
          <p className="text-xs text-muted-foreground">Compare sul display, sotto il nome del profilo.</p>
        </div>
      )}

      <Tabs value={slot.slot} onValueChange={(v) => setSlot(v as Slot)}>
        <TabsList aria-label="Quando" className="h-auto flex-wrap gap-0.5">
          {slots.map((x) => {
            const a = isKey ? key?.[x.slot as 'tap' | 'tap2' | 'tap3' | 'hold' | 'fn'] : d.encoder?.[x.slot as 'cw' | 'ccw' | 'click'];
            const set = hasAction(a);
            return (
              <TabsTrigger key={x.slot} value={x.slot} className="h-8 min-w-fit">
                {x.label}
                {set && <span className="size-1.5 rounded-full bg-primary" aria-label="configurata" />}
              </TabsTrigger>
            );
          })}
        </TabsList>
      </Tabs>
      <p className="-mt-2 text-xs text-muted-foreground">{slot.hint}</p>
      {isKey && !advancedShown && (
        <button type="button" className="-mt-3 self-start text-xs text-muted-foreground underline underline-offset-2" onClick={() => setShowAdvanced(true)}>
          Altre azioni: doppio e triplo tocco, con manopola…
        </button>
      )}

      {!hasAction(action) && action?.type !== 'keys' && <QuickPicks onPick={(a) => setCurrentAction(a)} />}

      {key && NAMED_SLOTS.includes(slot.slot) && hasAction(action) && (
        <div className="flex flex-col gap-1.5">
          <Label htmlFor="slot-label">Nome di questa azione (max 10 caratteri, facoltativo)</Label>
          <Input
            id="slot-label" maxLength={10} value={key[`${slot.slot as NamedSlot}_label`] ?? ''}
            placeholder={`es. ${summary(action).slice(0, 10)}`}
            onChange={(e) => edit((p) => { p.keys[index][`${slot.slot as NamedSlot}_label`] = e.target.value; })}
          />
          <p className="text-xs text-muted-foreground">Compare sul pad al posto della descrizione automatica, nel dettaglio che vedi tenendo premuta la manopola e premendo il tasto.</p>
        </div>
      )}

      <ActionForm
        key={`${s.selection.kind}-${index}-${slot.slot}`}
        action={action}
        onChange={(a) => setCurrentAction(a as Action)}
      />
      {hasAction(action) && (
        <Button type="button" variant="ghost" size="sm" className="self-start text-destructive" onClick={() => setCurrentAction({ type: 'none' })}>
          <Trash2 />Cancella questa azione
        </Button>
      )}
    </div>
  );
}

/** Editor of one combo: which two keys, and what they do together. */
function ComboEditor({ index, className }: { index: number; className?: string }) {
  const s = useStore();
  const combo = s.draft?.combos?.[index];
  if (!combo) return null;
  const [first, second] = combo.keys;
  return (
    <div className={cn('flex flex-col gap-5', className)}>
      <div>
        <h2 className="text-base font-semibold">Combinazione K{first} + K{second}</h2>
        <p className="text-xs text-muted-foreground">
          Premi i due tasti insieme (entro una frazione di secondo): parte questa azione al posto di quelle dei due tasti.
          Resta premuta finché tieni premuto uno dei due.
        </p>
      </div>
      <ActionForm key={`combo-${index}`} action={combo.action} onChange={(a) => setCurrentAction(a as Action)} />
      <div className="flex gap-2">
        <Button variant="outline" size="sm" onClick={() => select({ kind: 'key', index: first - 1 })}>Torna al tasto {first}</Button>
        <Button variant="ghost" size="sm" className="text-destructive" onClick={() => removeCombo(index)}><Trash2 />Elimina</Button>
      </div>
      <p className="text-xs text-muted-foreground">{summary(combo.action) || 'Nessuna azione: la combinazione non fa nulla.'}</p>
    </div>
  );
}

/** The key's own icon and colour on the pad's Map screen (both optional). */
function KeyLook({ index }: { index: number }) {
  const s = useStore();
  const [picking, setPicking] = useState(false);
  const key = s.draft?.keys[index];
  if (!key) return null;
  const profileColor = s.draft?.color ?? '#4C8DFF';
  return (
    <div className="flex flex-col gap-1.5">
      <Label>Aspetto sulla Mappa del pad</Label>
      <div className="flex flex-wrap items-center gap-2">
        <Button variant="outline" size="sm" aria-label="Icona del tasto" onClick={() => setPicking(true)}>
          {key.icon ? <ProfileIcon name={key.icon} /> : null}{key.icon ? 'Cambia icona' : 'Aggiungi icona'}
        </Button>
        {key.icon && <Button variant="ghost" size="sm" onClick={() => edit((p) => delete p.keys[index].icon)}>Togli</Button>}
        <input
          type="color" aria-label="Colore del tasto" value={key.color ?? profileColor}
          onChange={(e) => edit((p) => (p.keys[index].color = e.target.value.toUpperCase()))}
          className="size-8 cursor-pointer rounded-lg border bg-transparent p-0.5"
        />
        {key.color && <Button variant="ghost" size="sm" onClick={() => edit((p) => delete p.keys[index].color)}>Colore predefinito</Button>}
      </div>
      <IconPicker
        open={picking} onOpenChange={setPicking} value={key.icon} color={key.color ?? profileColor} allowNone title={`Icona del tasto ${index + 1}`}
        onSelect={(ref) => edit((p) => (ref ? (p.keys[index].icon = ref) : delete p.keys[index].icon))}
      />
    </div>
  );
}

/** One-click starting points for an empty slot (the full form stays below for anything else). */
function QuickPicks({ onPick }: { onPick: (a: Action) => void }) {
  return (
    <div className="flex flex-col gap-3 rounded-xl border bg-card p-3" aria-label="Scelte rapide">
      <p className="text-xs font-medium">Cosa vuoi che faccia? Scegli, oppure usa il tipo qui sotto.</p>
      {QUICK_GROUPS.map((group) => (
        <div key={group.title} className="flex flex-col gap-1.5">
          <span className="text-[11px] text-muted-foreground">{group.title}</span>
          <div className="flex flex-wrap gap-1.5">
            {group.picks.map((pick) => (
              <Button key={pick.label} type="button" variant="outline" size="sm" onClick={() => onPick(pick.action)}>
                {pick.label}
              </Button>
            ))}
          </div>
        </div>
      ))}
    </div>
  );
}
