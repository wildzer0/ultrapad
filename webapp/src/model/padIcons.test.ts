import { describe, expect, it } from 'vitest';

import {
  base64ToBytes, bytesToBase64, customIconId, customIconRef, decodeToRgba, encodeColor, encodeMask, iconDataSize,
  iconFromFile, iconToFile, isValidIconId, makeIconId, usedIconIds, type PadIcon,
} from './padIcons';
import { newProfile } from './profile';

const rgba = (...pixels: number[][]) => new Uint8ClampedArray(pixels.flat());

describe('ids and references', () => {
  it('validates ids like the firmware', () => {
    expect(isValidIconId('logo')).toBe(true);
    expect(isValidIconId('a-b_9')).toBe(true);
    expect(isValidIconId('twelve_chars')).toBe(true);
    for (const bad of ['', 'Logo', 'a b', 'thirteen_char', 'é']) expect(isValidIconId(bad)).toBe(false);
  });
  it('turns references into ids and back', () => {
    expect(customIconId('custom:logo')).toBe('logo');
    expect(customIconId('star')).toBeNull();
    expect(customIconId(undefined)).toBeNull();
    expect(customIconRef('logo')).toBe('custom:logo');
  });
  it('makes unique valid ids from names', () => {
    expect(makeIconId('My Logo!', [])).toBe('my-logo');
    expect(makeIconId('My Logo!', ['my-logo'])).toBe('my-logo-2');
    expect(makeIconId('A very long name indeed', []).length).toBeLessThanOrEqual(12);
    expect(isValidIconId(makeIconId('A very long name indeed', ['a-very-long']))).toBe(true);
    expect(makeIconId('', [])).toBe('icon');
    expect(makeIconId('🚀', [])).toBe('icon');
    expect(makeIconId('🚀', ['icon'])).toBe('icon-2');
    expect(makeIconId('émoji ☺', [])).toMatch(/^[a-z0-9_-]+$/);
  });
  it('lists the custom icons a profile uses once each', () => {
    const p = newProfile('t', 'T');
    p.icon = 'custom:a';
    p.keys[0].icon = 'custom:b';
    p.keys[1].icon = 'custom:a';
    p.keys[2].icon = 'star';
    expect(usedIconIds(p).sort()).toEqual(['a', 'b']);
  });
});

describe('pixel encoding', () => {
  it('sizes', () => {
    expect(iconDataSize('mask', 48, 48)).toBe(2304);
    expect(iconDataSize('color', 48, 48)).toBe(6912);
  });
  it('a mask takes the alpha, or the lightness / darkness of opaque pixels', () => {
    const pixels = rgba([255, 0, 0, 128], [255, 255, 255, 255], [0, 0, 0, 255]);
    expect([...encodeMask(pixels, 3, 1)]).toEqual([128, 255, 255]);
    expect([...encodeMask(pixels, 3, 1, 'light')]).toEqual([27, 255, 0]);
    expect([...encodeMask(pixels, 3, 1, 'dark')]).toEqual([101, 0, 255]);
  });
  it('colour is RGB565 little endian, then alpha', () => {
    const data = encodeColor(rgba([255, 0, 0, 255], [0, 255, 0, 128]), 2, 1);
    expect(data).toHaveLength(6);
    expect(data[0] | (data[1] << 8)).toBe(0xf800); // pure red
    expect(data[2] | (data[3] << 8)).toBe(0x07e0); // pure green
    expect([...data.subarray(4)]).toEqual([255, 128]);
  });
  it('decoding a colour icon gives back colours close to the originals', () => {
    const icon: PadIcon = { id: 'x', format: 'color', w: 2, h: 1, data: encodeColor(rgba([255, 0, 0, 255], [10, 200, 90, 77]), 2, 1) };
    const out = decodeToRgba(icon, '#ffffff');
    expect([...out.subarray(0, 4)]).toEqual([255, 0, 0, 255]);
    expect(Math.abs(out[4] - 10)).toBeLessThan(9);
    expect(Math.abs(out[5] - 200)).toBeLessThan(5);
    expect(out[7]).toBe(77);
  });
  it('decoding a mask tints it', () => {
    const icon: PadIcon = { id: 'x', format: 'mask', w: 2, h: 1, data: new Uint8Array([255, 40]) };
    expect([...decodeToRgba(icon, '#102030')]).toEqual([16, 32, 48, 255, 16, 32, 48, 40]);
  });
});

describe('base64 and files', () => {
  it('round-trips bytes, including a big buffer', () => {
    const bytes = Uint8Array.from({ length: 100000 }, (_, i) => i * 7);
    expect(base64ToBytes(bytesToBase64(bytes))).toEqual(bytes);
  });
  it('round-trips an icon through its file form and rejects damaged ones', () => {
    const icon: PadIcon = { id: 'logo', format: 'mask', w: 8, h: 8, data: Uint8Array.from({ length: 64 }, (_, i) => i) };
    expect(iconFromFile(iconToFile(icon))).toEqual(icon);
    const file = iconToFile(icon);
    expect(iconFromFile({ ...file, data: bytesToBase64(new Uint8Array(10)) })).toBeNull(); // wrong size
    expect(iconFromFile({ ...file, id: 'BAD' })).toBeNull();
    expect(iconFromFile({ ...file, format: 'gif' })).toBeNull();
    expect(iconFromFile({ ...file, w: 49 })).toBeNull();
    expect(iconFromFile({ ...file, data: '!!!' })).toBeNull();
    expect(iconFromFile(null)).toBeNull();
  });
});
