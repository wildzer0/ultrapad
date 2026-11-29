/** The 3x3 key grid plus the encoder. Click to select; keys light up during the live test. */
import { describeAction } from '../model/profile';
import type { Action } from '../model/types';
import { demoPress, edit, select, useStore } from '../store';

export function PadView() {
  const s = useStore();
  const d = s.draft;
  if (!d) return null;
  const sel = s.selection;
  const enc = d.encoder;

  return (
    <div class="pad">
      <div class="keys">
        {d.keys.map((k, i) => {
          const selected = sel.kind === 'key' && sel.index === i;
          return (
            <button
              type="button"
              key={i}
              class={`key${selected ? ' selected' : ''}${s.litKey === i ? ' lit' : ''}`}
              style={{ '--accent': d.color ?? '#4C8DFF' }}
              onClick={() => select({ kind: 'key', index: i })}
              onDblClick={() => s.demo && demoPress(i + 1)}
              title={s.demo ? 'Doppio clic: simula la pressione sul pad demo' : undefined}
            >
              <span class="key-num">K{i + 1}</span>
              <span class="key-label">{k.label || '—'}</span>
              <span class="key-action">{describeAction(k.tap as Action | undefined)}</span>
              <span class="key-flags">
                {k.hold && k.hold.type !== 'none' && <i title="Pressione lunga">H</i>}
                {k.fn && k.fn.type !== 'none' && <i title="Livello Fn">Fn</i>}
              </span>
            </button>
          );
        })}
      </div>

      <button
        type="button"
        class={`knob${sel.kind === 'enc' ? ' selected' : ''}${s.litEnc ? ' lit' : ''}`}
        style={{ '--accent': d.color ?? '#4C8DFF' }}
        onClick={() => select({ kind: 'enc' })}
      >
        <span class="knob-ring" style={{ transform: `rotate(${s.litEnc ? s.litEnc * 25 : 0}deg)` }} />
        <span class="knob-text">
          <b>Encoder</b>
          <small>{enc?.label || 'senza etichetta'}</small>
          <small>↻ {describeAction(enc?.cw)} · ↺ {describeAction(enc?.ccw)} · ● {describeAction(enc?.click)}</small>
        </span>
      </button>

      {sel.kind === 'enc' && (
        <label class="inline">
          Etichetta encoder
          <input
            maxLength={10}
            value={enc?.label ?? ''}
            onInput={(e) => {
              const v = (e.currentTarget as HTMLInputElement).value;
              edit((p) => ((p.encoder ??= {}).label = v));
            }}
          />
        </label>
      )}
    </div>
  );
}
