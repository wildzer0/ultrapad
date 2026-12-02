/**
 * MockPad: an in-memory pad that speaks the real protocol (SPEC.md 7).
 *
 * Used for the "try without a board" demo mode and for the tests. It validates with the
 * same schema and limits as the real firmware, but is NOT the firmware: behaviour on
 * the actual pad is checked with docs/test-hardware.md.
 */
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
      case 'factory_reset':
        this.profiles = structuredClone(DEFAULT_PROFILES);
        this.settings = { ...DEFAULT_SETTINGS };
        this.active = this.profiles[0].id;
        return this.ok(id);
      default:
        return this.err(id, 'unknown_cmd', String(r.cmd));
    }
  }

  private checkSettings(s: Partial<Settings>): string | null {
    const inRange = (v: unknown, lo: number, hi: number) => typeof v === 'number' && v >= lo && v <= hi;
    if (s.os !== undefined && !['win', 'mac', 'linux'].includes(s.os)) return 'os: win, mac or linux';
    if (s.layout !== undefined && !['us', 'it-win', 'it-mac'].includes(s.layout)) return 'layout: us, it-win or it-mac';
    if (s.brightness !== undefined && !inRange(s.brightness, 5, 100)) return 'brightness: 5..100';
    if (s.dim_s !== undefined && !inRange(s.dim_s, 0, 3600)) return 'dim_s: 0..3600';
    if (s.off_s !== undefined && !inRange(s.off_s, 0, 7200)) return 'off_s: 0..7200';
    if (s.rotation !== undefined && s.rotation !== 0 && s.rotation !== 180) return 'rotation: 0 or 180';
    if (s.home !== undefined && !['icon', 'name', 'icon-large'].includes(s.home)) return 'home: icon, name or icon-large';
    if (s.long_press_ms !== undefined && !inRange(s.long_press_ms, 300, 2000)) return 'long_press_ms: 300..2000';
    if (s.hold_ms !== undefined && !inRange(s.hold_ms, 150, 1500)) return 'hold_ms: 150..1500';
    if (s.enc_invert !== undefined && typeof s.enc_invert !== 'boolean') return 'enc_invert: true or false';
    if (s.home_timeout_s !== undefined && !inRange(s.home_timeout_s, 0, 3600)) return 'home_timeout_s: 0..3600';
    if (s.release_trigger !== undefined && typeof s.release_trigger !== 'boolean') return 'release_trigger: true or false';
    if (s.combo_ms !== undefined && !inRange(s.combo_ms, 20, 200)) return 'combo_ms: 20..200';
    if (s.tap_ms !== undefined && !inRange(s.tap_ms, 100, 600)) return 'tap_ms: 100..600';
    return null;
  }
}
