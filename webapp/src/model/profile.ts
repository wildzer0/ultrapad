/**
 * Helpers to create, copy and describe profiles. No UI, no I/O.
 */
import type { Action, KeyBinding, Profile } from './types';

export const KEY_COUNT = 9;
export const MAX_PROFILES = 16;
export const MAX_ID_LENGTH = 23;

/** Icon names understood by the firmware (kIconNames in firmware/src/storage/profile.h). */
export const ICONS = [
  'keyboard', 'bug', 'play', 'pause', 'step-over', 'step-into', 'step-out', 'stop',
  'breakpoint', 'media', 'window', 'code', 'home', 'settings', 'edit', 'copy',
  'star', 'volume', 'terminal',
] as const;

/** Approximate glyphs for the on-screen preview (the pad draws LVGL symbols instead). */
export const ICON_GLYPHS: Record<string, string> = {
  keyboard: '⌨', bug: '🐞', play: '▶', pause: '⏸', 'step-over': '⤼', 'step-into': '⤓',
  'step-out': '⤒', stop: '⏹', breakpoint: '●', media: '♫', window: '▣', code: '</>',
  home: '⌂', settings: '⚙', edit: '✎', copy: '⧉', star: '★', volume: '🔊', terminal: '>_',
};

export const DEFAULT_COLOR = '#4C8DFF';

export function emptyKeys(): KeyBinding[] {
  return Array.from({ length: KEY_COUNT }, (_, i) => ({ label: `K${i + 1}` }));
}

export function newProfile(id: string, name: string): Profile {
  return {
    id,
    name,
    icon: 'keyboard',
    color: DEFAULT_COLOR,
    keys: emptyKeys(),
    encoder: { label: '' },
  };
}

export function cloneProfile(p: Profile): Profile {
  return JSON.parse(JSON.stringify(p)) as Profile;
}

/** "My Profile 2" -> "my-profile-2" (valid id: a-z 0-9 - _, max 23). */
export function slugify(name: string): string {
  const s = name
    .toLowerCase()
    .normalize('NFD')
    .replace(/[̀-ͯ]/g, '')
    .replace(/[^a-z0-9_-]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .slice(0, MAX_ID_LENGTH)
    .replace(/-+$/g, '');
  return s || 'profile';
}

/** An id not present in `taken`, derived from `base` ("name", "name-2", "name-3"...). */
export function uniqueId(base: string, taken: Iterable<string>): string {
  const used = new Set(taken);
  let id = slugify(base);
  for (let n = 2; used.has(id); n++) {
    const suffix = `-${n}`;
    id = slugify(base).slice(0, MAX_ID_LENGTH - suffix.length) + suffix;
  }
  return id;
}

/** Short human description of an action, for buttons and labels. */
export function describeAction(a: Action | undefined): string {
  if (!a || a.type === 'none') return '—';
  switch (a.type) {
    case 'keys': return a.keys;
    case 'text': return `testo “${a.text.length > 14 ? a.text.slice(0, 13) + '…' : a.text}”`;
    case 'seq': return `sequenza (${a.steps.length})${a.loop ? ` ${a.loop}` : a.repeat && a.repeat > 1 ? ` ×${a.repeat}` : ''}`;
    case 'media': return a.code;
    case 'mouse':
      if (a.click) return `click ${a.click}`;
      if (a.scroll !== undefined) return `scroll ${a.scroll}`;
      return `scroll orizz. ${a.hscroll ?? 0}`;
    case 'timer': return `timer ${a.op}${a.mode ? ' pomodoro' : a.seconds ? ` ${a.seconds}s` : ''}`;
    case 'profile': return a.target === 'next' ? 'profilo successivo' : a.target === 'prev' ? 'profilo precedente' : `profilo ${a.target}`;
  }
}

/**
 * Whether an action really does something. "None", an emptied shortcut, an empty text or a sequence without steps
 * count as no action: the editor shows them as empty and saving drops them (they would not be valid anyway).
 */
export function hasAction(a: Action | undefined): boolean {
  if (!a || a.type === 'none') return false;
  if (a.type === 'keys') return a.keys.trim() !== '';
  if (a.type === 'text') return a.text !== '';
  if (a.type === 'seq') return a.steps.length > 0;
  return true;
}

/** Remove empty optional fields so the JSON sent to the pad is minimal and valid. */
export function normalizeProfile(p: Profile): Profile {
  const out = cloneProfile(p);
  const clean = (a: Action | undefined): Action | undefined => (hasAction(a) ? a : undefined);
  out.keys = out.keys.map((k) => {
    const nk: KeyBinding = { label: k.label };
    if (k.icon) nk.icon = k.icon;
    if (k.color) nk.color = k.color;
    const tap = clean(k.tap), hold = clean(k.hold), fn = clean(k.fn), tap2 = clean(k.tap2), tap3 = clean(k.tap3);
    if (tap) nk.tap = tap;
    if (tap2) nk.tap2 = tap2;
    if (tap3) nk.tap3 = tap3;
    if (hold) nk.hold = hold;
    if (fn) nk.fn = fn;
    // a name only makes sense while its action exists
    if (hold && k.hold_label) nk.hold_label = k.hold_label;
    if (tap2 && k.tap2_label) nk.tap2_label = k.tap2_label;
    if (tap3 && k.tap3_label) nk.tap3_label = k.tap3_label;
    if (fn && k.fn_label) nk.fn_label = k.fn_label;
    return nk;
  });
  if (out.encoder) {
    const e = out.encoder;
    const ne: NonNullable<Profile['encoder']> = {};
    if (e.label) ne.label = e.label;
    const cw = clean(e.cw), ccw = clean(e.ccw), click = clean(e.click);
    if (cw) ne.cw = cw;
    if (ccw) ne.ccw = ccw;
    if (click) ne.click = click;
    out.encoder = ne;
  }
  if (out.combos && out.combos.length === 0) delete out.combos;
  if (out.trigger !== 'release') delete out.trigger; // press is the default: keep the JSON minimal
  return out;
}
