/**
 * Macro recorder: turns what was typed on the PC keyboard into the steps of a `seq` action.
 * Pure logic (no DOM): the component feeds it raw key events with timestamps.
 *
 * - Printable characters typed without Ctrl/Alt/Meta become `text` steps (consecutive characters typed
 *   at normal speed are merged into one), so they follow the PC layout setting on the pad.
 * - Everything else (Enter, arrows, F-keys, Ctrl+C...) becomes a `keys` step from KeyboardEvent.code.
 * - A pause of 100 ms or more between two steps becomes a `delay` step (rounded to 10 ms, at most 5000).
 */
import { codeToKeyName, codeToModifier, formatCombo, MODIFIERS, toPrimary, type Combo, type Modifier } from './keys';
import type { Step } from './types';

export interface RawKey {
  type: 'down' | 'up';
  /** KeyboardEvent.code */
  code: string;
  /** KeyboardEvent.key (the produced character for printable keys) */
  key: string;
  /** AltGr was held (so Ctrl+Alt do not mean a shortcut but a character such as @ or #). */
  altGraph?: boolean;
  /** Milliseconds, any origin. */
  t: number;
}

export const MIN_DELAY_MS = 100;
export const MAX_DELAY_MS = 5000;
/** Characters typed closer than this are one `text` step. */
export const TEXT_MERGE_MS = 600;
export const MAX_TEXT = 120;

export interface RecordedMacro {
  steps: Step[];
  /** Steps that did not fit in `maxSteps` were dropped. */
  truncated: boolean;
}

type Chord = { t: number; text: string } | { t: number; combo: Combo };

function chordsOf(events: RawKey[], usePrimary: boolean): Chord[] {
  const mods = new Set<Exclude<Modifier, 'PRIMARY'>>();
  const chords: Chord[] = [];
  for (const e of events) {
    const modifier = codeToModifier(e.code);
    if (modifier) {
      if (e.type === 'down') mods.add(modifier);
      else mods.delete(modifier);
      continue;
    }
    if (e.type !== 'down') continue;
    const shortcut = mods.has('CTRL') || mods.has('ALT') || mods.has('GUI');
    if (e.key.length === 1 && (!shortcut || e.altGraph)) {
      chords.push({ t: e.t, text: e.key });
      continue;
    }
    const name = codeToKeyName(e.code);
    if (!name) continue;
    let combo: Combo = { mods: MODIFIERS.filter((m) => mods.has(m as never)), keys: [name] };
    if (usePrimary) combo = toPrimary(combo);
    chords.push({ t: e.t, combo });
  }
  return chords;
}

export function buildMacro(events: RawKey[], usePrimary: boolean, maxSteps: number): RecordedMacro {
  const steps: Step[] = [];
  let lastT: number | null = null;
  let lastWasText = false;
  for (const chord of chordsOf(events, usePrimary)) {
    const gap = lastT === null ? 0 : chord.t - lastT;
    lastT = chord.t;
    const previous = steps[steps.length - 1];
    if ('text' in chord) {
      if (lastWasText && previous?.type === 'text' && gap <= TEXT_MERGE_MS && previous.text.length < MAX_TEXT) {
        previous.text += chord.text;
        continue;
      }
    }
    if (gap >= MIN_DELAY_MS) steps.push({ type: 'delay', ms: Math.min(MAX_DELAY_MS, Math.round(gap / 10) * 10) });
    if ('text' in chord) {
      steps.push({ type: 'text', text: chord.text });
      lastWasText = true;
    } else {
      steps.push({ type: 'keys', keys: formatCombo(chord.combo) });
      lastWasText = false;
    }
  }
  // A trailing pause is not part of the macro; leading ones never exist.
  while (steps.length && steps[steps.length - 1].type === 'delay') steps.pop();
  return { steps: steps.slice(0, maxSteps), truncated: steps.length > maxSteps };
}
