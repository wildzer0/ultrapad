/**
 * Firmware releases published next to the web app (written at deploy time by tools/collect_firmware.py):
 * ./firmware/index.json lists the last releases and ./firmware/<tag>.uf2 holds each file. Same origin as the
 * page, so no cross-site download is involved. Missing or broken index = no list (the file picker still works).
 */
export interface FirmwareRelease {
  tag: string;
  name: string;
  date: string; // YYYY-MM-DD
  file: string;
  bytes: number;
}

type Fetcher = (input: string) => Promise<Pick<Response, 'ok' | 'json' | 'arrayBuffer'>>;

const BASE = './firmware/';

/** Keep only well-formed entries; the file name must be a plain name (no path tricks). */
export function parseIndex(data: unknown): FirmwareRelease[] {
  if (!Array.isArray(data)) return [];
  return data.flatMap((raw): FirmwareRelease[] => {
    const r = raw as Partial<FirmwareRelease> | null;
    if (!r || typeof r.tag !== 'string' || typeof r.file !== 'string' || !/^[\w.-]+\.uf2$/.test(r.file)) return [];
    return [{
      tag: r.tag,
      name: typeof r.name === 'string' && r.name ? r.name : r.tag,
      date: typeof r.date === 'string' ? r.date : '',
      file: r.file,
      bytes: typeof r.bytes === 'number' ? r.bytes : 0,
    }];
  });
}

export async function loadReleases(fetcher: Fetcher = (url) => fetch(url, { cache: 'no-cache' })): Promise<FirmwareRelease[]> {
  try {
    const response = await fetcher(`${BASE}index.json`);
    return response.ok ? parseIndex(await response.json()) : [];
  } catch {
    return [];
  }
}

export async function downloadRelease(release: FirmwareRelease, fetcher: Fetcher = (url) => fetch(url)): Promise<Uint8Array> {
  const response = await fetcher(`${BASE}${release.file}`);
  if (!response.ok) throw new Error(`Download non riuscito (${release.tag}).`);
  return new Uint8Array(await response.arrayBuffer());
}
