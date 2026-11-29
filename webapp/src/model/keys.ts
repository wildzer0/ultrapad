/**
 * Key names, combo parsing/formatting and the keyboard recorder (SPEC.md 5.3, 5.4, 8).
 *
 * Names are the ones accepted by the firmware (firmware/src/actions/hid_keys.cpp).
 * Recording uses KeyboardEvent.code (a physical key, independent of the PC layout),
 * which is exactly what the firmware sends.
 */

export const MODIFIERS = ['PRIMARY', 'CTRL', 'SHIFT', 'ALT', 'GUI'] as const;
export type Modifier = (typeof MODIFIERS)[number];

/** Non-letter key names understood by the firmware. */
export const NAMED_KEYS = [
  'ENTER', 'ESC', 'BACKSPACE', 'TAB', 'SPACE', 'MINUS', 'EQUAL', 'LBRACKET', 'RBRACKET',
  'BACKSLASH', 'SEMICOLON', 'QUOTE', 'GRAVE', 'COMMA', 'PERIOD', 'SLASH', 'CAPSLOCK',
  'PRINTSCREEN', 'SCROLLLOCK', 'PAUSE', 'INSERT', 'HOME', 'PAGEUP', 'DELETE', 'END',
  'PAGEDOWN', 'RIGHT', 'LEFT', 'DOWN', 'UP', 'MENU', 'NONUSBACKSLASH',
] as const;

const FKEYS = Array.from({ length: 24 }, (_, i) => `F${i + 1}`);
const LETTERS = Array.from({ length: 26 }, (_, i) => String.fromCharCode(65 + i));
const DIGITS = Array.from({ length: 10 }, (_, i) => String(i));

/** Every accepted key name (case-insensitive in the firmware; we always write upper case). */
export const ALL_KEY_NAMES: readonly string[] = [...LETTERS, ...DIGITS, ...FKEYS, ...NAMED_KEYS];
const KEY_SET = new Set(ALL_KEY_NAMES);
const MOD_ALIASES: Record<string, Modifier> = {
  PRIMARY: 'PRIMARY', CTRL: 'CTRL', CONTROL: 'CTRL', SHIFT: 'SHIFT', ALT: 'ALT', OPTION: 'ALT',
  GUI: 'GUI', CMD: 'GUI', WIN: 'GUI', META: 'GUI',
};
const KEY_ALIASES: Record<string, string> = { RETURN: 'ENTER', ESCAPE: 'ESC' };

export const MEDIA_CODES = [
  'VOL_UP', 'VOL_DOWN', 'MUTE', 'PLAY_PAUSE', 'NEXT', 'PREV', 'BRIGHT_UP', 'BRIGHT_DOWN',
] as const;

/** KeyboardEvent.code -> firmware key name (non-modifier keys). */
export function codeToKeyName(code: string): string | null {
  let m = /^Key([A-Z])$/.exec(code);
  if (m) return m[1];
  m = /^Digit([0-9])$/.exec(code);
  if (m) return m[1];
  m = /^F([0-9]{1,2})$/.exec(code);
  if (m && Number(m[1]) >= 1 && Number(m[1]) <= 24) return `F${Number(m[1])}`;
  const table: Record<string, string> = {
    Enter: 'ENTER', Escape: 'ESC', Backspace: 'BACKSPACE', Tab: 'TAB', Space: 'SPACE',
    Minus: 'MINUS', Equal: 'EQUAL', BracketLeft: 'LBRACKET', BracketRight: 'RBRACKET',
    Backslash: 'BACKSLASH', Semicolon: 'SEMICOLON', Quote: 'QUOTE', Backquote: 'GRAVE',
    Comma: 'COMMA', Period: 'PERIOD', Slash: 'SLASH', CapsLock: 'CAPSLOCK',
    PrintScreen: 'PRINTSCREEN', ScrollLock: 'SCROLLLOCK', Pause: 'PAUSE', Insert: 'INSERT',
    Home: 'HOME', PageUp: 'PAGEUP', Delete: 'DELETE', End: 'END', PageDown: 'PAGEDOWN',
    ArrowRight: 'RIGHT', ArrowLeft: 'LEFT', ArrowDown: 'DOWN', ArrowUp: 'UP',
    ContextMenu: 'MENU', IntlBackslash: 'NONUSBACKSLASH',
  };
  return table[code] ?? null;
}

/** KeyboardEvent.code of a modifier key -> modifier name, or null. */
export function codeToModifier(code: string): Exclude<Modifier, 'PRIMARY'> | null {
  if (code === 'ControlLeft' || code === 'ControlRight') return 'CTRL';
  if (code === 'ShiftLeft' || code === 'ShiftRight') return 'SHIFT';
  if (code === 'AltLeft' || code === 'AltRight') return 'ALT';
  if (code === 'MetaLeft' || code === 'MetaRight' || code === 'OSLeft' || code === 'OSRight') return 'GUI';
  return null;
}

export interface Combo {
  mods: Modifier[];
  keys: string[];
}

/** Parse "PRIMARY+SHIFT+P". @returns null when a token is unknown or there is no key. */
export function parseCombo(text: string): Combo | null {
  const mods = new Set<Modifier>();
  const keys: string[] = [];
  for (const raw of text.split('+')) {
    const t = raw.trim().toUpperCase();
    if (!t) return null;
    if (t === 'PLUS') {
      keys.push('EQUAL'); // the firmware maps PLUS to the EQUAL key (shifted on a US layout)
    } else if (MOD_ALIASES[t]) {
      mods.add(MOD_ALIASES[t]);
    } else {
      const name = KEY_ALIASES[t] ?? t;
      if (!KEY_SET.has(name)) return null;
      keys.push(name);
    }
  }
  if (keys.length === 0 || keys.length > 4) return null;
  return { mods: MODIFIERS.filter((m) => mods.has(m)), keys };
}

/** Format a combo in the canonical order: PRIMARY, CTRL, SHIFT, ALT, GUI, then keys. */
export function formatCombo(c: Combo): string {
  return [...MODIFIERS.filter((m) => c.mods.includes(m)), ...c.keys].join('+');
}

/** True when `text` is a combination the firmware will accept. */
export function isValidCombo(text: string): boolean {
  return parseCombo(text) !== null;
}

/**
 * Replace CTRL (or GUI) with PRIMARY, so a profile works on every OS (SPEC.md 5.4).
 * Only done when exactly one of CTRL / GUI is present.
 */
export function toPrimary(c: Combo): Combo {
  const hasCtrl = c.mods.includes('CTRL');
  const hasGui = c.mods.includes('GUI');
  if (hasCtrl === hasGui) return c; // none or both: ambiguous, leave as typed
  const mods: Modifier[] = c.mods.filter((m) => m !== 'CTRL' && m !== 'GUI');
  return { mods: MODIFIERS.filter((m) => m === 'PRIMARY' || mods.includes(m)), keys: c.keys };
}

/**
 * Records a key combination from keyboard events.
 *
 * The result is ready when every non-modifier key has been released again, so chords
 * (Ctrl+K then K...) and modifier release order do not matter. Feed it keydown/keyup
 * events and read `result` (null until finished).
 */
export class ComboRecorder {
  private mods = new Set<Exclude<Modifier, 'PRIMARY'>>();
  private keys: string[] = [];
  private down = new Set<string>();
  private done = false;
  result: Combo | null = null;

  constructor(private readonly usePrimary: boolean) {}

  /** @returns true if the event was consumed (the caller should preventDefault). */
  keydown(code: string): boolean {
    if (this.done) return true;
    const mod = codeToModifier(code);
    if (mod) {
      this.mods.add(mod);
      return true;
    }
    const key = codeToKeyName(code);
    if (!key) return true; // unknown key: ignore, but do not let the browser act on it
    this.down.add(code);
    if (!this.keys.includes(key) && this.keys.length < 4) this.keys.push(key);
    return true;
  }

  keyup(code: string): void {
    if (this.done || codeToModifier(code)) return;
    this.down.delete(code);
    if (this.down.size === 0 && this.keys.length > 0) {
      let combo: Combo = { mods: MODIFIERS.filter((m) => this.mods.has(m as never)), keys: this.keys };
      if (this.usePrimary) combo = toPrimary(combo);
      this.result = combo;
      this.done = true;
    }
  }

  get finished(): boolean {
    return this.done;
  }
}
