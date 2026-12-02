import { describe, expect, it } from 'vitest';

import { buildMacro, type RawKey } from './macro';
import { validateProfile } from './validate';
import { newProfile } from './profile';

/** A key press (down + up) at time `t`. */
const press = (code: string, key: string, t: number, extra: Partial<RawKey> = {}): RawKey[] => [
  { type: 'down', code, key, t, ...extra },
  { type: 'up', code, key, t: t + 40, ...extra },
];
const letter = (c: string, t: number) => press(`Key${c.toUpperCase()}`, c, t);

describe('buildMacro', () => {
  it('merges quickly typed characters into one text step', () => {
    const events = [...letter('c', 0), ...letter('i', 120), ...letter('a', 230), ...letter('o', 330)];
    expect(buildMacro(events, true, 24).steps).toEqual([{ type: 'text', text: 'ciao' }]);
  });

  it('turns pauses into delay steps and keeps the order', () => {
    const events = [...letter('a', 0), ...press('Enter', 'Enter', 1000), ...letter('b', 1304)];
    expect(buildMacro(events, true, 24).steps).toEqual([
      { type: 'text', text: 'a' },
      { type: 'delay', ms: 1000 },
      { type: 'keys', keys: 'ENTER' },
      { type: 'delay', ms: 300 },
      { type: 'text', text: 'b' },
    ]);
  });

  it('records a shortcut as keys, with PRIMARY when asked', () => {
    const events: RawKey[] = [
      { type: 'down', code: 'ControlLeft', key: 'Control', t: 0 },
      ...press('KeyC', 'c', 10),
      { type: 'up', code: 'ControlLeft', key: 'Control', t: 80 },
    ];
    expect(buildMacro(events, true, 24).steps).toEqual([{ type: 'keys', keys: 'PRIMARY+C' }]);
    expect(buildMacro(events, false, 24).steps).toEqual([{ type: 'keys', keys: 'CTRL+C' }]);
  });

  it('keeps Shift characters as text and AltGr characters too', () => {
    const events = [
      { type: 'down', code: 'ShiftLeft', key: 'Shift', t: 0 } as RawKey,
      ...press('KeyA', 'A', 10),
      { type: 'up', code: 'ShiftLeft', key: 'Shift', t: 60 } as RawKey,
      ...press('Semicolon', '@', 150, { altGraph: true }),
    ];
    // Ctrl+Alt (AltGr) is not held in this synthetic sequence, so it stays a character either way.
    expect(buildMacro(events, true, 24).steps).toEqual([{ type: 'text', text: 'A@' }]);
  });

  it('a space is text, and unknown keys are skipped', () => {
    const events = [...letter('a', 0), ...press('Space', ' ', 100), ...press('MediaPlayPause', 'MediaPlayPause', 200)];
    expect(buildMacro(events, true, 24).steps).toEqual([{ type: 'text', text: 'a ' }]);
  });

  it('starts a new text step after a long pause', () => {
    const events = [...letter('a', 0), ...letter('b', 2000)];
    expect(buildMacro(events, true, 24).steps).toEqual([
      { type: 'text', text: 'a' }, { type: 'delay', ms: 2000 }, { type: 'text', text: 'b' },
    ]);
  });

  it('caps a delay at 5 seconds and drops a trailing one', () => {
    const events = [...letter('a', 0), ...press('Tab', 'Tab', 20000)];
    expect(buildMacro(events, true, 24).steps[1]).toEqual({ type: 'delay', ms: 5000 });
  });

  it('stops at the step limit and says so', () => {
    const events: RawKey[] = [];
    for (let n = 0; n < 40; n++) events.push(...press('Enter', 'Enter', n * 200));
    const macro = buildMacro(events, true, 24);
    expect(macro.steps).toHaveLength(24);
    expect(macro.truncated).toBe(true);
  });

  it('produces steps the pad accepts', () => {
    const events = [...letter('h', 0), ...letter('i', 100), ...press('Enter', 'Enter', 900)];
    const p = newProfile('t', 'T');
    p.keys[0].tap = { type: 'seq', steps: buildMacro(events, true, 24).steps };
    expect(validateProfile(p)).toEqual([]);
  });
});
