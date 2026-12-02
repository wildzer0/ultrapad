import { describe, expect, it } from 'vitest';

import {
  buildBundle, decodeShare, encodeShare, parseExchange, planImport, resolveImport, shareCodeFromHash, shareUrl,
} from './exchange';
import { iconToFile, type PadIcon } from './padIcons';
import { MAX_PROFILES, newProfile } from './profile';

const profile = (id: string, name = id) => newProfile(id, name);

describe('parseExchange', () => {
  it('accepts a single profile, a bundle and a backup', () => {
    expect(parseExchange(profile('a')).kind).toBe('profile');
    expect(parseExchange(buildBundle([profile('a'), profile('b')])).profiles).toHaveLength(2);
    const backup = { format: 'macropad-backup', version: 1, settings: { os: 'mac' }, profiles: [profile('a')] };
    const parsed = parseExchange(backup);
    expect(parsed.kind).toBe('backup');
    expect(parsed.settings).toEqual({ os: 'mac' });
  });

  it('keeps the valid profiles and reports the others', () => {
    const broken = { ...profile('bad'), keys: [] };
    const parsed = parseExchange(buildBundle([profile('a'), broken as never, profile('a')]));
    expect(parsed.profiles.map((p) => p.id)).toEqual(['a']);
    expect(parsed.problems).toHaveLength(2);
  });

  it('rejects anything else', () => {
    expect(() => parseExchange([])).toThrow();
    expect(() => parseExchange({ hello: 1 })).toThrow();
  });
});

describe('resolveImport', () => {
  const incoming = [profile('a'), profile('b')];

  it('overwrites an existing id in place and appends the new ones', () => {
    const items = planImport(incoming, ['a', 'x']);
    const result = resolveImport(items, ['a', 'x'], 'overwrite');
    expect(result.toWrite.map((p) => p.id)).toEqual(['a', 'b']);
    expect(result.order).toEqual(['a', 'x', 'b']);
  });

  it('keeps both by giving the copy a new id', () => {
    const items = planImport(incoming, ['a']);
    const result = resolveImport(items, ['a'], 'keep-both');
    expect(result.toWrite.map((p) => p.id)).toEqual(['a-2', 'b']);
    expect(result.order).toEqual(['a', 'a-2', 'b']);
  });

  it('skips unselected profiles and those beyond the limit', () => {
    const items = planImport(incoming, []);
    items[0].selected = false;
    expect(resolveImport(items, [], 'overwrite').toWrite.map((p) => p.id)).toEqual(['b']);
    const full = Array.from({ length: MAX_PROFILES }, (_, n) => `p${n}`);
    const result = resolveImport(planImport(incoming, full), full, 'overwrite');
    expect(result.toWrite).toHaveLength(0);
    expect(result.skipped).toHaveLength(2);
  });
});

describe('custom icons in files', () => {
  const icon: PadIcon = { id: 'logo', format: 'mask', w: 8, h: 8, data: Uint8Array.from({ length: 64 }, (_, n) => n) };

  it('a bundle without icons stays version 1, with icons it is version 2 and reads back', () => {
    expect(buildBundle([profile('a')]).version).toBe(1);
    const bundle = buildBundle([profile('a')], [icon]);
    expect(bundle.version).toBe(2);
    expect(bundle.icons).toEqual([iconToFile(icon)]);
    const parsed = parseExchange(JSON.parse(JSON.stringify(bundle)));
    expect(parsed.icons).toEqual([icon]);
    expect(parsed.problems).toEqual([]);
  });

  it('a backup carries icons too, and bad ones are reported, not imported', () => {
    const backup = { format: 'macropad-backup', version: 2, profiles: [profile('a')], icons: [iconToFile(icon), { ...iconToFile(icon), id: 'BAD' }, iconToFile(icon)] };
    const parsed = parseExchange(backup);
    expect(parsed.icons).toHaveLength(1);
    expect(parsed.problems.some((p) => /icona non valida: BAD/.test(p))).toBe(true);
  });

  it('files from before icons have none', () => {
    expect(parseExchange(buildBundle([profile('a')])).icons).toEqual([]);
  });
});

describe('share links', () => {
  it('round-trips through the compressed code', async () => {
    const original = [profile('a', 'Uno'), profile('b', 'Due')];
    const code = await encodeShare(original);
    expect(code).toMatch(/^[A-Za-z0-9_-]+$/);
    const parsed = await decodeShare(code);
    expect(parsed.profiles).toEqual(original);
  });

  it('fails clearly on a damaged code', async () => {
    await expect(decodeShare('AAAA')).rejects.toThrow(/link/);
  });

  it('builds and reads the URL hash', () => {
    const url = shareUrl('https://x.test/app/#old', 'abc_-1');
    expect(url).toBe('https://x.test/app/#share=abc_-1');
    expect(shareCodeFromHash('#share=abc_-1')).toBe('abc_-1');
    expect(shareCodeFromHash('#other')).toBeNull();
  });
});
