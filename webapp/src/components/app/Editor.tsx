/** Editor of the selected key or of the knob: slot tabs + the action form. */
import { ActionForm } from '@/components/app/ActionForm';
import { Input } from '@/components/ui/input';
import { Label } from '@/components/ui/label';
import { Tabs, TabsList, TabsTrigger } from '@/components/ui/tabs';
import { cn } from '@/lib/utils';
import type { Action } from '@/model/types';
import { currentAction, edit, setCurrentAction, setSlot, useStore, type Slot } from '@/store';

const KEY_SLOTS: { slot: Slot; label: string; hint: string }[] = [
  { slot: 'tap', label: 'Tocco', hint: 'Cosa succede quando premi il tasto.' },
  { slot: 'hold', label: 'Lunga', hint: 'Se la imposti, il tocco parte al rilascio e questa dopo 0,4 s di pressione.' },
  { slot: 'fn', label: 'Con manopola', hint: 'Tieni premuta la manopola e premi il tasto.' },
];
const ENC_SLOTS: { slot: Slot; label: string; hint: string }[] = [
  { slot: 'cw', label: 'Orario', hint: 'Cosa succede ruotando la manopola in senso orario, a ogni scatto.' },
  { slot: 'ccw', label: 'Antiorario', hint: 'Cosa succede ruotando la manopola in senso antiorario, a ogni scatto.' },
  { slot: 'click', label: 'Click', hint: 'Cosa succede premendo e rilasciando la manopola (meno di 0,6 s, senza ruotare).' },
];

export function Editor({ className }: { className?: string }) {
  const s = useStore();
  const d = s.draft;
  if (!d) return null;

  const isKey = s.selection.kind === 'key';
  const slots = isKey ? KEY_SLOTS : ENC_SLOTS;
  const slot = slots.find((x) => x.slot === s.slot) ?? slots[0];
  const index = s.selection.kind === 'key' ? s.selection.index : -1;
  const key = isKey ? d.keys[index] : null;
  const action = currentAction({ ...s, slot: slot.slot });

  return (
    <div className={cn('flex flex-col gap-5', className)}>
      <div>
        <h2 className="text-base font-semibold">{isKey ? `Tasto ${index + 1}` : 'Manopola'}</h2>
        <p className="text-xs text-muted-foreground">{isKey ? 'Scegli cosa fa questo tasto.' : 'Rotazione e click sono configurabili. Premi e ruota per cambiare profilo.'}</p>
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

      <Tabs value={slot.slot} onValueChange={(v) => setSlot(v as Slot)}>
        <TabsList aria-label="Quando">
          {slots.map((x) => {
            const a = isKey ? key?.[x.slot as 'tap' | 'hold' | 'fn'] : d.encoder?.[x.slot as 'cw' | 'ccw' | 'click'];
            const set = a && a.type !== 'none';
            return (
              <TabsTrigger key={x.slot} value={x.slot}>
                {x.label}
                {set && <span className="size-1.5 rounded-full bg-primary" aria-label="configurata" />}
              </TabsTrigger>
            );
          })}
        </TabsList>
      </Tabs>
      <p className="-mt-2 text-xs text-muted-foreground">{slot.hint}</p>

      <ActionForm
        key={`${s.selection.kind}-${index}-${slot.slot}`}
        action={action}
        onChange={(a) => setCurrentAction(a as Action)}
      />
    </div>
  );
}
