/**
 * Editor of ONE action: a type picker (icon grid) plus the fields of that type.
 * Used for the key/encoder slots and, with `inSeq`, for the steps of a sequence.
 */
import { ArrowDown, ArrowUp, Plus, Trash2 } from 'lucide-react';

import { KeyRecorder } from '@/components/app/KeyRecorder';
import { MacroRecorder } from '@/components/app/MacroRecorder';
import { Button } from '@/components/ui/button';
import { Input, Textarea } from '@/components/ui/input';
import { Kbd } from '@/components/ui/kbd';
import { Label } from '@/components/ui/label';
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select';
import { Switch } from '@/components/ui/switch';
import { ACTION_TYPES, MEDIA_LABELS, prettyKeys, summary, timerSeconds, TIMER_OPS } from '@/lib/actionMeta';
import { cn } from '@/lib/utils';
import { isValidCombo, MEDIA_CODES } from '@/model/keys';
import type { Action, MediaCode, SimpleAction, Step, TimerOp } from '@/model/types';
import { LIMITS } from '@/model/validate';
import { setUsePrimary, useStore } from '@/store';

type AnyAction = Action | Step;

interface Props {
  action: AnyAction | undefined;
  onChange: (a: AnyAction) => void;
  /** Inside a sequence: no nested sequences, but pauses are allowed, and the picker is a dropdown. */
  inSeq?: boolean;
}

function blank(type: string): AnyAction {
  switch (type) {
    case 'keys': return { type: 'keys', keys: '' };
    case 'text': return { type: 'text', text: '' };
    case 'seq': return { type: 'seq', steps: [{ type: 'keys', keys: '' }] };
    case 'media': return { type: 'media', code: 'PLAY_PAUSE' };
    case 'mouse': return { type: 'mouse', scroll: -1 };
    case 'profile': return { type: 'profile', target: 'next' };
    case 'timer': return { type: 'timer', op: 'toggle' };
    case 'delay': return { type: 'delay', ms: 100 };
    default: return { type: 'none' };
  }
}

export function ActionForm({ action, onChange, inSeq }: Props) {
  const a: AnyAction = action ?? { type: 'none' };
  const types = ACTION_TYPES.filter((t) => !(inSeq && t.type === 'seq'));

  return (
    <div className="flex flex-col gap-4">
      {inSeq ? (
        <Select value={a.type} onValueChange={(v) => onChange(blank(v))}>
          <SelectTrigger aria-label="Tipo di azione"><SelectValue /></SelectTrigger>
          <SelectContent>
            {types.map((t) => <SelectItem key={t.type} value={t.type}>{t.label}</SelectItem>)}
            <SelectItem value="delay">Pausa</SelectItem>
          </SelectContent>
        </Select>
      ) : (
        <div role="radiogroup" aria-label="Tipo di azione" className="grid grid-cols-4 gap-1.5">
          {types.map((t) => {
            const on = a.type === t.type;
            return (
              <button
                key={t.type}
                type="button"
                role="radio"
                aria-checked={on}
                title={t.hint}
                onClick={() => !on && onChange(blank(t.type))}
                className={cn(
                  'press flex flex-col items-center gap-1 rounded-lg border px-1 py-2 text-[11px] font-medium outline-none focus-visible:ring-[3px] focus-visible:ring-ring',
                  on ? 'border-primary/50 bg-primary/10 text-primary' : 'border-border bg-card text-muted-foreground hover:bg-accent hover:text-foreground',
                )}
              >
                <t.icon className="size-4" />
                {t.label}
              </button>
            );
          })}
        </div>
      )}

      {a.type === 'keys' && <KeysFields value={a.keys} onChange={(keys) => onChange({ type: 'keys', keys })} />}

      {a.type === 'text' && (
        <div className="flex flex-col gap-1.5">
          <Textarea
            rows={3}
            maxLength={LIMITS.maxTextLen}
            value={a.text}
            placeholder="Il testo che il pad scrive al posto tuo"
            onChange={(e) => onChange({ type: 'text', text: e.target.value })}
          />
          <p className="tabular text-xs text-muted-foreground">
            {a.text.length}/{LIMITS.maxTextLen} caratteri · dipende dal layout della tastiera (Impostazioni)
          </p>
        </div>
      )}

      {a.type === 'media' && (
        <div className="grid grid-cols-2 gap-1.5">
          {MEDIA_CODES.map((c) => (
            <button
              key={c}
              type="button"
              aria-pressed={a.code === c}
              onClick={() => onChange({ type: 'media', code: c as MediaCode })}
              className={cn(
                'press rounded-lg border px-3 py-2 text-left text-[13px] outline-none focus-visible:ring-[3px] focus-visible:ring-ring',
                a.code === c ? 'border-primary/50 bg-primary/10 font-medium text-primary' : 'border-border bg-card hover:bg-accent',
              )}
            >
              {MEDIA_LABELS[c]}
            </button>
          ))}
        </div>
      )}

      {a.type === 'mouse' && <MouseFields a={a} onChange={onChange} />}

      {a.type === 'profile' && <ProfileTarget value={a.target} onChange={(target) => onChange({ type: 'profile', target })} />}

      {a.type === 'timer' && <TimerFields a={a} onChange={onChange} />}

      {a.type === 'delay' && (
        <div className="flex items-center gap-2">
          <Input
            type="number" min={0} max={5000} step={10} value={a.ms} className="w-28 tabular"
            onChange={(e) => onChange({ type: 'delay', ms: Math.max(0, Math.min(5000, Number(e.target.value) || 0)) })}
          />
          <span className="text-sm text-muted-foreground">millisecondi</span>
        </div>
      )}

      {a.type === 'seq' && <SeqFields a={a} onChange={onChange} />}
    </div>
  );
}

function KeysFields({ value, onChange }: { value: string; onChange: (v: string) => void }) {
  const s = useStore();
  const invalid = value !== '' && !isValidCombo(value);
  return (
    <div className="flex flex-col gap-3">
      <div className="flex min-h-14 items-center gap-1.5 rounded-lg border border-dashed bg-muted/40 px-3 py-2" aria-live="polite">
        {value && !invalid ? (
          prettyKeys(value).map((k, i) => (
            <span key={i} className="flex items-center gap-1.5">
              {i > 0 && <span className="text-xs text-muted-foreground">+</span>}
              <Kbd className="h-8 min-w-8 text-xs">{k}</Kbd>
            </span>
          ))
        ) : (
          <span className="text-sm text-muted-foreground">{invalid ? 'Combinazione non valida' : 'Premi “Registra” e usa la tastiera'}</span>
        )}
        <div className="ml-auto"><KeyRecorder usePrimary={s.usePrimary} onResult={onChange} /></div>
      </div>

      <div className="flex flex-col gap-1.5">
        <Label htmlFor="combo">Oppure scrivila (es. PRIMARY+SHIFT+P)</Label>
        <Input id="combo" value={value} aria-invalid={invalid} className="font-mono text-[13px]" spellCheck={false}
          onChange={(e) => onChange(e.target.value.toUpperCase())} />
      </div>

      <label className="flex items-start gap-3 rounded-lg bg-muted/40 p-3">
        <Switch checked={s.usePrimary} onCheckedChange={setUsePrimary} className="mt-0.5" aria-label="Compatibile con tutti i sistemi" />
        <span className="text-[13px] leading-snug">
          <span className="font-medium">Funziona su Windows, Mac e Linux</span>
          <span className="block text-muted-foreground">Registrando, Ctrl o ⌘ diventano “Ctrl/⌘” e il profilo si adatta al sistema scelto nelle Impostazioni.</span>
        </span>
      </label>
    </div>
  );
}

function ProfileTarget({ value, onChange }: { value: string; onChange: (v: string) => void }) {
  const s = useStore();
  return (
    <Select value={value} onValueChange={onChange}>
      <SelectTrigger aria-label="Profilo di destinazione"><SelectValue /></SelectTrigger>
      <SelectContent>
        <SelectItem value="next">Profilo successivo</SelectItem>
        <SelectItem value="prev">Profilo precedente</SelectItem>
        {s.metas.map((m) => <SelectItem key={m.id} value={m.id}>{m.name}</SelectItem>)}
      </SelectContent>
    </Select>
  );
}

function MouseFields({ a, onChange }: { a: Extract<SimpleAction, { type: 'mouse' }>; onChange: (a: AnyAction) => void }) {
  const mode = a.click ? 'click' : a.hscroll !== undefined ? 'hscroll' : 'scroll';
  return (
    <div className="grid grid-cols-2 gap-2">
      <Select
        value={mode}
        onValueChange={(m) => onChange(m === 'click' ? { type: 'mouse', click: 'left' } : m === 'hscroll' ? { type: 'mouse', hscroll: 1 } : { type: 'mouse', scroll: -1 })}
      >
        <SelectTrigger aria-label="Cosa fa il mouse"><SelectValue /></SelectTrigger>
        <SelectContent>
          <SelectItem value="scroll">Scorrimento verticale</SelectItem>
          <SelectItem value="hscroll">Scorrimento orizzontale</SelectItem>
          <SelectItem value="click">Click</SelectItem>
        </SelectContent>
      </Select>
      {mode === 'click' ? (
        <Select value={a.click} onValueChange={(v) => onChange({ type: 'mouse', click: v as 'left' | 'right' | 'middle' })}>
          <SelectTrigger aria-label="Pulsante"><SelectValue /></SelectTrigger>
          <SelectContent>
            <SelectItem value="left">Sinistro</SelectItem>
            <SelectItem value="right">Destro</SelectItem>
            <SelectItem value="middle">Centrale</SelectItem>
          </SelectContent>
        </Select>
      ) : (
        <Input
          type="number" min={-127} max={127} className="tabular" aria-label="Quantità di scorrimento"
          value={a.scroll ?? a.hscroll ?? 0}
          onChange={(e) => {
            const v = Math.max(-127, Math.min(127, Number(e.target.value) || 0));
            onChange(mode === 'hscroll' ? { type: 'mouse', hscroll: v } : { type: 'mouse', scroll: v });
          }}
        />
      )}
      {mode !== 'click' && <p className="col-span-2 text-xs text-muted-foreground">Numeri negativi: giù / sinistra. Positivi: su / destra.</p>}
    </div>
  );
}

type SeqAction = Extract<Action, { type: 'seq' }>;

/** Keep `repeat` and `loop` exclusive and drop the defaults, so the JSON stays minimal. */
function withRepeat(a: SeqAction, mode: 'once' | 'repeat' | 'toggle' | 'held', times = a.repeat ?? 2): SeqAction {
  const { repeat: _repeat, loop: _loop, ...rest } = a;
  void _repeat; void _loop;
  if (mode === 'repeat') return { ...rest, repeat: Math.max(2, Math.min(255, times)) };
  if (mode === 'toggle' || mode === 'held') return { ...rest, loop: mode };
  return rest;
}

function SeqFields({ a, onChange }: { a: SeqAction; onChange: (a: AnyAction) => void }) {
  const s = useStore();
  const steps = a.steps;
  const setSteps = (next: Step[]) => onChange({ ...a, steps: next });
  const move = (i: number, d: number) => {
    const j = i + d;
    if (j < 0 || j >= steps.length) return;
    const next = [...steps];
    [next[i], next[j]] = [next[j], next[i]];
    setSteps(next);
  };
  const mode = a.loop ?? (a.repeat && a.repeat > 1 ? 'repeat' : 'once');
  const placeholder = steps.length === 1 && steps[0].type === 'keys' && steps[0].keys === '';
  return (
    <div className="flex flex-col gap-2">
      <div className="flex flex-col gap-2 rounded-lg border bg-muted/30 p-2.5">
        <Label htmlFor="seq-mode">Ripetizione</Label>
        <div className="flex flex-wrap items-center gap-2">
          <Select value={mode} onValueChange={(m) => onChange(withRepeat(a, m as 'once' | 'repeat' | 'toggle' | 'held'))}>
            <SelectTrigger id="seq-mode" className="w-64"><SelectValue /></SelectTrigger>
            <SelectContent>
              <SelectItem value="once">Una volta</SelectItem>
              <SelectItem value="repeat">Ripeti un numero di volte</SelectItem>
              <SelectItem value="held">Finché tieni premuto il tasto</SelectItem>
              <SelectItem value="toggle">Avvia e ferma (premi di nuovo)</SelectItem>
            </SelectContent>
          </Select>
          {mode === 'repeat' && (
            <>
              <Input
                type="number" min={2} max={255} value={a.repeat ?? 2} className="w-24 tabular" aria-label="Quante volte"
                onChange={(e) => onChange(withRepeat(a, 'repeat', Number(e.target.value) || 2))}
              />
              <span className="text-sm text-muted-foreground">volte</span>
            </>
          )}
        </div>
        {(mode === 'held' || mode === 'toggle') && (
          <p className="text-xs text-muted-foreground">
            Ogni giro lascia una pausa di 20 ms. {mode === 'toggle' ? 'Si ferma anche premendo la manopola o cambiando profilo.' : 'Con “Esegui al rilascio” e con il doppio/triplo tocco gira una volta sola.'}
          </p>
        )}
      </div>

      <MacroRecorder
        usePrimary={s.usePrimary}
        room={LIMITS.maxSeqLen - (placeholder ? 0 : steps.length)}
        onResult={(recorded) => setSteps(placeholder ? recorded : [...steps, ...recorded])}
      />

      {steps.map((st, i) => (
        <div key={i} className="rounded-lg border bg-muted/30 p-2.5">
          <div className="mb-2 flex items-center gap-2">
            <span className="tabular flex size-5 items-center justify-center rounded-full bg-primary/12 text-[11px] font-semibold text-primary">{i + 1}</span>
            <span className="min-w-0 flex-1 truncate text-xs text-muted-foreground">{st.type === 'delay' ? `${st.ms} ms` : summary(st as Action)}</span>
            <Button variant="ghost" size="icon-sm" aria-label="Sposta su" disabled={i === 0} onClick={() => move(i, -1)}><ArrowUp /></Button>
            <Button variant="ghost" size="icon-sm" aria-label="Sposta giù" disabled={i === steps.length - 1} onClick={() => move(i, 1)}><ArrowDown /></Button>
            <Button variant="ghost" size="icon-sm" aria-label="Elimina passo" disabled={steps.length === 1} onClick={() => setSteps(steps.filter((_, k) => k !== i))}><Trash2 /></Button>
          </div>
          <ActionForm inSeq action={st} onChange={(x) => setSteps(steps.map((y, k) => (k === i ? (x as Step) : y)))} />
        </div>
      ))}
      <Button variant="outline" size="sm" disabled={steps.length >= LIMITS.maxSeqLen} onClick={() => setSteps([...steps, { type: 'keys', keys: '' }])}>
        <Plus /> Aggiungi passo <span className="tabular text-muted-foreground">({steps.length}/{LIMITS.maxSeqLen})</span>
      </Button>
    </div>
  );
}

/** What a timer key does: the operation, and (for start/toggle) which timer: the pad's choice, pomodoro or a length. */
function TimerFields({ a, onChange }: { a: Extract<SimpleAction, { type: 'timer' }>; onChange: (a: AnyAction) => void }) {
  const mode = a.mode ? 'pomodoro' : a.seconds !== undefined ? 'countdown' : 'preset';
  const starts = a.op === 'toggle' || a.op === 'start';
  const setMode = (m: string) => {
    if (m === 'pomodoro') onChange({ type: 'timer', op: a.op, mode: 'pomodoro' });
    else if (m === 'countdown') onChange({ type: 'timer', op: a.op, seconds: a.seconds ?? 300 });
    else onChange({ type: 'timer', op: a.op });
  };
  return (
    <div className="flex flex-col gap-3">
      <Select value={a.op} onValueChange={(op) => onChange({ ...a, op: op as TimerOp })}>
        <SelectTrigger aria-label="Operazione sul timer"><SelectValue /></SelectTrigger>
        <SelectContent>
          {Object.entries(TIMER_OPS).map(([op, label]) => <SelectItem key={op} value={op}>{label}</SelectItem>)}
        </SelectContent>
      </Select>
      {starts && (
        <>
          <Select value={mode} onValueChange={setMode}>
            <SelectTrigger aria-label="Che timer avviare"><SelectValue /></SelectTrigger>
            <SelectContent>
              <SelectItem value="preset">Quello scelto sul pad</SelectItem>
              <SelectItem value="pomodoro">Pomodoro (25 / 5 min)</SelectItem>
              <SelectItem value="countdown">Conto alla rovescia…</SelectItem>
            </SelectContent>
          </Select>
          {mode === 'countdown' && (
            <div className="flex flex-wrap items-center gap-2">
              <Input
                type="number" min={0} max={720} value={Math.floor((a.seconds ?? 300) / 60)} className="w-24 tabular" aria-label="Durata in minuti"
                onChange={(e) => { const t = timerSeconds(Number(e.target.value), (a.seconds ?? 300) % 60); if (t !== null) onChange({ type: 'timer', op: a.op, seconds: t }); }}
              />
              <span className="text-sm text-muted-foreground">min</span>
              <Input
                type="number" min={0} max={59} value={(a.seconds ?? 300) % 60} className="w-20 tabular" aria-label="Durata in secondi"
                onChange={(e) => { const t = timerSeconds(Math.floor((a.seconds ?? 300) / 60), Number(e.target.value)); if (t !== null) onChange({ type: 'timer', op: a.op, seconds: t }); }}
              />
              <span className="text-sm text-muted-foreground">s</span>
            </div>
          )}
        </>
      )}
      <p className="text-xs text-muted-foreground">
        Il tempo corre sul pad, anche a computer bloccato. Per scegliere il timer a mano: menu del pad → Timer.
      </p>
    </div>
  );
}
