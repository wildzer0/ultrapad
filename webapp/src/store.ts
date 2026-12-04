/**
 * Application state and actions. One small observable store, no framework state library.
 *
 * Components read `state` through useStore() and call the exported actions; actions talk
 * to the pad through PadClient and show results as toasts.
 */
import { useSyncExternalStore } from 'react';
import { toast as sonner } from 'sonner';

import {
  decodeShare, encodeShare, MAX_SHARE_LENGTH, buildBundle, parseExchange, resolveImport, shareCodeFromHash, shareUrl,
  type ConflictMode, type ImportItem, type ParsedExchange,
} from './model/exchange';
import { detectHostOs, osMismatch, OS_NAMES } from '@/lib/hostOs';
import { cloneProfile, newProfile, normalizeProfile, uniqueId, MAX_PROFILES } from './model/profile';
import type { Action, DeviceInfo, PadEvent, Profile, ProfileMeta, Settings } from './model/types';
import { formatIssues, validateProfile } from './model/validate';
import { iconToFile, usedIconIds, type PadIcon, type PadIconMeta } from './model/padIcons';
import { PadClient, PadError, ProtocolMismatch } from './protocol/client';
import { MockPad } from './protocol/mockPad';
import { SerialTransport } from './protocol/transport';

export type Slot = 'tap' | 'tap2' | 'tap3' | 'hold' | 'fn' | 'cw' | 'ccw' | 'click';
export type Selection = { kind: 'key'; index: number } | { kind: 'enc' } | { kind: 'combo'; index: number };

export interface State {
  link: 'off' | 'connecting' | 'on';
  demo: boolean;
  info: DeviceInfo | null;
  metas: ProfileMeta[];
  active: string;
  settings: Settings | null;
  draft: Profile | null;
  savedJson: string; // serialised draft at the last load/save, to detect unsaved edits
  draftOnPad: boolean; // the draft's id exists on the pad
  selection: Selection;
  slot: Slot;
  usePrimary: boolean;
  testMode: boolean;
  litKey: number | null; // key shown as pressed (live test)
  litEnc: 1 | -1 | null;
  busy: boolean;
  /** Something the user asked for that would discard unsaved edits: waits for a confirmation. */
  pendingNav: (() => void) | null;
  dialog: Dialog;
  /** A destructive action waiting for the user's yes. */
  confirm: Confirm | null;
  /** Set when the pad speaks another protocol version: offers to put it into update mode. */
  outdated: { padProto: number } | null;
  /** Counts the user's explicit picks of a key/knob (opens the editor sheet on small screens). */
  pickTick: number;
  /** Profiles read from a file or a link, waiting for the user to choose what to import. */
  incoming: ParsedExchange | null;
  /** Custom icons stored on the pad, and the pixels of those already downloaded. */
  icons: PadIconMeta[];
  iconData: Record<string, PadIcon>;
}

export type Confirm = { kind: 'delete'; id: string; name: string } | { kind: 'reset' };

export type Dialog = 'settings' | 'backup' | 'firmware' | 'palette' | 'import' | 'export' | null;

const initial: State = {
  link: 'off', demo: false, info: null, metas: [], active: '', settings: null,
  draft: null, savedJson: '', draftOnPad: false,
  selection: { kind: 'key', index: 0 }, slot: 'tap', usePrimary: true,
  testMode: false, litKey: null, litEnc: null, busy: false, pendingNav: null, dialog: null, confirm: null, outdated: null, pickTick: 0, incoming: null, icons: [], iconData: {},
};

let state: State = initial;
const listeners = new Set<() => void>();
let client: PadClient | null = null;

function set(patch: Partial<State>): void {
  state = { ...state, ...patch };
  listeners.forEach((l) => l());
}

export function getState(): State {
  return state;
}

function subscribe(l: () => void): () => void {
  listeners.add(l);
  return () => void listeners.delete(l);
}

/** Subscribe a component to the store (tear-free, via useSyncExternalStore). */
export function useStore(): State {
  return useSyncExternalStore(subscribe, getState, getState);
}

// ---- Feedback ------------------------------------------------------------------------------

export function toast(kind: 'ok' | 'error' | 'info', text: string): void {
  if (kind === 'ok') sonner.success(text);
  else if (kind === 'error') sonner.error(text, { duration: 8000 });
  else sonner(text);
}

function errorText(e: unknown): string {
  if (e instanceof PadError) return e.message;
  return e instanceof Error ? e.message : String(e);
}

/** Run an async action: busy flag + error toast. */
async function guarded<T>(fn: () => Promise<T>): Promise<T | undefined> {
  set({ busy: true });
  try {
    return await fn();
  } catch (e) {
    toast('error', errorText(e));
    return undefined;
  } finally {
    set({ busy: false });
  }
}

// ---- Connection ----------------------------------------------------------------------------

function attach(c: PadClient): void {
  client = c;
  c.onEvent = onPadEvent;
  c.onClose = () => {
    client = null;
    set({ link: 'off', demo: false, info: null, testMode: false, litKey: null, icons: [], iconData: {} });
    toast('info', 'Pad scollegato');
  };
}

async function startSession(): Promise<void> {
  const info = await client!.info();
  set({ info, link: 'on' });
  await refresh();
  const first = state.metas.find((m) => m.id === state.active) ?? state.metas[0];
  if (first) await selectProfile(first.id);
}

export async function connectSerial(): Promise<void> {
  set({ link: 'connecting' });
  try {
    attach(new PadClient(await SerialTransport.connect()));
    await startSession();
    toast('ok', 'Pad collegato');
    askAboutHostOs();
  } catch (e) {
    if (e instanceof ProtocolMismatch) {
      // Keep the port open: an old firmware still understands `bootloader`, which is how it gets updated.
      set({ link: 'off', outdated: { padProto: e.padProto } });
      return;
    }
    client?.close().catch(() => {});
    client = null;
    set({ link: 'off' });
    if (!(e instanceof DOMException && e.name === 'NotFoundError')) toast('error', errorText(e)); // NotFound = user cancelled
  }
}

/** The pad's firmware is older than this page: reboot it into update mode and show how to flash the new file. */
export async function updateOutdatedPad(): Promise<void> {
  const pad = client;
  set({ outdated: null });
  if (!pad) return;
  try {
    await pad.bootloader();
    toast('info', 'Il pad si riavvia in modalità aggiornamento: scrivi il nuovo file .uf2');
    setDialog('firmware');
  } catch (e) {
    toast('error', errorText(e));
  }
  client = null;
  pad.close().catch(() => {});
}

/** Leave an outdated pad alone. */
export function dismissOutdated(): void {
  set({ outdated: null });
  client?.close().catch(() => {});
  client = null;
}

/**
 * The pad turns "Ctrl/⌘" shortcuts into Ctrl or ⌘ according to its OS setting. If that differs from the OS of this
 * computer, offer to fix it (once per combination: "Lascia così" is remembered).
 */
function askAboutHostOs(): void {
  const detected = detectHostOs();
  const padOs = state.settings?.os;
  if (!detected || !padOs || !osMismatch(detected, padOs)) return;
  const key = `ultrapad.os-ok.${detected}.${padOs}`;
  try {
    if (localStorage.getItem(key)) return;
  } catch { /* no storage: ask every time */ }
  sonner(`Il pad è impostato per ${OS_NAMES[padOs]}, ma questo computer sembra ${OS_NAMES[detected]}`, {
    description: 'Con il sistema sbagliato Ctrl/⌘ invia il tasto sbagliato (ad esempio Ctrl invece di ⌘).',
    duration: Infinity,
    action: { label: `Imposta ${OS_NAMES[detected]}`, onClick: () => void updateSettings({ os: detected }) },
    cancel: {
      label: 'Lascia così',
      onClick: () => {
        try { localStorage.setItem(key, '1'); } catch { /* ignore */ }
      },
    },
  });
}

export async function connectDemo(): Promise<void> {
  set({ link: 'connecting' });
  attach(new PadClient(new MockPad()));
  set({ demo: true });
  await guarded(startSession);
}

export async function disconnect(): Promise<void> {
  if (state.testMode) await client?.setTestMode(false).catch(() => {});
  await client?.close();
}

export async function refresh(): Promise<void> {
  if (!client) return;
  const [list, settings] = await Promise.all([client.list(), client.getSettings()]);
  set({ metas: list.profiles, active: list.active, settings });
  await refreshIcons();
}

// ---- Custom icons -------------------------------------------------------------------------------------------

export async function refreshIcons(): Promise<void> {
  if (!client) return;
  const { icons } = await client.iconList();
  // Forget the pixels of icons that are gone (or were replaced under the same id).
  const known = new Set(icons.map((i) => i.id));
  const iconData = Object.fromEntries(Object.entries(state.iconData).filter(([id]) => known.has(id)));
  set({ icons, iconData });
}

const loadingIcons = new Map<string, Promise<void>>();

/** Download the pixels of icon `id` (once); components re-render when they arrive. */
export function loadIcon(id: string): Promise<void> {
  if (!client || state.iconData[id] || !state.icons.some((i) => i.id === id)) return Promise.resolve();
  let pending = loadingIcons.get(id);
  if (!pending) {
    const current = client;
    pending = current.iconGet(id).then((icon) => set({ iconData: { ...state.iconData, [id]: icon } })).catch(() => {}).finally(() => loadingIcons.delete(id));
    loadingIcons.set(id, pending);
  }
  return pending;
}

/** Store an icon on the pad (a new one or a replacement). */
export async function saveIcon(icon: PadIcon): Promise<boolean> {
  if (!client) return false;
  const done = await guarded(async () => {
    await client!.iconPut(icon);
    set({ iconData: { ...state.iconData, [icon.id]: icon } });
    await refreshIcons();
    return true;
  });
  return done === true;
}

export async function deleteIcon(id: string): Promise<void> {
  if (!client) return;
  const done = await guarded(async () => {
    await client!.iconDelete(id);
    await refreshIcons();
    return true;
  });
  if (done) toast('ok', 'Icona eliminata dal pad');
}

function onPadEvent(e: PadEvent): void {
  if (e.evt === 'key') {
    set({ litKey: e.state === 'down' ? e.k - 1 : null });
    if (e.state === 'down') set({ selection: { kind: 'key', index: e.k - 1 } });
  } else if (e.evt === 'enc') {
    set({ litEnc: e.dir });
    setTimeout(() => set({ litEnc: null }), 250);
  } else if (e.evt === 'profile') {
    set({ active: e.id });
  }
}

/** Demo mode only: lets the UI simulate a key press on the fake pad. */
export function demoPress(k: number): void {
  const pad = (client as unknown as { transport?: MockPad } | null)?.transport;
  pad?.simulateKey(k, 'down');
  setTimeout(() => pad?.simulateKey(k, 'up'), 250);
}

// ---- Profiles ------------------------------------------------------------------------------

function serialise(p: Profile | null): string {
  return p ? JSON.stringify(normalizeProfile(p)) : '';
}

export function isDirty(s: State = state): boolean {
  return s.draft !== null && serialise(s.draft) !== s.savedJson;
}

function setDraft(p: Profile | null, onPad: boolean, saved = true): void {
  set({ draft: p, savedJson: saved ? serialise(p) : '', draftOnPad: onPad });
}

/** Run `fn` now, or after the user decided what to do with unsaved edits. */
export function guard(fn: () => void): void {
  if (isDirty()) set({ pendingNav: fn });
  else fn();
}

/** Answer to the "unsaved changes" question: save first, discard, or stay. */
export async function resolveNav(choice: 'save' | 'discard' | 'cancel'): Promise<void> {
  const fn = state.pendingNav;
  set({ pendingNav: null });
  if (!fn || choice === 'cancel') return;
  if (choice === 'save' && !(await saveDraft())) return;
  if (choice === 'discard') setDraft(state.draft, state.draftOnPad); // mark clean so fn does not ask again
  fn();
}

/** Throw away the edits of the open profile (reload it from the pad, or fall back to the first one). */
export async function discardChanges(): Promise<void> {
  const d = state.draft;
  if (d && state.draftOnPad) await selectProfile(d.id);
  else {
    const next = state.metas.find((m) => m.id === state.active) ?? state.metas[0];
    if (next) await selectProfile(next.id);
    else setDraft(null, false);
  }
}

export function setDialog(dialog: Dialog): void {
  set({ dialog });
}

export function askConfirm(confirm: Confirm | null): void {
  set({ confirm });
}

export async function selectProfile(id: string): Promise<void> {
  if (!client) return;
  await guarded(async () => {
    const p = await client!.getProfile(id);
    setDraft(p, true);
    set({ selection: { kind: 'key', index: 0 }, slot: 'tap' });
  });
}

/** Edit the draft in place with `fn`, which receives a copy. */
export function edit(fn: (p: Profile) => void): void {
  if (!state.draft) return;
  const p = cloneProfile(state.draft);
  fn(p);
  set({ draft: p });
}

/**
 * Swap the whole configuration of two keys (name, icon, colour, every action and its name). The combos that use
 * them follow the keys (K2+K3 becomes K5+K3 when K2 and K5 are swapped), and a selected key stays with its content.
 */
export function swapKeys(first: number, second: number): void {
  const d = state.draft;
  if (!d || first === second || first < 0 || second < 0 || first >= d.keys.length || second >= d.keys.length) return;
  const a = first + 1, b = second + 1; // key numbers in combos are 1..9
  const move = (n: number) => (n === a ? b : n === b ? a : n);
  edit((p) => {
    [p.keys[first], p.keys[second]] = [p.keys[second], p.keys[first]];
    p.combos?.forEach((c) => {
      const [x, y] = [move(c.keys[0]), move(c.keys[1])];
      c.keys = x < y ? [x, y] : [y, x];
    });
  });
  const sel = state.selection;
  if (sel.kind === 'key' && (sel.index === first || sel.index === second)) {
    set({ selection: { kind: 'key', index: sel.index === first ? second : first } });
  }
}

export function select(selection: Selection, slot?: Slot): void {
  set({ selection, slot: slot ?? (selection.kind === 'enc' ? 'cw' : 'tap'), pickTick: state.pickTick + 1 });
}

export function setSlot(slot: Slot): void {
  set({ slot });
}

export function setUsePrimary(v: boolean): void {
  set({ usePrimary: v });
}

/** Read the action at the current selection/slot. */
export function currentAction(s: State = state): Action | undefined {
  const d = s.draft;
  if (!d) return undefined;
  if (s.selection.kind === 'key') return d.keys[s.selection.index]?.[s.slot as 'tap' | 'tap2' | 'tap3' | 'hold' | 'fn'];
  if (s.selection.kind === 'combo') return d.combos?.[s.selection.index]?.action;
  return d.encoder?.[s.slot as 'cw' | 'ccw' | 'click'];
}

export function setCurrentAction(a: Action): void {
  edit((p) => {
    if (state.selection.kind === 'key') p.keys[state.selection.index][state.slot as 'tap' | 'tap2' | 'tap3' | 'hold' | 'fn'] = a;
    else if (state.selection.kind === 'combo') {
      const combo = p.combos?.[state.selection.index];
      if (combo) combo.action = a;
    } else (p.encoder ??= {})[state.slot as 'cw' | 'ccw' | 'click'] = a;
  });
}

export const MAX_COMBOS = 6;

/** Add a combo of two keys (0-based) with no action yet and open it in the editor. */
export function addCombo(first: number, second: number): void {
  if (!state.draft || first === second) return;
  const keys: [number, number] = first < second ? [first + 1, second + 1] : [second + 1, first + 1];
  const taken = state.draft.combos ?? [];
  if (taken.length >= MAX_COMBOS) return toast('error', `Al massimo ${MAX_COMBOS} combinazioni per profilo`);
  if (taken.some((c) => c.keys[0] === keys[0] && c.keys[1] === keys[1])) return toast('error', 'Questa coppia di tasti ha già una combinazione');
  edit((p) => (p.combos = [...(p.combos ?? []), { keys, action: { type: 'none' } }]));
  select({ kind: 'combo', index: taken.length });
}

export function removeCombo(index: number): void {
  edit((p) => p.combos?.splice(index, 1));
  select({ kind: 'key', index: 0 });
}

export function createProfile(name = 'Nuovo profilo'): void {
  const id = uniqueId(name, state.metas.map((m) => m.id));
  setDraft(newProfile(id, name), false, false);
  set({ selection: { kind: 'key', index: 0 }, slot: 'tap' });
}

export function duplicateDraft(): void {
  if (!state.draft) return;
  const p = cloneProfile(state.draft);
  p.name = `${p.name} (copia)`.slice(0, 16);
  p.id = uniqueId(p.name, state.metas.map((m) => m.id));
  setDraft(p, false, false);
}

/**
 * Open a profile that is not (yet) on the pad (file or library); it is saved with saveDraft().
 * When the pad already has a profile with the same id, this is an UPDATE of it: the new version opens as unsaved
 * changes of that profile, and "Salva sul pad" replaces it (no second copy to delete). To keep both, use "Duplica".
 */
export function openExternal(p: Profile): void {
  const copy = cloneProfile(p);
  const current = state.metas.find((m) => m.id === copy.id);
  if (current) {
    // An update brings the new keys and knob; what you chose for the look of the profile stays as it is on the pad.
    copy.icon = current.icon;
    copy.color = current.color;
    copy.name = current.name;
  }
  setDraft(copy, !!current, false);
  set({ selection: { kind: 'key', index: 0 }, slot: 'tap' });
  if (current) {
    toast('info', `“${copy.name}” è già sul pad: premi “Salva sul pad” per aggiornarlo (nome, icona e colore restano i tuoi), oppure “Duplica” per tenerne due`);
  }
}

export async function saveDraft(): Promise<boolean> {
  if (!client || !state.draft) return false;
  const p = normalizeProfile(state.draft);
  const issues = validateProfile(p);
  if (issues.length) {
    toast('error', formatIssues(issues));
    return false;
  }
  if (!state.metas.some((m) => m.id === p.id) && state.metas.length >= MAX_PROFILES) {
    toast('error', `Il pad contiene già ${MAX_PROFILES} profili`);
    return false;
  }
  const done = await guarded(async () => {
    await client!.putProfile(p);
    await refresh();
    setDraft(state.draft, true);
    set({ savedJson: serialise(state.draft) });
    return true;
  });
  if (done) toast('ok', `Profilo “${p.name}” salvato sul pad`);
  return done === true;
}

export async function deleteProfile(id: string): Promise<void> {
  if (!client) return;
  const ok = await guarded(async () => {
    await client!.deleteProfile(id);
    await refresh();
    return true;
  });
  if (!ok) return;
  toast('ok', 'Profilo eliminato');
  if (state.draft?.id === id) {
    const next = state.metas.find((m) => m.id === state.active) ?? state.metas[0];
    if (next) await selectProfile(next.id);
  }
}

export async function activateProfile(id: string): Promise<void> {
  if (!client) return;
  await guarded(async () => {
    await client!.activate(id);
    set({ active: id });
  });
}

export async function reorder(ids: string[]): Promise<void> {
  if (!client) return;
  await guarded(async () => {
    await client!.setOrder(ids);
    await refresh();
  });
}

// ---- Settings, test mode, firmware ----------------------------------------------------------

export async function updateSettings(patch: Partial<Settings>): Promise<void> {
  if (!client || !state.settings) return;
  set({ settings: { ...state.settings, ...patch } }); // optimistic, corrected below on failure
  const ok = await guarded(async () => {
    await client!.setSettings(patch);
    return true;
  });
  if (!ok) await refresh().catch(() => {});
}

export async function setTestMode(on: boolean): Promise<void> {
  if (!client) return;
  await guarded(async () => {
    await client!.setTestMode(on);
    set({ testMode: on });
  });
}

export async function rebootToBootloader(): Promise<void> {
  if (!client) return;
  await guarded(async () => {
    await client!.bootloader();
    toast('info', 'Il pad si riavvia in modalità aggiornamento: compare l’unità RPI-RP2');
  });
}

export async function factoryReset(): Promise<void> {
  if (!client) return;
  const ok = await guarded(async () => {
    await client!.factoryReset();
    await refresh();
    return true;
  });
  if (ok) {
    toast('ok', 'Profili predefiniti ripristinati');
    if (state.metas[0]) await selectProfile(state.metas[0].id);
  }
}

// ---- Import / export -------------------------------------------------------------------------

export function download(filename: string, data: unknown): void {
  const blob = new Blob([JSON.stringify(data, null, 2)], { type: 'application/json' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = filename;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

export function exportDraft(): void {
  if (state.draft) download(`${state.draft.id}.json`, normalizeProfile(state.draft));
}

/** Full backup: every profile on the pad (in order) plus the settings. */
export async function exportBackup(): Promise<void> {
  if (!client) return;
  const data = await guarded(async () => {
    const profiles: Profile[] = [];
    for (const m of state.metas) profiles.push(await client!.getProfile(m.id));
    const icons: PadIcon[] = [];
    for (const meta of state.icons) icons.push(state.iconData[meta.id] ?? (await client!.iconGet(meta.id)));
    return { format: 'macropad-backup', version: 2, settings: state.settings, profiles, ...(icons.length ? { icons: icons.map(iconToFile) } : {}) };
  });
  if (data) download('macropad-backup.json', data);
}

export async function importFile(file: File): Promise<void> {
  let json: unknown;
  try {
    json = JSON.parse(await file.text());
  } catch {
    toast('error', 'Il file non è un JSON valido');
    return;
  }
  openIncoming(() => parseExchange(json));
}

/** Show what was read from a file or a link; a lone profile opens straight in the editor. */
function openIncoming(read: () => ParsedExchange): void {
  let parsed: ParsedExchange;
  try {
    parsed = read();
  } catch (e) {
    toast('error', e instanceof Error ? e.message : String(e));
    return;
  }
  if (parsed.profiles.length === 0) {
    toast('error', `Nessun profilo valido nel file:\n${parsed.problems.join('\n')}`);
    return;
  }
  if (parsed.kind === 'profile') {
    set({ dialog: null });
    openExternal(parsed.profiles[0]);
    toast('info', 'Profilo aperto: premi “Salva sul pad” per inviarlo');
    return;
  }
  set({ incoming: parsed, dialog: 'import' });
}

/** Open the share link found in the page address, if any, then clear it from the address bar. */
export async function openShareFromLocation(): Promise<void> {
  const code = shareCodeFromHash(window.location.hash);
  if (!code) return;
  history.replaceState(null, '', window.location.pathname + window.location.search);
  try {
    const parsed = await decodeShare(code);
    if (parsed.profiles.length === 0) toast('error', `Il link non contiene profili validi:\n${parsed.problems.join('\n')}`);
    else set({ incoming: parsed, dialog: 'import' });
  } catch (e) {
    toast('error', e instanceof Error ? e.message : String(e));
  }
}

export function closeImport(): void {
  set({ incoming: null, dialog: null });
}

/** Write the chosen profiles to the pad, then fix the order. */
export async function applyImport(items: ImportItem[], mode: ConflictMode, withSettings: boolean, withIcons = true): Promise<void> {
  if (!client) {
    toast('error', 'Collega il pad per importare i profili');
    return;
  }
  const incoming = state.incoming;
  const result = resolveImport(items, state.metas.map((m) => m.id), mode);
  if (result.toWrite.length === 0) {
    toast('info', 'Nessun profilo da importare');
    return;
  }
  const ok = await guarded(async () => {
    // Icons first, so that the profiles that use them show them at once.
    if (withIcons) for (const icon of incoming?.icons ?? []) await client!.iconPut(icon);
    for (const profile of result.toWrite) await client!.putProfile(profile);
    await client!.setOrder(result.order).catch(() => {});
    if (withSettings && incoming?.settings) {
      const { os, layout } = incoming.settings;
      await client!.setSettings({ ...(os ? { os } : {}), ...(layout ? { layout } : {}) });
    }
    await refresh();
    const current = state.draft && state.draftOnPad ? state.draft.id : null;
    if (current && result.toWrite.some((p) => p.id === current) && !isDirty()) await selectProfile(current);
    return true;
  });
  if (!ok) return;
  closeImport();
  const skipped = result.skipped.length ? ` (${result.skipped.length} non entrano: massimo ${MAX_PROFILES} profili)` : '';
  toast(result.skipped.length ? 'info' : 'ok', `Importati ${result.toWrite.length} profili${skipped}`);
}

/** Profiles of the pad, read in full. */
async function readProfiles(ids: string[]): Promise<Profile[] | undefined> {
  if (!client) return undefined;
  return guarded(async () => {
    const profiles: Profile[] = [];
    for (const id of ids) profiles.push(await client!.getProfile(id));
    return profiles;
  });
}

/** The custom icons that these profiles use, read from the pad (or the cache). */
async function readIconsOf(profiles: Profile[]): Promise<PadIcon[]> {
  const ids = [...new Set(profiles.flatMap(usedIconIds))].filter((id) => state.icons.some((i) => i.id === id));
  const found: PadIcon[] = [];
  for (const id of ids) found.push(state.iconData[id] ?? (await client!.iconGet(id)));
  return found;
}

export async function exportProfiles(ids: string[]): Promise<void> {
  const profiles = await readProfiles(ids);
  if (!profiles?.length) return;
  const icons = await guarded(() => readIconsOf(profiles));
  if (profiles.length === 1 && !icons?.length) download(`${profiles[0].id}.json`, profiles[0]);
  else download(profiles.length === 1 ? `${profiles[0].id}.json` : 'macropad-profili.json', buildBundle(profiles, icons ?? []));
}

/** Copy a link that opens these profiles in the web app. Returns the length, or 0 on failure. */
export async function copyShareLink(ids: string[]): Promise<number> {
  const profiles = await readProfiles(ids);
  if (!profiles?.length) return 0;
  const url = shareUrl(window.location.href, await encodeShare(profiles));
  if (url.length > MAX_SHARE_LENGTH) {
    toast('error', 'Il link sarebbe troppo lungo: scegli meno profili o scarica il file');
    return 0;
  }
  try {
    await navigator.clipboard.writeText(url);
  } catch {
    toast('error', 'Il browser non permette di copiare negli appunti');
    return 0;
  }
  toast('ok', 'Link copiato');
  return url.length;
}
