/** Right-hand panel: edits the selected key (label + tap/hold/fn) or the encoder (cw/ccw/click). */
import { describeAction } from '../model/profile';
import type { Action } from '../model/types';
import { currentAction, edit, setCurrentAction, setSlot, useStore, type Slot } from '../store';
import { ActionFields } from './ActionFields';
import { SLOT_LABELS } from './strings';

export function ActionEditor() {
  const s = useStore();
  const d = s.draft;
  if (!d) return <p class="hint">Scegli o crea un profilo.</p>;

  const isKey = s.selection.kind === 'key';
  const slots: Slot[] = isKey ? ['tap', 'hold', 'fn'] : ['cw', 'ccw'];
  const slot = slots.includes(s.slot) ? s.slot : slots[0];
  const key = s.selection.kind === 'key' ? d.keys[s.selection.index] : null;
  const action = currentAction({ ...s, slot });

  return (
    <div class="panel">
      <h3>{isKey ? `Tasto K${(s.selection as { index: number }).index + 1}` : 'Encoder'}</h3>

      {key && (
        <label class="inline">
          Etichetta (max 10)
          <input
            maxLength={10}
            value={key.label}
            onInput={(e) => {
              const v = (e.currentTarget as HTMLInputElement).value;
              edit((p) => (p.keys[(s.selection as { index: number }).index].label = v));
            }}
          />
        </label>
      )}

      <div class="tabs small">
        {slots.map((sl) => {
          const a = isKey ? key?.[sl as 'tap' | 'hold' | 'fn'] : d.encoder?.[sl as 'cw' | 'ccw' | 'click'];
          return (
            <button type="button" class={sl === slot ? 'tab active' : 'tab'} onClick={() => setSlot(sl)} title={describeAction(a as Action | undefined)}>
              {SLOT_LABELS[sl]}
              {a && a.type !== 'none' && <span class="dot" />}
            </button>
          );
        })}
      </div>

      {!isKey && <p class="hint">Il pulsante della manopola cambia profilo e non si configura: click = successivo, pressione lunga = precedente. Qui imposti solo la rotazione.</p>}
      {slot === 'hold' && <p class="hint">Se imposti “Pressione lunga”, il tocco scatta al rilascio e la pressione lunga dopo 0,4 s.</p>}
      {slot === 'fn' && <p class="hint">Si attiva tenendo premuta la manopola e premendo questo tasto.</p>}

      <ActionFields
        key={`${s.selection.kind}-${(s.selection as { index?: number }).index ?? 'e'}-${slot}`}
        action={action}
        onChange={(a) => setCurrentAction(a as Action)}
      />
    </div>
  );
}
