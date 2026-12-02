import { describe, expect, it } from 'vitest';

import { downloadRelease, loadReleases, parseIndex } from './releases';

const ok = (body: unknown) => async () => ({ ok: true, json: async () => body, arrayBuffer: async () => new Uint8Array([1, 2, 3]).buffer }) as never;

describe('firmware releases', () => {
  it('reads the index and drops malformed entries', async () => {
    const list = await loadReleases(ok([
      { tag: 'v1.1', name: 'UltraPad 1.1', date: '2026-12-02', file: 'v1.1.uf2', bytes: 10 },
      { tag: 'x', file: '../../etc/passwd' }, // path tricks are refused
      { tag: 'y' },
      { tag: 'v1.0', file: 'v1.0.uf2' },
    ]));
    expect(list.map((r) => r.tag)).toEqual(['v1.1', 'v1.0']);
    expect(list[1].name).toBe('v1.0'); // falls back to the tag
  });

  it('gives an empty list when the index is missing, broken or the network fails', async () => {
    expect(await loadReleases(async () => ({ ok: false }) as never)).toEqual([]);
    expect(await loadReleases(ok({ not: 'an array' }))).toEqual([]);
    expect(await loadReleases(async () => { throw new Error('offline'); })).toEqual([]);
    expect(parseIndex(null)).toEqual([]);
  });

  it('downloads a release file next to the page', async () => {
    const urls: string[] = [];
    const bytes = await downloadRelease({ tag: 'v1.1', name: '', date: '', file: 'v1.1.uf2', bytes: 3 }, async (url) => { urls.push(url); return ok([])() as never; });
    expect(urls).toEqual(['./firmware/v1.1.uf2']);
    expect([...bytes]).toEqual([1, 2, 3]);
    await expect(downloadRelease({ tag: 'v9', name: '', date: '', file: 'v9.uf2', bytes: 0 }, async () => ({ ok: false }) as never)).rejects.toThrow(/v9/);
  });
});
