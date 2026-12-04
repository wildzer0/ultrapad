import { describe, expect, it } from 'vitest';

import { DEFAULT_PROFILES } from '../protocol/mockPad';
import { LIBRARY_PROFILES } from './library';
import { newProfile, normalizeProfile, slugify, uniqueId } from './profile';
import type { Profile } from './types';
import { validateProfile } from './validate';
import { clockText, timerSeconds } from '../lib/actionMeta';

describe('shipped profiles', () => {
  it('there are at least 5', () => {
    expect(DEFAULT_PROFILES.length).toBeGreaterThanOrEqual(5);
  });
  for (const p of DEFAULT_PROFILES) {
    it(`${p.id} is valid`, () => {
      expect(validateProfile(p)).toEqual([]);
    });
  }
});

describe('library profiles', () => {
  it('there are at least 5, with ids that do not clash with the shipped ones', () => {
    expect(LIBRARY_PROFILES.length).toBeGreaterThanOrEqual(5);
    const shipped = new Set(DEFAULT_PROFILES.map((p) => p.id));
    expect(LIBRARY_PROFILES.every((p) => !shipped.has(p.id))).toBe(true);
  });
  for (const p of LIBRARY_PROFILES) {
    it(`${p.id} is valid`, () => {
      expect(validateProfile(p)).toEqual([]);
    });
  }
});

describe('timer actions', () => {
  const withTap = (tap: unknown): Profile => {
    const p = newProfile('t', 'T');
    p.keys[0] = { label: 'T', tap: tap as never };
    return p;
  };
  it('accepts every operation, a pomodoro and a length', () => {
    for (const tap of [
      { type: 'timer', op: 'toggle' }, { type: 'timer', op: 'pause' }, { type: 'timer', op: 'reset' },
      { type: 'timer', op: 'start', mode: 'pomodoro' }, { type: 'timer', op: 'start', seconds: 43200 },
      { type: 'seq', steps: [{ type: 'timer', op: 'reset' }, { type: 'keys', keys: 'A' }] },
    ]) expect(validateProfile(withTap(tap))).toEqual([]);
  });
  it('rejects what the firmware rejects', () => {
    for (const tap of [
      { type: 'timer' }, { type: 'timer', op: 'stop' }, { type: 'timer', op: 'start', seconds: 0 },
      { type: 'timer', op: 'start', seconds: 43201 }, { type: 'timer', op: 'start', mode: 'zen' },
      { type: 'timer', op: 'start', mode: 'pomodoro', seconds: 60 }, { type: 'timer', op: 'start', extra: 1 },
    ]) expect(validateProfile(withTap(tap)).length, JSON.stringify(tap)).toBeGreaterThan(0);
  });
});

describe('double taps and combos', () => {
  const key = (code: string) => ({ type: 'keys' as const, keys: code });
  it('accepts tap2, tap3 and combos', () => {
    const p = newProfile('t', 'T');
    p.keys[0] = { label: 'M', tap: key('A'), tap2: key('B'), tap3: key('C') };
    p.combos = [{ keys: [1, 2], action: { type: 'media', code: 'MUTE' } }, { keys: [9, 3], action: key('D') }];
    expect(validateProfile(p)).toEqual([]);
  });
  it('rejects bad pairs the way the firmware does', () => {
    const bad = (combos: unknown) => validateProfile({ ...newProfile('t', 'T'), combos } as Profile).length;
    expect(bad([{ keys: [1, 1], action: key('A') }])).toBeGreaterThan(0);
    expect(bad([{ keys: [1, 2], action: key('A') }, { keys: [2, 1], action: key('B') }])).toBeGreaterThan(0);
    expect(bad([{ keys: [0, 2], action: key('A') }])).toBeGreaterThan(0);
    expect(bad([{ keys: [1, 10], action: key('A') }])).toBeGreaterThan(0);
    expect(bad([{ keys: [1], action: key('A') }])).toBeGreaterThan(0);
    expect(bad(Array.from({ length: 7 }, () => ({ keys: [1, 2], action: key('A') })))).toBeGreaterThan(0);
  });
  it('counts their text and steps against the profile limits', () => {
    const p = newProfile('t', 'T');
    p.combos = [{ keys: [1, 2], action: { type: 'text', text: 'x'.repeat(120) } }];
    p.keys[0].tap2 = { type: 'text', text: 'y'.repeat(120) };
    p.keys[1].tap3 = { type: 'text', text: 'z'.repeat(120) };
    p.keys[2].tap = { type: 'text', text: 'w'.repeat(120) };
    p.keys[3].tap = { type: 'text', text: 'v'.repeat(120) };
    expect(validateProfile(p).some((i) => /troppo testo/.test(i.message))).toBe(true);
  });
  it('normalisation drops empty extras', () => {
    const p = newProfile('t', 'T');
    p.keys[0].tap2 = { type: 'none' };
    p.combos = [];
    const out = normalizeProfile(p);
    expect(out.keys[0].tap2).toBeUndefined();
    expect(out.combos).toBeUndefined();
  });
  it('keeps the name of an action only while the action exists, and refuses names that are too long', () => {
    const p = newProfile('t', 'T');
    p.keys[0].hold = { type: 'keys', keys: 'R' };
    p.keys[0].hold_label = 'Rect';
    p.keys[0].tap2_label = 'orphan'; // no double-tap action: the name goes
    const out = normalizeProfile(p);
    expect(out.keys[0].hold_label).toBe('Rect');
    expect(out.keys[0].tap2_label).toBeUndefined();
    expect(validateProfile(out)).toEqual([]);
    out.keys[0].hold_label = 'far too long for it';
    expect(validateProfile(out).length).toBeGreaterThan(0);
  });
});

describe('repeating sequences', () => {
  const withSeq = (extra: object, count = 1): Profile => {
    const p = newProfile('t', 'T');
    p.keys[0].tap = { type: 'seq', steps: Array.from({ length: count }, () => ({ type: 'keys' as const, keys: 'A' })), ...extra } as never;
    return p;
  };
  it('accepts repeat or loop, not both, and up to 24 steps', () => {
    expect(validateProfile(withSeq({ repeat: 5 }))).toEqual([]);
    expect(validateProfile(withSeq({ loop: 'toggle' }))).toEqual([]);
    expect(validateProfile(withSeq({ loop: 'held' }, 24))).toEqual([]);
    expect(validateProfile(withSeq({ repeat: 2, loop: 'held' })).length).toBeGreaterThan(0);
    expect(validateProfile(withSeq({ repeat: 0 })).length).toBeGreaterThan(0);
    expect(validateProfile(withSeq({ repeat: 256 })).length).toBeGreaterThan(0);
    expect(validateProfile(withSeq({ loop: 'forever' })).length).toBeGreaterThan(0);
    expect(validateProfile(withSeq({}, 25)).length).toBeGreaterThan(0);
  });
  it('counts all the steps of a profile against 64', () => {
    const p = withSeq({}, 24);
    p.keys[1].tap = { type: 'seq', steps: Array.from({ length: 24 }, () => ({ type: 'keys' as const, keys: 'B' })) };
    p.keys[2].tap = { type: 'seq', steps: Array.from({ length: 17 }, () => ({ type: 'keys' as const, keys: 'C' })) };
    expect(validateProfile(p).some((i) => /troppi passi/.test(i.message))).toBe(true);
  });
});

describe('timer durations', () => {
  it('shows a length as the pad does', () => {
    expect(clockText(240)).toBe('4:00');
    expect(clockText(90)).toBe('1:30');
    expect(clockText(5)).toBe('0:05');
    expect(clockText(3905)).toBe('1:05:05');
  });
  it('turns minutes and seconds into a length the pad accepts', () => {
    expect(timerSeconds(4, 0)).toBe(240);
    expect(timerSeconds(0, 5)).toBe(5);
    expect(timerSeconds(720, 0)).toBe(43200);
    expect(timerSeconds(0, 4)).toBeNull();
    expect(timerSeconds(720, 1)).toBeNull();
    expect(timerSeconds(Number.NaN, 0)).toBeNull();
  });
});

describe('validateProfile', () => {
  const base = (): Profile => newProfile('t', 'T');

  it('accepts a fresh profile after normalisation', () => {
    expect(validateProfile(normalizeProfile(base()))).toEqual([]);
  });
  it('rejects a bad id', () => {
    const p = base();
    p.id = 'Bad Id';
    expect(validateProfile(p).some((i) => i.path === 'id')).toBe(true);
  });
  it('rejects 8 keys', () => {
    const p = base();
    p.keys.pop();
    expect(validateProfile(p).length).toBeGreaterThan(0);
  });
  it('rejects an unknown key name with its path', () => {
    const p = base();
    p.keys[3].tap = { type: 'keys', keys: 'CTRL+NOPE' };
    const issues = validateProfile(p);
    expect(issues[0].path).toBe('keys[3].tap.keys');
  });
  it('rejects too much text', () => {
    const p = base();
    for (let i = 0; i < 9; i++) p.keys[i].tap = { type: 'text', text: 'a'.repeat(100) };
    expect(validateProfile(p).some((i) => i.message.includes('troppo testo'))).toBe(true);
  });
  it('rejects nested sequences', () => {
    const p = base();
    p.keys[0].tap = { type: 'seq', steps: [{ type: 'seq', steps: [{ type: 'none' }] } as never] };
    expect(validateProfile(p).length).toBeGreaterThan(0);
  });
  it('accepts a sequence with delay and text', () => {
    const p = base();
    p.keys[0].tap = { type: 'seq', steps: [{ type: 'keys', keys: 'CTRL+A' }, { type: 'delay', ms: 100 }, { type: 'text', text: 'hi' }] };
    expect(validateProfile(p)).toEqual([]);
  });
});

describe('ids', () => {
  it('slugifies', () => {
    expect(slugify('Il mio Profilo!')).toBe('il-mio-profilo');
    expect(slugify('Città')).toBe('citta');
    expect(slugify('***')).toBe('profile');
    expect(slugify('x'.repeat(40)).length).toBeLessThanOrEqual(23);
  });
  it('makes ids unique', () => {
    expect(uniqueId('media', ['media', 'media-2'])).toBe('media-3');
    expect(uniqueId('new', [])).toBe('new');
  });
});
