/**
 * MockPad: an in-memory pad that speaks the real protocol (SPEC.md 7).
 *
 * Used for the "try without a board" demo mode and for the tests. It validates with the
 * same schema and limits as the real firmware, but is NOT the firmware: behaviour on
 * the actual pad is checked with docs/test-hardware.md.
 */
import { base64ToBytes, bytesToBase64, iconDataSize, isValidIconId, MAX_ICONS, type IconFormat, type PadIcon } from '../model/padIcons';
import { ICONS, MAX_PROFILES } from '../model/profile';
import type { DeviceInfo, PadEvent, Profile, Settings } from '../model/types';
import { PROTO } from '../model/types';
import { validateProfile } from '../model/validate';
import type { Transport } from './transport';

const defaultFiles = import.meta.glob('../../../profiles/*.json', { eager: true, import: 'default' }) as Record<string, Profile>;

/** The profiles shipped with the firmware (profiles/*.json), sorted by id like the firmware does. */
export const DEFAULT_PROFILES: Profile[] = Object.values(defaultFiles).sort((a, b) => a.id.localeCompare(b.id));

const DEFAULT_SETTINGS: Settings = {
  os: 'win', layout: 'us', brightness: 80, dim_s: 30, off_s: 120, rotation: 0, home: 'icon',
  long_press_ms: 600, hold_ms: 400, enc_invert: true, home_timeout_s: 30, release_trigger: false, combo_ms: 50, tap_ms: 200,
  standby: 'logo', standby_text: 'ULTRAPAD', standby_icon: '', standby_color: '#FFFFFF', standby_level: 15,
  timer_work: '', timer_rest: '#2EB67D', timer_done: '#E5484D', timer_presets: [],
};

interface Request {
  id: number;
  cmd: string;
  [k: string]: unknown;
}

export class MockPad implements Transport {
  onLine: ((line: string) => void) | null = null;
  onClose: (() => void) | null = null;
  profiles: Profile[] = structuredClone(DEFAULT_PROFILES);
  settings: Settings = { ...DEFAULT_SETTINGS };
  active: string = DEFAULT_PROFILES[0].id;
  testMode = false;
  /** Custom icons, by id (the firmware keeps 32 slots in flash). */
  icons = new Map<string, PadIcon>();
  private upload: { id: string; format: IconFormat; w: number; h: number; data: number[] } | null = null;
  /** Tests: pretend to be a pad with another protocol version (an old firmware). */
  protoOverride: number | null = null;

  async write(line: string): Promise<void> {
    const req = JSON.parse(line) as Request;
    const reply = this.handle(req);
    queueMicrotask(() => this.onLine?.(JSON.stringify(reply)));
  }

  async close(): Promise<void> {
    this.onClose?.();
  }

  /** Simulate pressing/releasing key `k` (1..9) on the pad. */
  simulateKey(k: number, state: 'down' | 'up'): void {
    this.emit({ evt: 'key', k, state });
  }

  simulateEncoder(dir: 1 | -1): void {
    this.emit({ evt: 'enc', dir });
  }

  private emit(e: PadEvent): void {
    queueMicrotask(() => this.onLine?.(JSON.stringify(e)));
  }

  private ok(id: number, extra: object = {}): object {
    return { id, ok: true, ...extra };
  }

  private err(id: number, error: string, msg: string, path?: string): object {
    return { id, ok: false, error, msg, ...(path ? { path } : {}) };
  }

  private handle(r: Request): object {
    const id = r.id;
    switch (r.cmd) {
      case 'info': {
        const info: DeviceInfo = {
          name: 'Macropad (demo)', fw: '1.0.0-demo', proto: this.protoOverride ?? PROTO, profiles: this.profiles.length,
          max_profiles: MAX_PROFILES, free: 400000, icons: [...ICONS],
        };
        return this.ok(id, info);
      }
      case 'list':
        return this.ok(id, {
          active: this.active,
          profiles: this.profiles.map((p) => ({ id: p.id, name: p.name, icon: p.icon ?? 'keyboard', color: p.color ?? '#4C8DFF' })),
        });
      case 'get': {
        const p = this.profiles.find((x) => x.id === r.profile);
        return p ? this.ok(id, { profile: p }) : this.err(id, 'not_found', 'no such profile');
      }
      case 'put': {
        const p = r.profile as Profile | undefined;
        if (!p || typeof p !== 'object') return this.err(id, 'bad_request', 'profile (object) required');
        const issues = validateProfile(p);
        if (issues.length) return this.err(id, 'validation', issues[0].message, issues[0].path);
        const idx = this.profiles.findIndex((x) => x.id === p.id);
        if (idx >= 0) this.profiles[idx] = structuredClone(p);
        else if (this.profiles.length >= MAX_PROFILES) return this.err(id, 'validation', 'too many profiles (max 16)', 'id');
        else this.profiles.push(structuredClone(p));
        return this.ok(id);
      }
      case 'delete': {
        const idx = this.profiles.findIndex((x) => x.id === r.profile);
        if (idx < 0) return this.err(id, 'not_found', 'no such profile');
        if (this.profiles.length <= 1) return this.err(id, 'failed', 'cannot delete the last profile');
        this.profiles.splice(idx, 1);
        if (this.active === r.profile) this.active = this.profiles[0].id;
        return this.ok(id);
      }
      case 'order': {
        const ids = r.ids as string[] | undefined;
        const have = this.profiles.map((p) => p.id).sort().join(',');
        if (!Array.isArray(ids) || [...ids].sort().join(',') !== have) {
          return this.err(id, 'failed', 'ids must list every profile exactly once');
        }
        this.profiles = ids.map((i) => this.profiles.find((p) => p.id === i)!);
        return this.ok(id);
      }
      case 'get_settings':
        return this.ok(id, { settings: { ...this.settings, active: this.active, order: this.profiles.map((p) => p.id) } });
      case 'set_settings': {
        const s = r.settings as Partial<Settings>;
        const bad = this.checkSettings(s);
        if (bad) return this.err(id, 'validation', bad);
        this.settings = { ...this.settings, ...s };
        return this.ok(id);
      }
      case 'activate':
        if (!this.profiles.some((p) => p.id === r.profile)) return this.err(id, 'not_found', 'no such profile');
        this.active = r.profile as string;
        this.emit({ evt: 'profile', id: this.active });
        return this.ok(id);
      case 'test':
        this.testMode = r.on === true;
        return this.ok(id);
      case 'bootloader':
        setTimeout(() => this.onClose?.(), 50);
        return this.ok(id);
      case 'icon_list':
      case 'icon_put':
      case 'icon_get':
      case 'icon_delete':
        return this.handleIcon(r);
      case 'factory_reset':
        this.profiles = structuredClone(DEFAULT_PROFILES);
        this.settings = { ...DEFAULT_SETTINGS };
        this.active = this.profiles[0].id;
        return this.ok(id);
      default:
        return this.err(id, 'unknown_cmd', String(r.cmd));
    }
  }

  /** Icon commands, with the same checks as firmware/src/protocol/protocol.cpp. */
  private handleIcon(r: Request): object {
    const id = r.id;
    if (r.cmd === 'icon_list') {
      return this.ok(id, { max: MAX_ICONS, icons: [...this.icons.values()].map(({ id: iconId, format, w, h }) => ({ id: iconId, format, w, h })) });
    }
    const iconId = typeof r.icon === 'string' ? r.icon : '';
    if (!isValidIconId(iconId)) return this.err(id, 'bad_request', 'icon (id of 1..12 a-z 0-9 - _) required', 'icon');
    if (r.cmd === 'icon_delete') {
      return this.icons.delete(iconId) ? this.ok(id) : this.err(id, 'not_found', 'no such icon');
    }
    if (r.cmd === 'icon_get') {
      const icon = this.icons.get(iconId);
      if (!icon) return this.err(id, 'not_found', 'no such icon');
      const offset = typeof r.offset === 'number' ? r.offset : 0;
      const len = typeof r.len === 'number' ? r.len : 2048;
      if (offset < 0 || offset > icon.data.length || len < 1 || len > 2048) return this.err(id, 'bad_request', 'offset 0..size and len 1..2048 required');
      const chunk = icon.data.subarray(offset, offset + len);
      return this.ok(id, { icon: icon.id, format: icon.format, w: icon.w, h: icon.h, total: icon.data.length, offset, data: bytesToBase64(chunk) });
    }
    // icon_put
    const { format, w, h, data } = r as { format?: string; w?: number; h?: number; data?: unknown };
    if ((format !== 'mask' && format !== 'color') || typeof w !== 'number' || typeof h !== 'number' || typeof data !== 'string') {
      return this.err(id, 'bad_request', 'icon, format, w, h and data required');
    }
    if (w < 1 || w > 48 || h < 1 || h > 48) return this.err(id, 'validation', '1..48', 'w');
    const total = iconDataSize(format, w, h);
    const offset = typeof r.offset === 'number' ? r.offset : 0;
    if (offset === 0) {
      this.upload = { id: iconId, format, w, h, data: [] };
    } else if (!this.upload || this.upload.id !== iconId || this.upload.format !== format || this.upload.w !== w || this.upload.h !== h || offset !== this.upload.data.length) {
      this.upload = null;
      return this.err(id, 'validation', 'chunk does not continue the upload (start again at offset 0)', 'offset');
    }
    let bytes: Uint8Array;
    try {
      bytes = base64ToBytes(data);
    } catch {
      this.upload = null;
      return this.err(id, 'validation', 'data is not valid base64 or is longer than the icon', 'data');
    }
    if (this.upload!.data.length + bytes.length > total) {
      this.upload = null;
      return this.err(id, 'validation', 'data is not valid base64 or is longer than the icon', 'data');
    }
    this.upload!.data.push(...bytes);
    if (r.last !== false) {
      const done = this.upload!;
      this.upload = null;
      if (done.data.length !== total) return this.err(id, 'validation', 'the icon is incomplete', 'data');
      if (!this.icons.has(iconId) && this.icons.size >= MAX_ICONS) return this.err(id, 'failed', 'could not store the icon (no free slot or flash error)');
      this.icons.set(iconId, { id: iconId, format, w, h, data: Uint8Array.from(done.data) });
    }
    return this.ok(id);
  }

  private checkSettings(s: Partial<Settings>): string | null {
    const inRange = (v: unknown, lo: number, hi: number) => typeof v === 'number' && v >= lo && v <= hi;
    if (s.os !== undefined && !['win', 'mac', 'linux'].includes(s.os)) return 'os: win, mac or linux';
    if (s.layout !== undefined && !['us', 'it-win', 'it-mac'].includes(s.layout)) return 'layout: us, it-win or it-mac';
    if (s.brightness !== undefined && !inRange(s.brightness, 5, 100)) return 'brightness: 5..100';
    if (s.dim_s !== undefined && !inRange(s.dim_s, 0, 3600)) return 'dim_s: 0..3600';
    if (s.off_s !== undefined && !inRange(s.off_s, 0, 7200)) return 'off_s: 0..7200';
    if (s.rotation !== undefined && s.rotation !== 0 && s.rotation !== 180) return 'rotation: 0 or 180';
    if (s.home !== undefined && !['icon', 'name', 'icon-large', 'map'].includes(s.home)) return 'home: icon, name, icon-large or map';
    if (s.long_press_ms !== undefined && !inRange(s.long_press_ms, 300, 2000)) return 'long_press_ms: 300..2000';
    if (s.hold_ms !== undefined && !inRange(s.hold_ms, 150, 1500)) return 'hold_ms: 150..1500';
    if (s.enc_invert !== undefined && typeof s.enc_invert !== 'boolean') return 'enc_invert: true or false';
    if (s.home_timeout_s !== undefined && !inRange(s.home_timeout_s, 0, 3600)) return 'home_timeout_s: 0..3600';
    if (s.release_trigger !== undefined && typeof s.release_trigger !== 'boolean') return 'release_trigger: true or false';
    if (s.standby !== undefined && !['logo', 'icon', 'text', 'blank'].includes(s.standby)) return 'standby: logo, icon, text or blank';
    if (s.standby_text !== undefined && (typeof s.standby_text !== 'string' || !/^[\x20\x21\x23-\x5b\x5d-\x7e]{0,12}$/.test(s.standby_text))) return 'standby_text: up to 12 plain characters';
    if (s.standby_icon !== undefined && (typeof s.standby_icon !== 'string' || !(s.standby_icon === '' || ICONS.includes(s.standby_icon as never) || /^custom:[a-z0-9_-]{1,12}$/.test(s.standby_icon)))) return 'standby_icon: a name, custom:<id> or empty';
    if (s.standby_color !== undefined && !/^#[0-9a-f]{6}$/i.test(String(s.standby_color))) return 'standby_color: #RRGGBB';
    if (s.standby_level !== undefined && !inRange(s.standby_level, 5, 60)) return 'standby_level: 5..60';
    for (const key of ['timer_work', 'timer_rest', 'timer_done'] as const) {
      const v = s[key];
      if (v !== undefined && !(v === '' || (/^#[0-9a-f]{6}$/i.test(String(v)) && String(v) !== '#000000'))) return 'timer colours: #RRGGBB (not black) or empty';
    }
    if (s.timer_presets !== undefined && !(Array.isArray(s.timer_presets) && s.timer_presets.length <= 6 && s.timer_presets.every((v) => Number.isInteger(v) && v >= 5 && v <= 43200))) return 'timer_presets: up to 6 durations, each 5..43200 seconds';
    if (s.combo_ms !== undefined && !inRange(s.combo_ms, 20, 200)) return 'combo_ms: 20..200';
    if (s.tap_ms !== undefined && !inRange(s.tap_ms, 100, 600)) return 'tap_ms: 100..600';
    return null;
  }
}
