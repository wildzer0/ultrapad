import { describe, expect, it } from 'vitest';

import { ComboRecorder, codeToKeyName, formatCombo, isValidCombo, parseCombo, toPrimary } from './keys';

describe('key names', () => {
  it('maps KeyboardEvent.code to firmware names', () => {
    expect(codeToKeyName('KeyP')).toBe('P');
    expect(codeToKeyName('Digit0')).toBe('0');
    expect(codeToKeyName('F11')).toBe('F11');
    expect(codeToKeyName('F25')).toBeNull();
    expect(codeToKeyName('Backquote')).toBe('GRAVE');
    expect(codeToKeyName('ArrowUp')).toBe('UP');
    expect(codeToKeyName('ShiftLeft')).toBeNull();
  });
});

describe('combos', () => {
  it('parses and formats in canonical order', () => {
    const c = parseCombo('shift+primary+p')!;
    expect(formatCombo(c)).toBe('PRIMARY+SHIFT+P');
  });
  it('accepts aliases', () => {
    expect(formatCombo(parseCombo('cmd+return')!)).toBe('GUI+ENTER');
  });
  it('rejects bad input', () => {
    for (const bad of ['', 'CTRL', 'CTRL+', 'A++B', 'NOPE', 'F25', 'A+B+C+D+E']) {
      expect(isValidCombo(bad), bad).toBe(false);
    }
  });
  it('converts CTRL or GUI to PRIMARY, but not both', () => {
    expect(formatCombo(toPrimary(parseCombo('CTRL+SHIFT+P')!))).toBe('PRIMARY+SHIFT+P');
    expect(formatCombo(toPrimary(parseCombo('GUI+C')!))).toBe('PRIMARY+C');
    expect(formatCombo(toPrimary(parseCombo('CTRL+GUI+C')!))).toBe('CTRL+GUI+C');
    expect(formatCombo(toPrimary(parseCombo('SHIFT+C')!))).toBe('SHIFT+C');
  });
});

describe('ComboRecorder', () => {
  it('records modifiers + key when the key is released', () => {
    const r = new ComboRecorder(false);
    r.keydown('ControlLeft');
    r.keydown('ShiftLeft');
    r.keydown('KeyP');
    expect(r.result).toBeNull();
    r.keyup('KeyP');
    expect(formatCombo(r.result!)).toBe('CTRL+SHIFT+P');
  });
  it('does not depend on modifier release order', () => {
    const r = new ComboRecorder(false);
    r.keydown('AltLeft');
    r.keydown('F4');
    r.keyup('AltLeft');
    r.keyup('F4');
    expect(formatCombo(r.result!)).toBe('ALT+F4');
  });
  it('uses PRIMARY when asked', () => {
    const r = new ComboRecorder(true);
    r.keydown('MetaLeft');
    r.keydown('KeyC');
    r.keyup('KeyC');
    expect(formatCombo(r.result!)).toBe('PRIMARY+C');
  });
  it('records chords of several keys', () => {
    const r = new ComboRecorder(false);
    r.keydown('KeyA');
    r.keydown('KeyB');
    r.keyup('KeyA');
    expect(r.result).toBeNull();
    r.keyup('KeyB');
    expect(formatCombo(r.result!)).toBe('A+B');
  });
  it('ignores modifier-only presses', () => {
    const r = new ComboRecorder(false);
    r.keydown('ShiftLeft');
    r.keyup('ShiftLeft');
    expect(r.result).toBeNull();
  });
});
