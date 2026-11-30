/**
 * Application state and actions. One small observable store, no framework state library.
 *
 * Components read `state` through useStore() and call the exported actions; actions talk
 * to the pad through PadClient and show results as toasts.
 */
import { useSyncExternalStore } from 'react';
import { toast as sonner } from 'sonner';

import { cloneProfile, newProfile, normalizeProfile, uniqueId, MAX_PROFILES } from './model/profile';
import type { Action, DeviceInfo, PadEvent, Profile, ProfileMeta, Settings } from './model/types';
import { formatIssues, validateProfile } from './model/validate';
import { PadClient, PadError, ProtocolMismatch } from './protocol/client';
import { MockPad } from './protocol/mockPad';
import { SerialTransport } from './protocol/transport';

export type Slot = 'tap' | 'hold' | 'fn' | 'cw' | 'ccw' | 'click';
export type Selection = { kind: 'key'; index: number } | { kind: 'enc' };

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
}

export type Confirm = { kind: 'delete'; id: string; name: string } | { kind: 'reset' };

export type Dialog = 'settings' | 'backup' | 'firmware' | 'palette' | null;

const initial: State = {
  link: 'off', demo: false, info: null, metas: [], active: '', settings: null,
  draft: null, savedJson: '', draftOnPad: false,
  selection: { kind: 'key', index: 0 }, slot: 'tap', usePrimary: true,
  testMode: false, litKey: null, litEnc: null, busy: false, pendingNav: null, dialog: null, confirm: null, outdated: null, pickTick: 0,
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
    set({ link: 'off', demo: false, info: null, testMode: false, litKey: null });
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
  if (s.selection.kind === 'key') return d.keys[s.selection.index]?.[s.slot as 'tap' | 'hold' | 'fn'];
  return d.encoder?.[s.slot as 'cw' | 'ccw' | 'click'];
}

export function setCurrentAction(a: Action): void {
  edit((p) => {
    if (state.selection.kind === 'key') p.keys[state.selection.index][state.slot as 'tap' | 'hold' | 'fn'] = a;
    else (p.encoder ??= {})[state.slot as 'cw' | 'ccw' | 'click'] = a;
  });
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

/** Open a profile that is not on the pad (file or library); it is saved with saveDraft(). */
export function openExternal(p: Profile): void {
  const copy = cloneProfile(p);
  if (state.metas.some((m) => m.id === copy.id) && !state.draftOnPad) {
    copy.id = uniqueId(copy.id, state.metas.map((m) => m.id));
  }
  setDraft(copy, false, false);
  set({ selection: { kind: 'key', index: 0 }, slot: 'tap' });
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
    return { format: 'macropad-backup', version: 1, settings: state.settings, profiles };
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
  const obj = json as { format?: string; profiles?: Profile[] };
  if (obj.format === 'macropad-backup' && Array.isArray(obj.profiles)) {
    await importBackup(obj.profiles, json as { settings?: Settings });
    return;
  }
  const p = json as Profile;
  const issues = validateProfile(p);
  if (issues.length) {
    toast('error', `File non valido:\n${formatIssues(issues)}`);
    return;
  }
  openExternal(p);
  toast('info', 'Profilo aperto: premi “Salva sul pad” per inviarlo');
}

async function importBackup(profiles: Profile[], data: { settings?: Settings }): Promise<void> {
  if (!client) {
    toast('error', 'Collega il pad per ripristinare un backup');
    return;
  }
  for (const p of profiles) {
    const issues = validateProfile(p);
    if (issues.length) {
      toast('error', `Backup non valido (${p.id}):\n${formatIssues(issues)}`);
      return;
    }
  }
  const ok = await guarded(async () => {
    for (const p of profiles) await client!.putProfile(p);
    if (data.settings) {
      const { os, layout } = data.settings;
      await client!.setSettings({ os, layout });
    }
    await client!.setOrder([...profiles.map((p) => p.id), ...state.metas.map((m) => m.id).filter((id) => !profiles.some((p) => p.id === id))]).catch(() => {});
    await refresh();
    return true;
  });
  if (ok) toast('ok', `Backup ripristinato (${profiles.length} profili)`);
}
