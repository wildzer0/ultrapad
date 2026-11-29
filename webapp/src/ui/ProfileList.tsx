/** Left sidebar: profiles on the pad (drag to reorder), new/import/library/backup. */
import { useRef, useState } from 'preact/hooks';

import { ICON_GLYPHS } from '../model/profile';
import { DEFAULT_PROFILES } from '../protocol/mockPad';
import {
  activateProfile, createProfile, exportBackup, importFile, isDirty, openExternal, reorder, selectProfile, useStore,
} from '../store';

function confirmDiscard(): boolean {
  return !isDirty() || window.confirm('Hai modifiche non salvate al profilo aperto. Vuoi scartarle?');
}

export function ProfileList() {
  const s = useStore();
  const [dragFrom, setDragFrom] = useState<number | null>(null);
  const fileInput = useRef<HTMLInputElement>(null);

  const drop = (to: number) => {
    if (dragFrom === null || dragFrom === to) return;
    const ids = s.metas.map((m) => m.id);
    const [moved] = ids.splice(dragFrom, 1);
    ids.splice(to, 0, moved);
    setDragFrom(null);
    void reorder(ids);
  };

  return (
    <aside class="panel sidebar">
      <h3>Profili sul pad</h3>
      {s.link !== 'on' && <p class="hint">Collega il pad (o prova la demo) per vedere i profili.</p>}
      <ul class="plist">
        {s.metas.map((m, i) => (
          <li
            key={m.id}
            class={`${s.draft?.id === m.id && s.draftOnPad ? 'selected' : ''}${dragFrom === i ? ' dragging' : ''}`}
            draggable
            onDragStart={() => setDragFrom(i)}
            onDragOver={(e) => e.preventDefault()}
            onDrop={() => drop(i)}
            onDragEnd={() => setDragFrom(null)}
          >
            <button type="button" class="plist-main" onClick={() => confirmDiscard() && void selectProfile(m.id)}>
              <span class="grip" aria-hidden="true">⋮⋮</span>
              <span class="swatch" style={{ background: m.color }}>{ICON_GLYPHS[m.icon] ?? '⌨'}</span>
              <span class="plist-name">{m.name}</span>
            </button>
            {s.active === m.id ? (
              <span class="badge">attivo</span>
            ) : (
              <button type="button" class="btn small" title="Rendi attivo sul pad" onClick={() => void activateProfile(m.id)}>Attiva</button>
            )}
          </li>
        ))}
      </ul>

      <div class="stack">
        <button type="button" class="btn" onClick={() => confirmDiscard() && createProfile()}>+ Nuovo profilo</button>
        <button type="button" class="btn" onClick={() => fileInput.current?.click()}>Importa file…</button>
        <input ref={fileInput} type="file" accept="application/json,.json" hidden
          onChange={(e) => {
            const f = (e.currentTarget as HTMLInputElement).files?.[0];
            if (f && confirmDiscard()) void importFile(f);
            (e.currentTarget as HTMLInputElement).value = '';
          }} />
        <label class="inline">
          Libreria
          <select value="" onChange={(e) => {
            const p = DEFAULT_PROFILES.find((x) => x.id === (e.currentTarget as HTMLSelectElement).value);
            if (p && confirmDiscard()) openExternal(p);
            (e.currentTarget as HTMLSelectElement).value = '';
          }}>
            <option value="">Profili predefiniti…</option>
            {DEFAULT_PROFILES.map((p) => <option value={p.id}>{p.name}</option>)}
          </select>
        </label>
        <button type="button" class="btn" disabled={s.link !== 'on'} onClick={() => void exportBackup()}>Backup completo</button>
      </div>
    </aside>
  );
}
