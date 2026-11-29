/** Global settings: OS, keyboard layout, display brightness and timings (SPEC.md 4, 5.4). */
import type { HostLayout, HostOs, Settings } from '../model/types';
import { updateSettings, useStore } from '../store';

const DIM = [0, 10, 30, 60, 120, 300];
const OFF = [0, 60, 120, 300, 600, 1800];
const secs = (v: number) => (v === 0 ? 'mai' : v >= 60 ? `${v / 60} min` : `${v} s`);

export function SettingsPanel() {
  const s = useStore();
  const st = s.settings;
  if (!st) return <div class="panel"><p class="hint">Collega il pad per modificare le impostazioni.</p></div>;
  const set = (p: Partial<Settings>) => void updateSettings(p);
  const num = (e: Event) => Number((e.currentTarget as HTMLSelectElement | HTMLInputElement).value);

  return (
    <div class="panel settings">
      <h3>Impostazioni del pad</h3>
      <div class="grid2">
        <label class="inline">
          Sistema operativo del PC
          <select value={st.os} onChange={(e) => set({ os: (e.currentTarget as HTMLSelectElement).value as HostOs })}>
            <option value="win">Windows</option>
            <option value="mac">macOS</option>
            <option value="linux">Linux</option>
          </select>
          <small>Decide cosa significa PRIMARY: Ctrl su Windows e Linux, Cmd su macOS.</small>
        </label>
        <label class="inline">
          Layout della tastiera del PC
          <select value={st.layout} onChange={(e) => set({ layout: (e.currentTarget as HTMLSelectElement).value as HostLayout })}>
            <option value="us">US</option>
            <option value="it-win">Italiano (Windows)</option>
            <option value="it-mac">Italiano (macOS) — parziale</option>
          </select>
          <small>Serve solo per le azioni “Testo”. Le combinazioni di tasti non dipendono dal layout.</small>
        </label>
        <label class="inline">
          Luminosità del display: {st.brightness}%
          <input type="range" min={5} max={100} step={5} value={st.brightness} onChange={(e) => set({ brightness: num(e) })} />
        </label>
        <label class="inline">
          Display attenuato dopo
          <select value={st.dim_s} onChange={(e) => set({ dim_s: num(e) })}>
            {DIM.map((v) => <option value={v}>{secs(v)}</option>)}
          </select>
        </label>
        <label class="inline">
          Display spento dopo
          <select value={st.off_s} onChange={(e) => set({ off_s: num(e) })}>
            {OFF.map((v) => <option value={v}>{secs(v)}</option>)}
          </select>
        </label>
        <label class="inline">
          Rotazione del display
          <select value={st.rotation} onChange={(e) => set({ rotation: num(e) as 0 | 180 })}>
            <option value={0}>0°</option>
            <option value={180}>180°</option>
          </select>
        </label>
        <label class="inline">
          Schermata Home
          <select value={st.home} onChange={(e) => set({ home: (e.currentTarget as HTMLSelectElement).value as Settings['home'] })}>
            <option value="icon">Icona e nome</option>
            <option value="name">Solo nome</option>
            <option value="icon-large">Icona grande</option>
          </select>
        </label>
      </div>
    </div>
  );
}
