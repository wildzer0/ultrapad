/**
 * Profile exchange: files (single profile, bundle, full backup) and share links.
 * Pure logic, no UI and no I/O besides the browser's compression streams.
 */
import { iconFromFile, iconToFile, type IconFile, type PadIcon } from './padIcons';
import { MAX_ID_LENGTH, MAX_PROFILES, uniqueId } from './profile';
import type { Profile, Settings } from './types';
import { formatIssues, validateProfile } from './validate';

export const BUNDLE_FORMAT = 'macropad-profiles';
export const BACKUP_FORMAT = 'macropad-backup';

/** Longest share link the app offers: browsers and chat apps start to cut URLs beyond this. */
export const MAX_SHARE_LENGTH = 8000;

export interface Incoming {
  profile: Profile;
}

export interface ParsedExchange {
  profiles: Profile[];
  /** Present only in a full backup. */
  settings?: Partial<Settings>;
  /** Custom icons carried by the file (backups and exports made with the file option; never by links). */
  icons: PadIcon[];
  /** One line per profile that was left out because it is not valid. */
  problems: string[];
  kind: 'profile' | 'bundle' | 'backup';
}

function isObject(value: unknown): value is Record<string, unknown> {
  return typeof value === 'object' && value !== null && !Array.isArray(value);
}

/** Read what a file or a link contains. Throws an Error with a user-readable message if it is neither. */
export function parseExchange(json: unknown): ParsedExchange {
  if (!isObject(json)) throw new Error('Il contenuto non è un profilo né un backup');
  const problems: string[] = [];
  let kind: ParsedExchange['kind'];
  let candidates: unknown[];
  let settings: Partial<Settings> | undefined;
  if ((json.format === BACKUP_FORMAT || json.format === BUNDLE_FORMAT) && Array.isArray(json.profiles)) {
    kind = json.format === BACKUP_FORMAT ? 'backup' : 'bundle';
    candidates = json.profiles;
    if (kind === 'backup' && isObject(json.settings)) settings = json.settings as Partial<Settings>;
  } else if (typeof json.id === 'string' && Array.isArray(json.keys)) {
    kind = 'profile';
    candidates = [json];
  } else {
    throw new Error('Il contenuto non è un profilo né un backup');
  }
  const profiles: Profile[] = [];
  const icons: PadIcon[] = [];
  if (Array.isArray(json.icons)) {
    for (const entry of json.icons) {
      const icon = iconFromFile(entry);
      if (icon && !icons.some((x) => x.id === icon.id)) icons.push(icon);
      else if (!icon) problems.push(`icona non valida: ${isObject(entry) && typeof entry.id === 'string' ? entry.id : '(senza id)'}`);
    }
  }
  const seen = new Set<string>();
  for (const candidate of candidates) {
    const profile = candidate as Profile;
    const label = isObject(candidate) && typeof candidate.id === 'string' ? candidate.id : '(senza id)';
    const issues = validateProfile(profile);
    if (issues.length) {
      problems.push(`${label}: ${formatIssues(issues).split('\n')[0]}`);
    } else if (seen.has(profile.id)) {
      problems.push(`${label}: id ripetuto nel file, tenuto solo il primo`);
    } else {
      seen.add(profile.id);
      profiles.push(profile);
    }
  }
  return { profiles, settings, icons, problems, kind };
}

export function buildBundle(
  profiles: Profile[], icons: PadIcon[] = [],
): { format: string; version: number; profiles: Profile[]; icons?: IconFile[] } {
  // Links use version 1 (no icons: they would not fit); files with custom icons use version 2.
  return icons.length ? { format: BUNDLE_FORMAT, version: 2, profiles, icons: icons.map(iconToFile) } : { format: BUNDLE_FORMAT, version: 1, profiles };
}

export type ConflictMode = 'overwrite' | 'keep-both';

export interface ImportItem {
  profile: Profile;
  /** A profile with this id is already on the pad. */
  exists: boolean;
  selected: boolean;
}

export function planImport(profiles: Profile[], existingIds: Iterable<string>): ImportItem[] {
  const existing = new Set(existingIds);
  return profiles.map((profile) => ({ profile, exists: existing.has(profile.id), selected: true }));
}

export interface ImportResult {
  /** Profiles to write, in this order, with their final ids. */
  toWrite: Profile[];
  /** Selected profiles that do not fit (max profiles reached): they are not written. */
  skipped: string[];
  /** Ids to keep at the end of the order list: existing ones first, new ones after. */
  order: string[];
}

/** Resolve conflicts and the profile limit. `existingOrder` is the pad's current order. */
export function resolveImport(items: ImportItem[], existingOrder: string[], mode: ConflictMode): ImportResult {
  const taken = new Set(existingOrder);
  const toWrite: Profile[] = [];
  const skipped: string[] = [];
  const order = [...existingOrder];
  for (const item of items) {
    if (!item.selected) continue;
    const overwrite = item.exists && mode === 'overwrite';
    if (!overwrite && order.length >= MAX_PROFILES) {
      skipped.push(item.profile.name);
      continue;
    }
    if (overwrite) {
      toWrite.push(item.profile);
    } else {
      const id = item.exists ? uniqueId(item.profile.id.slice(0, MAX_ID_LENGTH), taken) : item.profile.id;
      taken.add(id);
      order.push(id);
      toWrite.push({ ...item.profile, id });
    }
  }
  return { toWrite, skipped, order };
}

// ---- Share links ---------------------------------------------------------------------------

function toBase64Url(bytes: Uint8Array): string {
  let binary = '';
  for (const byte of bytes) binary += String.fromCharCode(byte);
  return btoa(binary).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}

function fromBase64Url(text: string): Uint8Array {
  const padded = text.replace(/-/g, '+').replace(/_/g, '/').padEnd(Math.ceil(text.length / 4) * 4, '=');
  const binary = atob(padded);
  return Uint8Array.from(binary, (char) => char.charCodeAt(0));
}

async function pipe(bytes: Uint8Array, stream: CompressionStream | DecompressionStream): Promise<Uint8Array> {
  const writer = stream.writable.getWriter();
  // A damaged input fails on the readable side, which is awaited below: ignore the writer's copy of the error.
  writer.write(bytes as unknown as BufferSource).catch(() => {});
  writer.close().catch(() => {});
  return new Uint8Array(await new Response(stream.readable).arrayBuffer());
}

/** Compact text for a share link: JSON, deflate, base64url. */
export async function encodeShare(profiles: Profile[]): Promise<string> {
  const json = new TextEncoder().encode(JSON.stringify(buildBundle(profiles)));
  return toBase64Url(await pipe(json, new CompressionStream('deflate-raw')));
}

/** Inverse of encodeShare. Throws if the text is damaged. */
export async function decodeShare(code: string): Promise<ParsedExchange> {
  let json: unknown;
  try {
    const bytes = await pipe(fromBase64Url(code.trim()), new DecompressionStream('deflate-raw'));
    json = JSON.parse(new TextDecoder().decode(bytes));
  } catch {
    throw new Error('Il link è incompleto o rovinato');
  }
  return parseExchange(json);
}

export const SHARE_PARAM = 'share';

export function shareUrl(base: string, code: string): string {
  return `${base.split('#')[0]}#${SHARE_PARAM}=${code}`;
}

/** The share code in a location hash, or null. */
export function shareCodeFromHash(hash: string): string | null {
  const match = new RegExp(`^#${SHARE_PARAM}=([A-Za-z0-9_-]+)$`).exec(hash);
  return match ? match[1] : null;
}
