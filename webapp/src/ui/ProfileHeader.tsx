/** Name, icon, colour and the profile actions (save, duplicate, export, delete). */
import { ICON_GLYPHS, ICONS, slugify } from '../model/profile';
import { validateProfile, formatIssues } from '../model/validate';
import { normalizeProfile } from '../model/profile';
import {
  deleteProfile, duplicateDraft, edit, exportDraft, isDirty, saveDraft, useStore,
} from '../store';

export function ProfileHeader() {
  const s = useStore();
  const d = s.draft;
  if (!d) return null;
  const dirty = isDirty(s);
  const issues = validateProfile(normalizeProfile(d));
  const connected = s.link === 'on';

  return (
    <div class="panel">
      <div class="row wrap">
        <label class="inline grow">
          Nome (max 16)
          <input maxLength={16} value={d.name}
            onInput={(e) => {
              const name = (e.currentTarget as HTMLInputElement).value;
              edit((p) => {
                p.name = name;
                if (!s.draftOnPad) p.id = slugify(name || 'profile'); // a profile not on the pad yet follows its name
              });
            }} />
        </label>
        <label class="inline">
          Icona
          <select value={d.icon ?? 'keyboard'} onChange={(e) => edit((p) => (p.icon = (e.currentTarget as HTMLSelectElement).value))}>
            {ICONS.map((i) => <option value={i}>{ICON_GLYPHS[i]} {i}</option>)}
          </select>
        </label>
        <label class="inline">
          Colore
          <input type="color" value={d.color ?? '#4C8DFF'} onInput={(e) => edit((p) => (p.color = (e.currentTarget as HTMLInputElement).value.toUpperCase()))} />
        </label>
      </div>
      <div class="row wrap">
        <span class="hint">id: <code>{d.id}</code>{s.draftOnPad ? '' : ' (nuovo, non ancora sul pad)'}</span>
        <span class="spacer" />
        <button type="button" class="btn primary" disabled={!connected || s.busy || (!dirty && s.draftOnPad)} onClick={() => void saveDraft()}>
          {dirty || !s.draftOnPad ? 'Salva sul pad' : 'Salvato'}
        </button>
        <button type="button" class="btn" onClick={duplicateDraft}>Duplica</button>
        <button type="button" class="btn" onClick={exportDraft}>Esporta</button>
        <button type="button" class="btn danger" disabled={!connected || !s.draftOnPad}
          onClick={() => window.confirm(`Eliminare il profilo “${d.name}” dal pad?`) && void deleteProfile(d.id)}>Elimina</button>
      </div>
      {issues.length > 0 && <pre class="issues">{formatIssues(issues)}</pre>}
      {!connected && <p class="hint">Pad non collegato: puoi modificare ed esportare, ma non salvare sul pad.</p>}
    </div>
  );
}
