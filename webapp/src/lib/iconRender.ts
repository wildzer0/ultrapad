/**
 * Draws any source (image file, SVG, emoji, text) onto the pad's 48x48 icon canvas and encodes it
 * (model/padIcons.ts). Browser only: it needs a canvas. The firmware never draws vector graphics: SVG is
 * rasterised here, at high resolution first and then scaled down so the edges stay smooth.
 */
import {
  decodeToRgba, encodeColor, encodeMask, ICON_SIZE, type IconFormat, type MaskFrom, type PadIcon,
} from '@/model/padIcons';

export type IconSource =
  | { kind: 'image'; image: HTMLImageElement; name: string }
  | { kind: 'text'; text: string; font: string; color: string; bold: boolean };

export interface RenderOptions {
  /** 1 = the source fits the square; larger crops in. */
  zoom: number;
  /** Shift of the source inside the square, -1..1 (fraction of the icon size). */
  offsetX: number;
  offsetY: number;
  format: IconFormat;
  /** For masks: where the shape comes from. */
  maskFrom: MaskFrom;
}

export const DEFAULT_RENDER: RenderOptions = { zoom: 1, offsetX: 0, offsetY: 0, format: 'mask', maskFrom: 'alpha' };

/** Load a PNG / JPEG / WebP / SVG file as an image. */
export function loadImageFile(file: File): Promise<IconSource> {
  return new Promise((resolve, reject) => {
    const url = URL.createObjectURL(file);
    const image = new Image();
    image.onload = () => {
      // An SVG without width/height reports 0: give it a size so it can be drawn.
      if (!image.naturalWidth) image.width = image.height = 256;
      URL.revokeObjectURL(url);
      resolve({ kind: 'image', image, name: file.name.replace(/\.[^.]+$/, '') });
    };
    image.onerror = () => {
      URL.revokeObjectURL(url);
      reject(new Error('Non riesco a leggere questa immagine'));
    };
    image.src = url;
  });
}

const SUPERSAMPLE = 4;

/** Draw the source, fitted and centred, on a canvas `size` pixels wide (transparent background). */
function drawSource(ctx: CanvasRenderingContext2D, source: IconSource, size: number, options: RenderOptions): void {
  ctx.clearRect(0, 0, size, size);
  ctx.save();
  ctx.translate(size / 2 + options.offsetX * size, size / 2 + options.offsetY * size);
  ctx.scale(options.zoom, options.zoom);
  if (source.kind === 'image') {
    const w = source.image.naturalWidth || source.image.width;
    const h = source.image.naturalHeight || source.image.height;
    const scale = Math.min(size / w, size / h);
    ctx.imageSmoothingQuality = 'high';
    ctx.drawImage(source.image, (-w * scale) / 2, (-h * scale) / 2, w * scale, h * scale);
  } else {
    const weight = source.bold ? 'bold ' : '';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillStyle = source.color;
    // Size the text so that it fits the square, then centre it on its real ink.
    ctx.font = `${weight}${size}px ${source.font}`;
    const width = Math.max(1, ctx.measureText(source.text).width);
    const fitted = Math.min(size, (size * size * 0.92) / width);
    ctx.font = `${weight}${fitted}px ${source.font}`;
    ctx.fillText(source.text, 0, fitted * 0.04);
  }
  ctx.restore();
}

/** The 48x48 RGBA pixels of the source with the given framing. */
export function renderPixels(source: IconSource, options: RenderOptions): ImageData {
  const big = document.createElement('canvas');
  big.width = big.height = ICON_SIZE * SUPERSAMPLE;
  const bigCtx = big.getContext('2d')!;
  drawSource(bigCtx, source, big.width, options);
  const small = document.createElement('canvas');
  small.width = small.height = ICON_SIZE;
  const smallCtx = small.getContext('2d')!;
  smallCtx.imageSmoothingQuality = 'high';
  smallCtx.drawImage(big, 0, 0, ICON_SIZE, ICON_SIZE);
  return smallCtx.getImageData(0, 0, ICON_SIZE, ICON_SIZE);
}

export function encodeIcon(id: string, pixels: ImageData, options: RenderOptions): PadIcon {
  const data = options.format === 'mask'
    ? encodeMask(pixels.data, pixels.width, pixels.height, options.maskFrom)
    : encodeColor(pixels.data, pixels.width, pixels.height);
  return { id, format: options.format, w: pixels.width, h: pixels.height, data };
}

// ---- Icons as pictures for the page (thumbnails, previews) ----------------------------------------------------------

const urlCache = new WeakMap<PadIcon, Map<string, string>>();

/** A PNG data URL of the icon; masks are drawn in `tint`. Empty string where no canvas exists (tests). */
export function iconDataUrl(icon: PadIcon, tint = '#ffffff'): string {
  const key = icon.format === 'mask' ? tint : '';
  let perIcon = urlCache.get(icon);
  if (!perIcon) urlCache.set(icon, (perIcon = new Map()));
  const cached = perIcon.get(key);
  if (cached !== undefined) return cached;
  let url = '';
  try {
    const canvas = document.createElement('canvas');
    canvas.width = icon.w;
    canvas.height = icon.h;
    const ctx = canvas.getContext('2d');
    if (ctx) {
      ctx.putImageData(new ImageData(decodeToRgba(icon, tint) as Uint8ClampedArray<ArrayBuffer>, icon.w, icon.h), 0, 0);
      url = canvas.toDataURL('image/png');
    }
  } catch {
    url = '';
  }
  perIcon.set(key, url);
  return url;
}
