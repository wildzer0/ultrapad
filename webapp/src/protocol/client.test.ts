import { beforeEach, describe, expect, it } from 'vitest';

import { MAX_ICONS, type PadIcon } from '../model/padIcons';
import { newProfile, normalizeProfile } from '../model/profile';
import { PROTO } from '../model/types';
import { PadClient, PadError, ProtocolMismatch } from './client';
import { MockPad } from './mockPad';

let pad: MockPad;
let client: PadClient;

beforeEach(() => {
  pad = new MockPad();
  client = new PadClient(pad);
});

describe('PadClient against MockPad', () => {
  it('reports an old firmware as a protocol mismatch carrying the pad version', async () => {
    const old = new MockPad();
    old.protoOverride = 1;
    const error = await new PadClient(old).info().catch((e: unknown) => e);
    expect(error).toBeInstanceOf(ProtocolMismatch);
    expect((error as ProtocolMismatch).padProto).toBe(1);
  });

  it('reads info and checks the protocol', async () => {
    const info = await client.info();
    expect(info.proto).toBe(PROTO);
    expect(info.icons).toContain('bug');
  });

  it('lists, reads, saves and deletes profiles', async () => {
    const list = await client.list();
    expect(list.profiles.length).toBeGreaterThanOrEqual(5);
    const p = await client.getProfile(list.active);
    expect(p.keys).toHaveLength(9);

    const mine = normalizeProfile(newProfile('mine', 'Mine'));
    await client.putProfile(mine);
    expect((await client.list()).profiles.map((x) => x.id)).toContain('mine');
    await client.deleteProfile('mine');
    expect((await client.list()).profiles.map((x) => x.id)).not.toContain('mine');
  });

  it('reports validation errors with the field path', async () => {
    const bad = normalizeProfile(newProfile('bad', 'Bad'));
    bad.keys[2].tap = { type: 'keys', keys: 'NOPE' };
    await expect(client.putProfile(bad)).rejects.toMatchObject({ code: 'validation', path: 'keys[2].tap.keys' });
  });

  it('reorders profiles and refuses incomplete orders', async () => {
    const ids = (await client.list()).profiles.map((p) => p.id).reverse();
    await client.setOrder(ids);
    expect((await client.list()).profiles.map((p) => p.id)).toEqual(ids);
    await expect(client.setOrder([ids[0]])).rejects.toBeInstanceOf(PadError);
  });

  it('reads and changes settings', async () => {
    await client.setSettings({ os: 'mac', brightness: 40 });
    const s = await client.getSettings();
    expect(s.os).toBe('mac');
    expect(s.brightness).toBe(40);
    await expect(client.setSettings({ brightness: 1 })).rejects.toMatchObject({ code: 'validation' });
  });

  it('accepts the map as the Home style and refuses unknown ones', async () => {
    await client.setSettings({ home: 'map' });
    expect((await client.getSettings()).home).toBe('map');
    await expect(client.setSettings({ home: 'bogus' as never })).rejects.toMatchObject({ code: 'validation' });
  });

  it('delivers events', async () => {
    const seen: string[] = [];
    client.onEvent = (e) => seen.push(e.evt);
    pad.simulateKey(5, 'down');
    pad.simulateEncoder(1);
    await Promise.resolve();
    await Promise.resolve();
    expect(seen).toEqual(['key', 'enc']);
  });

  it('turns test mode on and off', async () => {
    await client.setTestMode(true);
    expect(pad.testMode).toBe(true);
    await client.setTestMode(false);
    expect(pad.testMode).toBe(false);
  });

  it('rejects calls when the link closes', async () => {
    let closed = false;
    client.onClose = () => (closed = true);
    const slow = new MockPad();
    slow.write = async () => {}; // never answers
    const c = new PadClient(slow);
    const call = c.call('info', {}, 5000);
    await slow.close();
    await expect(call).rejects.toMatchObject({ code: 'closed' });
    expect(closed).toBe(false);
  });

  it('times out when the pad does not answer', async () => {
    const silent = new MockPad();
    silent.write = async () => {};
    const c = new PadClient(silent);
    await expect(c.call('info', {}, 20)).rejects.toMatchObject({ code: 'timeout' });
  });

  it('uploads, lists, reads back and deletes custom icons, in chunks', async () => {
    const color: PadIcon = { id: 'pic', format: 'color', w: 48, h: 48, data: Uint8Array.from({ length: 6912 }, (_, n) => (n * 13) % 256) };
    await client.iconPut(color); // 6912 bytes: four chunks
    const mask: PadIcon = { id: 'ring', format: 'mask', w: 24, h: 24, data: Uint8Array.from({ length: 576 }, (_, n) => n % 256) };
    await client.iconPut(mask); // one chunk
    const list = await client.iconList();
    expect(list.max).toBe(MAX_ICONS);
    expect(list.icons.map((i) => i.id).sort()).toEqual(['pic', 'ring']);
    expect(await client.iconGet('pic')).toEqual(color);
    expect(await client.iconGet('ring')).toEqual(mask);
    await client.iconDelete('ring');
    expect((await client.iconList()).icons.map((i) => i.id)).toEqual(['pic']);
  });

  it('rejects bad icons the way the firmware does', async () => {
    const bad = (e: unknown) => (e as PadError).code;
    const icon: PadIcon = { id: 'x', format: 'mask', w: 8, h: 8, data: new Uint8Array(64) };
    expect(bad(await client.iconPut({ ...icon, id: 'BAD' }).catch((e: unknown) => e))).toBe('bad_request');
    expect(bad(await client.iconPut({ ...icon, w: 49 }).catch((e: unknown) => e))).toBe('validation');
    expect(bad(await client.iconPut({ ...icon, data: new Uint8Array(10) }).catch((e: unknown) => e))).toBe('validation');
    expect(bad(await client.iconGet('nope').catch((e: unknown) => e))).toBe('not_found');
    expect(bad(await client.iconDelete('nope').catch((e: unknown) => e))).toBe('not_found');
  });

  it('refuses a 33rd icon but replaces an existing one', async () => {
    const icon = (id: string, fill: number): PadIcon => ({ id, format: 'mask', w: 8, h: 8, data: new Uint8Array(64).fill(fill) });
    for (let n = 0; n < MAX_ICONS; n++) await client.iconPut(icon(`i${n}`, 1));
    expect(((await client.iconPut(icon('extra', 1)).catch((e: unknown) => e)) as PadError).code).toBe('failed');
    await client.iconPut(icon('i3', 9));
    expect((await client.iconGet('i3')).data[0]).toBe(9);
  });

  it('validates the screensaver and timer colour settings', async () => {
    await client.setSettings({ standby: 'text', standby_text: 'Hi', standby_icon: 'custom:logo', standby_color: '#00ff80', standby_level: 40, timer_work: '#123456', timer_rest: '' });
    const s = await client.getSettings();
    expect(s.standby).toBe('text');
    expect(s.timer_work).toBe('#123456');
    for (const bad of [{ standby: 'disco' }, { standby_text: 'thirteen chars' }, { standby_text: 'a"b' }, { standby_icon: 'nope' }, { standby_color: 'red' },
      { standby_level: 4 }, { standby_level: 61 }, { timer_done: '#000000' }, { timer_work: 'blue' }]) {
      const e = await client.setSettings(bad as never).catch((x: unknown) => x);
      expect((e as PadError).code, JSON.stringify(bad)).toBe('validation');
    }
    expect((await client.getSettings()).standby).toBe('text');
  });

  it('stores the user\'s own timers and rejects bad lists', async () => {
    await client.setSettings({ timer_presets: [240, 90] });
    expect((await client.getSettings()).timer_presets).toEqual([240, 90]);
    for (const bad of [[4], [43201], [1, 2, 3, 4, 5, 6, 7], [10.5], 'x']) {
      const e = await client.setSettings({ timer_presets: bad as never }).catch((x: unknown) => x);
      expect((e as PadError).code, JSON.stringify(bad)).toBe('validation');
    }
    expect((await client.getSettings()).timer_presets).toEqual([240, 90]);
  });
});
