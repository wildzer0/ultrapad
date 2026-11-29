/**
 * Editor for one action: type selector + the fields of that type. Used for key/encoder
 * slots and, recursively, for the steps of a sequence.
 */
import { isValidCombo } from '../model/keys';
import { MEDIA_CODES } from '../model/keys';
import { describeAction } from '../model/profile';
import type { Action, MediaCode, SimpleAction, Step } from '../model/types';
import { LIMITS } from '../model/validate';
import { useStore, getState, setUsePrimary } from '../store';
import { KeyRecorder } from './KeyRecorder';
import { MEDIA_LABELS, TYPE_LABELS } from './strings';

type AnyAction = Action | Step;

interface Props {
  action: AnyAction | undefined;
  onChange: (a: AnyAction) => void;
  /** Inside a sequence: no nested sequences, but a delay step is allowed. */
  inSeq?: boolean;
}

function blank(type: string, profileIds: string[]): AnyAction {
  switch (type) {
    case 'keys': return { type: 'keys', keys: '' };
    case 'text': return { type: 'text', text: '' };
    case 'seq': return { type: 'seq', steps: [{ type: 'keys', keys: '' }] };
    case 'media': return { type: 'media', code: 'PLAY_PAUSE' };
    case 'mouse': return { type: 'mouse', scroll: -1 };
    case 'profile': return { type: 'profile', target: profileIds.length ? 'next' : 'next' };
    case 'delay': return { type: 'delay', ms: 100 };
    default: return { type: 'none' };
  }
}

export function ActionFields({ action, onChange, inSeq }: Props) {
  const s = useStore();
  const a: AnyAction = action ?? { type: 'none' };
  const types = inSeq
    ? ['none', 'keys', 'text', 'media', 'mouse', 'profile', 'delay']
    : ['none', 'keys', 'text', 'seq', 'media', 'mouse', 'profile'];

  return (
    <div class="fields">
      <select
        value={a.type}
        onChange={(e) => onChange(blank((e.currentTarget as HTMLSelectElement).value, s.metas.map((m) => m.id)))}
      >
        {types.map((t) => (
          <option value={t}>{TYPE_LABELS[t]}</option>
        ))}
      </select>

      {a.type === 'keys' && (
        <div class="stack">
          <div class="row">
            <input
              class={a.keys && !isValidCombo(a.keys) ? 'invalid' : ''}
              value={a.keys}
              placeholder="es. PRIMARY+SHIFT+P"
              onInput={(e) => onChange({ type: 'keys', keys: (e.currentTarget as HTMLInputElement).value.toUpperCase() })}
            />
            <KeyRecorder usePrimary={s.usePrimary} onResult={(keys) => onChange({ type: 'keys', keys })} />
          </div>
          <label class="check">
            <input type="checkbox" checked={s.usePrimary} onChange={(e) => setUsePrimary((e.currentTarget as HTMLInputElement).checked)} />
            Usa PRIMARY al posto di Ctrl/Cmd (il profilo funziona su Windows, Mac e Linux)
          </label>
          {a.keys && !isValidCombo(a.keys) && <p class="hint error">Combinazione non valida.</p>}
        </div>
      )}

      {a.type === 'text' && (
        <div class="stack">
          <textarea
            rows={3}
            maxLength={LIMITS.maxTextLen}
            value={a.text}
            placeholder="Testo da scrivere"
            onInput={(e) => onChange({ type: 'text', text: (e.currentTarget as HTMLTextAreaElement).value })}
          />
          <p class="hint">{a.text.length}/{LIMITS.maxTextLen} caratteri. Dipende dal layout della tastiera del PC (Impostazioni).</p>
        </div>
      )}

      {a.type === 'media' && (
        <select value={a.code} onChange={(e) => onChange({ type: 'media', code: (e.currentTarget as HTMLSelectElement).value as MediaCode })}>
          {MEDIA_CODES.map((c) => (
            <option value={c}>{MEDIA_LABELS[c]}</option>
          ))}
        </select>
      )}

      {a.type === 'mouse' && <MouseFields a={a} onChange={onChange} />}

      {a.type === 'profile' && (
        <select value={a.target} onChange={(e) => onChange({ type: 'profile', target: (e.currentTarget as HTMLSelectElement).value })}>
          <option value="next">Profilo successivo</option>
          <option value="prev">Profilo precedente</option>
          {s.metas.map((m) => (
            <option value={m.id}>{m.name}</option>
          ))}
        </select>
      )}

      {a.type === 'delay' && (
        <div class="row">
          <input type="number" min={0} max={5000} step={10} value={a.ms}
            onInput={(e) => onChange({ type: 'delay', ms: Math.max(0, Math.min(5000, Number((e.currentTarget as HTMLInputElement).value) || 0)) })} />
          <span class="hint">millisecondi (0–5000)</span>
        </div>
      )}

      {a.type === 'seq' && <SeqFields steps={a.steps} onChange={(steps) => onChange({ type: 'seq', steps })} />}
    </div>
  );
}

function MouseFields({ a, onChange }: { a: Extract<SimpleAction, { type: 'mouse' }>; onChange: (a: AnyAction) => void }) {
  const mode = a.click ? 'click' : a.hscroll !== undefined ? 'hscroll' : 'scroll';
  return (
    <div class="row">
      <select value={mode} onChange={(e) => {
        const m = (e.currentTarget as HTMLSelectElement).value;
        onChange(m === 'click' ? { type: 'mouse', click: 'left' } : m === 'hscroll' ? { type: 'mouse', hscroll: 1 } : { type: 'mouse', scroll: -1 });
      }}>
        <option value="scroll">Scorrimento verticale</option>
        <option value="hscroll">Scorrimento orizzontale</option>
        <option value="click">Click</option>
      </select>
      {mode === 'click' ? (
        <select value={a.click} onChange={(e) => onChange({ type: 'mouse', click: (e.currentTarget as HTMLSelectElement).value as 'left' | 'right' | 'middle' })}>
          <option value="left">Sinistro</option>
          <option value="right">Destro</option>
          <option value="middle">Centrale</option>
        </select>
      ) : (
        <input type="number" min={-127} max={127} value={a.scroll ?? a.hscroll ?? 0}
          onInput={(e) => {
            const v = Math.max(-127, Math.min(127, Number((e.currentTarget as HTMLInputElement).value) || 0));
            onChange(mode === 'hscroll' ? { type: 'mouse', hscroll: v } : { type: 'mouse', scroll: v });
          }} />
      )}
    </div>
  );
}

function SeqFields({ steps, onChange }: { steps: Step[]; onChange: (s: Step[]) => void }) {
  const move = (i: number, d: number) => {
    const j = i + d;
    if (j < 0 || j >= steps.length) return;
    const next = [...steps];
    [next[i], next[j]] = [next[j], next[i]];
    onChange(next);
  };
  return (
    <div class="seq">
      {steps.map((st, i) => (
        <div class="seq-step" key={i}>
          <div class="seq-num">{i + 1}</div>
          <ActionFields inSeq action={st} onChange={(a) => onChange(steps.map((x, k) => (k === i ? (a as Step) : x)))} />
          <div class="seq-tools">
            <button type="button" class="icon" title="Su" disabled={i === 0} onClick={() => move(i, -1)}>↑</button>
            <button type="button" class="icon" title="Giù" disabled={i === steps.length - 1} onClick={() => move(i, 1)}>↓</button>
            <button type="button" class="icon danger" title="Elimina passo" disabled={steps.length === 1} onClick={() => onChange(steps.filter((_, k) => k !== i))}>✕</button>
          </div>
        </div>
      ))}
      <button type="button" class="btn" disabled={steps.length >= LIMITS.maxSeqLen} onClick={() => onChange([...steps, { type: 'keys', keys: '' }])}>
        + Aggiungi passo ({steps.length}/{LIMITS.maxSeqLen})
      </button>
      <p class="hint">Riassunto: {steps.map((s) => describeAction(s as Action)).join(' → ')}</p>
    </div>
  );
}

export { getState };
