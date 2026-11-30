import { beforeEach, describe, expect, it } from 'vitest';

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
});
