/**
 * Custom icons of the pad (SPEC.md 11, step 8.5): formats, encoding and helpers. Pure logic, no DOM.
 *
 * The pad stores two kinds, both at most 48x48 pixels:
 *   mask  - one alpha byte per pixel; the pad draws it in the colour of the key or profile (like the built-in icons)
 *   color - RGB565 (little endian) for every pixel, then one alpha byte per pixel (LVGL "RGB565A8")
 * Any source (photo, SVG, emoji, text) is first drawn on a 48x48 canvas by lib/iconRender.ts, then encoded here.
 */
import { slugify } from './profile';
import type { Profile } from './types';

export const ICON_SIZE = 48;
export const MAX_ICONS = 32;
export const ICON_ID_MAX = 12;
export const CUSTOM_PREFIX = 'custom:';

export type IconFormat = 'mask' | 'color';

export interface PadIconMeta {
  id: string;
  format: IconFormat;
  w: number;
  h: number;
}

export interface PadIcon extends PadIconMeta {
  data: Uint8Array;
}

/** How many bytes of pixels a w x h icon of this format has. */
export function iconDataSize(format: IconFormat, w: number, h: number): number {
  return format === 'mask' ? w * h : w * h * 3;
}

export function isValidIconId(id: string): boolean {
  return /^[a-z0-9_-]{1,12}$/.test(id);
}

/** "custom:logo" -> "logo"; a built-in name or nothing -> null. */
export function customIconId(ref: string | undefined): string | null {
  return ref && ref.startsWith(CUSTOM_PREFIX) ? ref.slice(CUSTOM_PREFIX.length) : null;
}

export function customIconRef(id: string): string {
  return `${CUSTOM_PREFIX}${id}`;
}

/** An unused id made from a name ("My Logo!" -> "my-logo", "my-logo-2"...), at most 12 characters. */
export function makeIconId(name: string, taken: Iterable<string>): string {
  const used = new Set(taken);
  // A name with no letters or digits (an emoji) would slugify to the generic "profile": call it "icon".
  const hasWord = /[a-z0-9]/.test(name.toLowerCase().normalize('NFD'));
  const base = (hasWord ? slugify(name).slice(0, ICON_ID_MAX).replace(/-+$/g, '') : '') || 'icon';
  if (!used.has(base)) return base;
  for (let n = 2; ; n++) {
    const suffix = `-${n}`;
    const id = base.slice(0, ICON_ID_MAX - suffix.length) + suffix;
    if (!used.has(id)) return id;
  }
}

/** Ids of the custom icons a profile uses (its own and its keys'). */
export function usedIconIds(profile: Profile): string[] {
  const ids = new Set<string>();
  const own = customIconId(profile.icon);
  if (own) ids.add(own);
  for (const key of profile.keys) {
    const id = customIconId(key.icon);
    if (id) ids.add(id);
  }
  return [...ids];
}

// ---- Pixel conversion --------------------------------------------------------------------------------------------

export type MaskFrom = 'alpha' | 'light' | 'dark';

/** The alpha plane of a mask: from the image's own transparency, or from how light / dark each pixel is. */
export function encodeMask(rgba: Uint8ClampedArray | Uint8Array, w: number, h: number, from: MaskFrom = 'alpha'): Uint8Array {
  const out = new Uint8Array(w * h);
  for (let i = 0; i < w * h; i++) {
    const r = rgba[i * 4], g = rgba[i * 4 + 1], b = rgba[i * 4 + 2], a = rgba[i * 4 + 3];
    const luma = Math.round(0.2126 * r + 0.7152 * g + 0.0722 * b);
    out[i] = from === 'alpha' ? a : Math.round(((from === 'light' ? luma : 255 - luma) * a) / 255);
  }
  return out;
}

/** RGB565 plane (little endian), then the alpha plane. */
export function encodeColor(rgba: Uint8ClampedArray | Uint8Array, w: number, h: number): Uint8Array {
  const out = new Uint8Array(w * h * 3);
  for (let i = 0; i < w * h; i++) {
    const r = rgba[i * 4], g = rgba[i * 4 + 1], b = rgba[i * 4 + 2];
    const rgb565 = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
    out[i * 2] = rgb565 & 0xff;
    out[i * 2 + 1] = rgb565 >> 8;
    out[w * h * 2 + i] = rgba[i * 4 + 3];
  }
  return out;
}

export function parseHexColor(hex: string): [number, number, number] {
  const m = /^#?([0-9a-f]{2})([0-9a-f]{2})([0-9a-f]{2})$/i.exec(hex);
  return m ? [parseInt(m[1], 16), parseInt(m[2], 16), parseInt(m[3], 16)] : [255, 255, 255];
}

/** The icon as RGBA pixels, for a preview: masks take `tint`, colour icons keep their colours. */
export function decodeToRgba(icon: PadIcon, tint: string): Uint8ClampedArray {
  const { w, h, data } = icon;
  const out = new Uint8ClampedArray(w * h * 4);
  const [tr, tg, tb] = parseHexColor(tint);
  for (let i = 0; i < w * h; i++) {
    if (icon.format === 'mask') {
      out.set([tr, tg, tb, data[i]], i * 4);
    } else {
      const rgb565 = data[i * 2] | (data[i * 2 + 1] << 8);
      const r = (rgb565 >> 11) & 31, g = (rgb565 >> 5) & 63, b = rgb565 & 31;
      out.set([(r << 3) | (r >> 2), (g << 2) | (g >> 4), (b << 3) | (b >> 2), data[w * h * 2 + i]], i * 4);
    }
  }
  return out;
}

// ---- base64 (for the serial protocol and for files) ----------------------------------------------------------------

export function bytesToBase64(bytes: Uint8Array): string {
  let binary = '';
  for (let i = 0; i < bytes.length; i += 0x8000) binary += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
  return btoa(binary);
}

export function base64ToBytes(text: string): Uint8Array {
  const binary = atob(text);
  return Uint8Array.from(binary, (c) => c.charCodeAt(0));
}

/** The icon as a JSON-friendly object, for backups and exported files. */
export interface IconFile extends PadIconMeta {
  data: string;
}

export function iconToFile(icon: PadIcon): IconFile {
  return { id: icon.id, format: icon.format, w: icon.w, h: icon.h, data: bytesToBase64(icon.data) };
}

/** Read an icon from a file object; null if it is not a valid icon. */
export function iconFromFile(value: unknown): PadIcon | null {
  if (typeof value !== 'object' || value === null) return null;
  const f = value as Partial<IconFile>;
  if (typeof f.id !== 'string' || !isValidIconId(f.id)) return null;
  if (f.format !== 'mask' && f.format !== 'color') return null;
  if (!Number.isInteger(f.w) || !Number.isInteger(f.h) || f.w! < 1 || f.h! < 1 || f.w! > ICON_SIZE || f.h! > ICON_SIZE) return null;
  if (typeof f.data !== 'string') return null;
  let data: Uint8Array;
  try {
    data = base64ToBytes(f.data);
  } catch {
    return null;
  }
  return data.length === iconDataSize(f.format, f.w!, f.h!) ? { id: f.id, format: f.format, w: f.w!, h: f.h!, data } : null;
}
