/** Export of profiles (file or link) and the import dialog that previews what a file or link contains. */
import { Download, Link2, Plug } from 'lucide-react';
import { useEffect, useState } from 'react';

import { Button } from '@/components/ui/button';
import { Dialog, DialogContent, DialogDescription, DialogFooter, DialogHeader, DialogTitle } from '@/components/ui/dialog';
import { Label } from '@/components/ui/label';
import { planImport, type ConflictMode, type ImportItem } from '@/model/exchange';
import {
  applyImport, closeImport, connectSerial, copyShareLink, exportProfiles, setDialog, useStore,
} from '@/store';

function CheckRow({ checked, onChange, children }: { checked: boolean; onChange: (v: boolean) => void; children: React.ReactNode }) {
  return (
    <label className="flex cursor-pointer items-center gap-3 rounded-lg px-2 py-1.5 text-sm hover:bg-muted/60">
      <input type="checkbox" className="size-4 accent-primary" checked={checked} onChange={(e) => onChange(e.target.checked)} />
      {children}
    </label>
  );
}

export function ExportDialog() {
  const s = useStore();
  const open = s.dialog === 'export';
  const [chosen, setChosen] = useState<Set<string>>(new Set());
  useEffect(() => {
    if (open) setChosen(new Set(s.metas.map((m) => m.id)));
  }, [open]); // eslint-disable-line react-hooks/exhaustive-deps
  const ids = s.metas.map((m) => m.id).filter((id) => chosen.has(id));
  const toggle = (id: string, on: boolean) => setChosen((prev) => {
    const next = new Set(prev);
    if (on) next.add(id); else next.delete(id);
    return next;
  });
  return (
    <Dialog open={open} onOpenChange={(o) => !o && setDialog(null)}>
      <DialogContent>
        <DialogHeader>
          <DialogTitle>Esporta profili</DialogTitle>
          <DialogDescription>Scegli quali profili condividere: un file da scaricare o un link da incollare in una chat.</DialogDescription>
        </DialogHeader>
        <div className="max-h-64 overflow-y-auto rounded-xl border p-1">
          {s.metas.map((m) => (
            <CheckRow key={m.id} checked={chosen.has(m.id)} onChange={(on) => toggle(m.id, on)}>{m.name}</CheckRow>
          ))}
        </div>
        {s.icons.length > 0 && (
          <p className="text-xs text-muted-foreground">Il link non porta le icone personalizzate (sono troppo grandi): per includerle usa “Scarica file”.</p>
        )}
        <DialogFooter className="gap-2 sm:justify-between">
          <Button variant="ghost" size="sm" onClick={() => setChosen(chosen.size === s.metas.length ? new Set() : new Set(s.metas.map((m) => m.id)))}>
            {chosen.size === s.metas.length ? 'Nessuno' : 'Tutti'}
          </Button>
          <div className="flex gap-2">
            <Button variant="outline" disabled={ids.length === 0} onClick={() => void copyShareLink(ids)}><Link2 />Copia link</Button>
            <Button disabled={ids.length === 0} onClick={() => void exportProfiles(ids).then(() => setDialog(null))}><Download />Scarica file</Button>
          </div>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  );
}

export function ImportDialog() {
  const s = useStore();
  const incoming = s.incoming;
  const open = s.dialog === 'import' && incoming !== null;
  const [items, setItems] = useState<ImportItem[]>([]);
  const [mode, setMode] = useState<ConflictMode>('keep-both');
  const [withSettings, setWithSettings] = useState(false);
  const [withIcons, setWithIcons] = useState(true);
  useEffect(() => {
    if (incoming) {
      setItems(planImport(incoming.profiles, s.metas.map((m) => m.id)));
      setWithSettings(false);
      setWithIcons(true);
    }
  }, [incoming]); // eslint-disable-line react-hooks/exhaustive-deps

  const conflicts = items.filter((item) => item.exists && item.selected).length;
  const selected = items.filter((item) => item.selected).length;
  const connected = s.link === 'on';
  const hasSettings = incoming?.settings && (incoming.settings.os || incoming.settings.layout);
  return (
    <Dialog open={open} onOpenChange={(o) => !o && closeImport()}>
      <DialogContent>
        <DialogHeader>
          <DialogTitle>Importa profili</DialogTitle>
          <DialogDescription>
            {incoming?.kind === 'backup' ? 'Un backup completo.' : 'Profili da un file o da un link.'} Scegli cosa mettere sul pad.
          </DialogDescription>
        </DialogHeader>
        <div className="max-h-60 overflow-y-auto rounded-xl border p-1">
          {items.map((item, index) => (
            <CheckRow key={item.profile.id} checked={item.selected}
              onChange={(on) => setItems((prev) => prev.map((x, n) => (n === index ? { ...x, selected: on } : x)))}>
              <span className="flex-1 truncate">{item.profile.name}</span>
              <span className={item.exists ? 'text-xs font-medium text-primary' : 'text-xs text-muted-foreground'}>
                {item.exists ? 'già presente' : 'nuovo'}
              </span>
            </CheckRow>
          ))}
        </div>
        {conflicts > 0 && (
          <fieldset className="flex flex-col gap-1 text-sm">
            <legend className="mb-1 text-xs text-muted-foreground">Per i profili già presenti</legend>
            {([['keep-both', 'Tieni entrambi (la copia importata riceve un nuovo nome)'], ['overwrite', 'Sovrascrivi quello sul pad']] as const).map(([value, text]) => (
              <Label key={value} className="flex cursor-pointer items-center gap-2 font-normal">
                <input type="radio" name="conflict" className="accent-primary" checked={mode === value} onChange={() => setMode(value)} />
                {text}
              </Label>
            ))}
          </fieldset>
        )}
        {incoming && incoming.icons.length > 0 && (
          <CheckRow checked={withIcons} onChange={setWithIcons}>
            Importa anche {incoming.icons.length} {incoming.icons.length === 1 ? 'icona personalizzata' : 'icone personalizzate'} ({incoming.icons.map((i) => i.id).join(', ')})
          </CheckRow>
        )}
        {hasSettings && (
          <CheckRow checked={withSettings} onChange={setWithSettings}>Ripristina anche sistema operativo e layout</CheckRow>
        )}
        {incoming && incoming.problems.length > 0 && (
          <p className="rounded-lg bg-destructive/10 p-2 text-xs text-destructive">
            Non importabili: {incoming.problems.join(' · ')}
          </p>
        )}
        <DialogFooter>
          {connected ? (
            <Button disabled={selected === 0 || s.busy} onClick={() => void applyImport(items, mode, withSettings, withIcons)}>
              Importa {selected} {selected === 1 ? 'profilo' : 'profili'}
            </Button>
          ) : (
            <Button onClick={() => void connectSerial()}><Plug />Collega il pad per importare</Button>
          )}
        </DialogFooter>
      </DialogContent>
    </Dialog>
  );
}
