/** Presentation metadata of the action types: label, icon, one-line summary. */
import { Keyboard, Layers, ListOrdered, Minus, Mouse, Music2, Timer, Type, type LucideIcon } from 'lucide-react';

import type { Action } from '@/model/types';

export interface ActionTypeMeta {
  type: Action['type'];
  label: string;
  hint: string;
  icon: LucideIcon;
}

export const ACTION_TYPES: ActionTypeMeta[] = [
  { type: 'keys', label: 'Scorciatoia', hint: 'Una combinazione di tasti, come Ctrl+C', icon: Keyboard },
  { type: 'text', label: 'Testo', hint: 'Scrive un testo', icon: Type },
  { type: 'seq', label: 'Sequenza', hint: 'Più azioni di fila, con pause', icon: ListOrdered },
  { type: 'media', label: 'Media', hint: 'Volume, play, brano successivo…', icon: Music2 },
  { type: 'mouse', label: 'Mouse', hint: 'Scorrimento o click', icon: Mouse },
  { type: 'profile', label: 'Profilo', hint: 'Passa a un altro profilo', icon: Layers },
  { type: 'timer', label: 'Timer', hint: 'Avvia, ferma o azzera il timer e il pomodoro', icon: Timer },
  { type: 'none', label: 'Niente', hint: 'Il tasto non fa nulla', icon: Minus },
];

export const MEDIA_LABELS: Record<string, string> = {
  VOL_UP: 'Volume +', VOL_DOWN: 'Volume −', MUTE: 'Muto', PLAY_PAUSE: 'Play / Pausa',
  NEXT: 'Traccia successiva', PREV: 'Traccia precedente', BRIGHT_UP: 'Luminosità +', BRIGHT_DOWN: 'Luminosità −',
};

const KEY_WORDS: Record<string, string> = {
  PRIMARY: 'Ctrl/⌘', CTRL: 'Ctrl', SHIFT: 'Shift', ALT: 'Alt', GUI: 'Win/⌘', ESC: 'Esc', ENTER: 'Invio',
  BACKSPACE: '⌫', DELETE: 'Canc', SPACE: 'Spazio', TAB: 'Tab', UP: '↑', DOWN: '↓', LEFT: '←', RIGHT: '→',
  PAGEUP: 'Pag↑', PAGEDOWN: 'Pag↓', GRAVE: '`', MINUS: '−', EQUAL: '=', COMMA: ',', PERIOD: '.', SLASH: '/',
  SEMICOLON: ';', QUOTE: '’', LBRACKET: '[', RBRACKET: ']', BACKSLASH: '\\',
};

/** "PRIMARY+SHIFT+P" -> ["Ctrl/⌘", "Shift", "P"] */
export function prettyKeys(combo: string): string[] {
  return combo.split('+').filter(Boolean).map((k) => KEY_WORDS[k.toUpperCase()] ?? k.toUpperCase());
}

export function typeMeta(a: Action | undefined): ActionTypeMeta {
  return ACTION_TYPES.find((t) => t.type === (a?.type ?? 'none')) ?? ACTION_TYPES[ACTION_TYPES.length - 1];
}

/** Short text for a keycap or a list row. Empty string when nothing is configured. */
export function summary(a: Action | undefined): string {
  if (!a || a.type === 'none') return '';
  switch (a.type) {
    case 'keys': return prettyKeys(a.keys).join(' + ');
    case 'text': return a.text.length > 18 ? `“${a.text.slice(0, 17)}…”` : `“${a.text}”`;
    case 'seq': return `${a.steps.length} passi${a.loop === 'toggle' ? ' · avvia/ferma' : a.loop === 'held' ? ' · finché premuto' : a.repeat && a.repeat > 1 ? ` · ×${a.repeat}` : ''}`;
    case 'media': return MEDIA_LABELS[a.code] ?? a.code;
    case 'mouse':
      if (a.click) return `Click ${a.click === 'left' ? 'sinistro' : a.click === 'right' ? 'destro' : 'centrale'}`;
      return a.hscroll !== undefined ? 'Scorrimento ↔' : a.scroll !== undefined && a.scroll < 0 ? 'Scorri giù' : 'Scorri su';
    case 'timer': return timerSummary(a);
    case 'profile': return a.target === 'next' ? 'Profilo successivo' : a.target === 'prev' ? 'Profilo precedente' : `Profilo ${a.target}`;
  }
}

export const TIMER_OPS: Record<string, string> = { toggle: 'Avvia / pausa', start: 'Avvia', pause: 'Pausa', reset: 'Azzera' };

/** "25 min", "1 h 30", "90 s": a length in seconds, as a person would say it. */
export function secondsText(seconds: number): string {
  if (seconds % 3600 === 0) return `${seconds / 3600} h`;
  if (seconds >= 3600 && seconds % 60 === 0) return `${Math.floor(seconds / 3600)} h ${seconds % 3600 / 60}`;
  if (seconds % 60 === 0) return `${seconds / 60} min`;
  return `${seconds} s`;
}

export function timerSummary(a: Extract<Action, { type: 'timer' }>): string {
  const what = a.mode ? ' pomodoro' : a.seconds ? ` ${secondsText(a.seconds)}` : '';
  return a.op === 'pause' ? 'Timer: pausa' : a.op === 'reset' ? 'Timer: azzera' : `${a.op === 'start' ? 'Avvia' : 'Avvia/pausa'}${what}`;
}

/** "4:00", "1:30", "1:05:00": a length in seconds as a clock (the pad shows the same). */
export function clockText(seconds: number): string {
  const h = Math.floor(seconds / 3600), m = Math.floor((seconds % 3600) / 60), s = seconds % 60;
  return h > 0 ? `${h}:${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}` : `${m}:${String(s).padStart(2, '0')}`;
}

export const MIN_TIMER_S = 5;
export const MAX_TIMER_S = 43200;
export const MAX_CUSTOM_TIMERS = 6;

/** Minutes + seconds typed by the user -> seconds, or null if the pad would refuse it. */
export function timerSeconds(minutes: number, seconds: number): number | null {
  if (!Number.isFinite(minutes) || !Number.isFinite(seconds)) return null;
  const total = Math.round(minutes) * 60 + Math.round(seconds);
  return total >= MIN_TIMER_S && total <= MAX_TIMER_S ? total : null;
}
