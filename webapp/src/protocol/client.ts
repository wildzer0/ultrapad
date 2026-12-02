/**
 * PadClient: typed request/response layer over a Transport (SPEC.md section 7).
 *
 * One request is in flight at a time per command id; replies are matched by `id` and
 * events ({"evt": ...}) are delivered to `onEvent`.
 */
import type { Action, DeviceInfo, PadEvent, Profile, ProfileMeta, Settings } from '../model/types';
import { base64ToBytes, bytesToBase64, type PadIcon, type PadIconMeta } from '../model/padIcons';
import { PROTO } from '../model/types';
import type { Transport } from './transport';

export class PadError extends Error {
  constructor(
    readonly code: string,
    message: string,
    readonly path?: string,
  ) {
    super(path ? `${message} (${path})` : message);
  }
}

/** The pad speaks another protocol version (an old firmware, usually): the only useful thing left is updating it. */
export class ProtocolMismatch extends PadError {
  constructor(readonly padProto: number) {
    super('proto', `versione del protocollo diversa: pad ${padProto}, app ${PROTO}. Aggiorna il firmware o la web app.`);
  }
}

interface Reply {
  id?: number;
  ok?: boolean;
  error?: string;
  msg?: string;
  path?: string;
  evt?: string;
  [key: string]: unknown;
}

/** Raw bytes per icon_get / icon_put message (about 2.7 KB of base64 text). */
const ICON_CHUNK = 2048;

export class PadClient {
  onEvent: ((e: PadEvent) => void) | null = null;
  onClose: (() => void) | null = null;
  private nextId = 1;
  private pending = new Map<number, { resolve: (r: Reply) => void; reject: (e: Error) => void; timer: ReturnType<typeof setTimeout> }>();

  constructor(readonly transport: Transport) {
    transport.onLine = (line) => this.handleLine(line);
    transport.onClose = () => {
      for (const p of this.pending.values()) {
        clearTimeout(p.timer);
        p.reject(new PadError('closed', 'collegamento chiuso'));
      }
      this.pending.clear();
      this.onClose?.();
    };
  }

  private handleLine(line: string): void {
    let msg: Reply;
    try {
      msg = JSON.parse(line) as Reply;
    } catch {
      return; // not JSON: ignore noise
    }
    if (msg.evt) {
      this.onEvent?.(msg as unknown as PadEvent);
      return;
    }
    const p = typeof msg.id === 'number' ? this.pending.get(msg.id) : undefined;
    if (!p) return;
    this.pending.delete(msg.id as number);
    clearTimeout(p.timer);
    if (msg.ok) p.resolve(msg);
    else p.reject(new PadError(msg.error ?? 'error', msg.msg ?? 'errore', msg.path));
  }

  /** Send a command and wait for its reply. */
  call<T = Reply>(cmd: string, fields: Record<string, unknown> = {}, timeoutMs = 4000): Promise<T> {
    const id = this.nextId++;
    return new Promise<T>((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new PadError('timeout', 'il pad non risponde'));
      }, timeoutMs);
      this.pending.set(id, { resolve: resolve as (r: Reply) => void, reject, timer });
      this.transport.write(JSON.stringify({ id, cmd, ...fields })).catch((e: Error) => {
        this.pending.delete(id);
        clearTimeout(timer);
        reject(new PadError('write', e.message));
      });
    });
  }

  /** Device information. Also checks the protocol version. */
  async info(): Promise<DeviceInfo> {
    const r = await this.call<DeviceInfo & Reply>('info');
    if (r.proto !== PROTO) {
      throw new ProtocolMismatch(r.proto);
    }
    return r;
  }

  async list(): Promise<{ active: string; profiles: ProfileMeta[] }> {
    const r = await this.call<{ active: string; profiles: ProfileMeta[] }>('list');
    return { active: r.active, profiles: r.profiles };
  }

  async getProfile(id: string): Promise<Profile> {
    return (await this.call<{ profile: Profile }>('get', { profile: id })).profile;
  }

  async putProfile(p: Profile): Promise<void> {
    await this.call('put', { profile: p });
  }

  async deleteProfile(id: string): Promise<void> {
    await this.call('delete', { profile: id });
  }

  // ---- Custom icons (proto 7). Pixel data travels in base64 chunks: a line is at most 4608 bytes. ----------------

  async iconList(): Promise<{ icons: PadIconMeta[]; max: number }> {
    const r = await this.call<{ icons: PadIconMeta[]; max: number }>('icon_list');
    return { icons: r.icons, max: r.max };
  }

  async iconGet(id: string): Promise<PadIcon> {
    const parts: Uint8Array[] = [];
    let meta: PadIconMeta | null = null;
    let total = 0;
    for (let offset = 0; ; ) {
      const r = await this.call<{ format: PadIconMeta['format']; w: number; h: number; total: number; data: string }>(
        'icon_get', { icon: id, offset, len: ICON_CHUNK },
      );
      meta = { id, format: r.format, w: r.w, h: r.h };
      total = r.total;
      const chunk = base64ToBytes(r.data);
      parts.push(chunk);
      offset += chunk.length;
      if (offset >= total || chunk.length === 0) break;
    }
    const data = new Uint8Array(total);
    let at = 0;
    for (const part of parts) {
      data.set(part, at);
      at += part.length;
    }
    return { ...meta!, data };
  }

  async iconPut(icon: PadIcon): Promise<void> {
    for (let offset = 0; offset < icon.data.length || offset === 0; offset += ICON_CHUNK) {
      const chunk = icon.data.subarray(offset, offset + ICON_CHUNK);
      await this.call('icon_put', {
        icon: icon.id, format: icon.format, w: icon.w, h: icon.h, offset,
        data: bytesToBase64(chunk), last: offset + ICON_CHUNK >= icon.data.length,
      });
    }
  }

  async iconDelete(id: string): Promise<void> {
    await this.call('icon_delete', { icon: id });
  }

  async setOrder(ids: string[]): Promise<void> {
    await this.call('order', { ids });
  }

  async getSettings(): Promise<Settings> {
    return (await this.call<{ settings: Settings }>('get_settings')).settings;
  }

  async setSettings(s: Partial<Settings>): Promise<void> {
    await this.call('set_settings', { settings: s });
  }

  async activate(id: string): Promise<void> {
    await this.call('activate', { profile: id });
  }

  /** While on, the pad reports events but sends nothing to the PC. */
  async setTestMode(on: boolean): Promise<void> {
    await this.call('test', { on });
  }

  /** Reboot the pad into the UF2 bootloader (drive RPI-RP2). */
  async bootloader(): Promise<void> {
    await this.call('bootloader');
  }

  async factoryReset(): Promise<void> {
    await this.call('factory_reset');
  }

  close(): Promise<void> {
    return this.transport.close();
  }
}

export type { Action };
