/** Title row of the open profile (inline name, active state, menu) and the unsaved-changes bar. */
import { useState } from 'react';
import { Copy, Download, MoreHorizontal, Play, Printer, Save, Trash2, Undo2 } from 'lucide-react';

import { Badge } from '@/components/ui/badge';
import { Button } from '@/components/ui/button';
import { DropdownMenu, DropdownMenuContent, DropdownMenuItem, DropdownMenuSeparator, DropdownMenuTrigger } from '@/components/ui/dropdown-menu';
import { Kbd } from '@/components/ui/kbd';
import { IconPicker } from '@/components/app/IconPicker';
import { ProfileIcon } from '@/components/app/ProfileIcon';
import { clashingProfiles, freeColor } from '@/lib/colorClash';
import { printLegend } from '@/lib/legend';
import { DEFAULT_COLOR } from '@/model/profile';
import {
  activateProfile, askConfirm, discardChanges, duplicateDraft, edit, exportDraft, isDirty, saveDraft, useStore,
} from '@/store';

export function ProfileBar() {
  const s = useStore();
  const [picking, setPicking] = useState(false);
  const d = s.draft;
  if (!d) return null;
  const active = s.draftOnPad && s.active === d.id;
  const clashes = clashingProfiles(d.color ?? DEFAULT_COLOR, d.id, s.metas);

  return (
    <div className="flex flex-col gap-2">
    <div className="flex items-center gap-2">
      <input
        value={d.name}
        maxLength={16}
        aria-label="Nome del profilo"
        onChange={(e) => edit((p) => (p.name = e.target.value))}
        className="min-w-0 flex-1 rounded-lg border border-transparent bg-transparent px-2 py-1 text-2xl font-semibold tracking-tight outline-none transition-colors hover:border-input focus-visible:border-input focus-visible:bg-card focus-visible:ring-[3px] focus-visible:ring-ring"
      />
      <Button variant="outline" size="icon" aria-label="Icona del profilo" title="Cambia icona" onClick={() => setPicking(true)} className="text-lg">
        <ProfileIcon name={d.icon ?? 'keyboard'} />
      </Button>
      <IconPicker
        open={picking} onOpenChange={setPicking} value={d.icon ?? 'keyboard'} color={d.color ?? DEFAULT_COLOR} title="Icona del profilo"
        onSelect={(ref) => edit((p) => (p.icon = ref ?? 'keyboard'))}
      />
      <input
        type="color"
        aria-label="Colore del profilo"
        value={d.color ?? DEFAULT_COLOR}
        onChange={(e) => edit((p) => (p.color = e.target.value.toUpperCase()))}
        className="size-9 shrink-0 cursor-pointer rounded-lg border bg-transparent p-0.5"
      />
      {s.draftOnPad && (active ? (
        <Badge variant="success"><Play className="size-2.5 fill-current" />Attivo sul pad</Badge>
      ) : (
        <Button variant="outline" size="sm" onClick={() => void activateProfile(d.id)}><Play />Rendi attivo</Button>
      ))}
      <DropdownMenu>
        <DropdownMenuTrigger asChild>
          <Button variant="ghost" size="icon" aria-label="Altre azioni sul profilo"><MoreHorizontal /></Button>
        </DropdownMenuTrigger>
        <DropdownMenuContent align="end">
          <DropdownMenuItem onSelect={duplicateDraft}><Copy />Duplica</DropdownMenuItem>
          <DropdownMenuItem onSelect={exportDraft}><Download />Esporta file</DropdownMenuItem>
          <DropdownMenuItem onSelect={() => printLegend(d)}><Printer />Stampa la legenda dei tasti</DropdownMenuItem>
          {s.draftOnPad && (
            <>
              <DropdownMenuSeparator />
              <DropdownMenuItem destructive onSelect={() => askConfirm({ kind: 'delete', id: d.id, name: d.name })}><Trash2 />Elimina…</DropdownMenuItem>
            </>
          )}
        </DropdownMenuContent>
      </DropdownMenu>
    </div>
    {clashes.length > 0 && (
      <p className="flex flex-wrap items-center gap-2 text-xs text-muted-foreground">
        Colore quasi uguale a {clashes.map((m) => m.name).join(', ')}: sul pad l’anello sembrerebbe lo stesso.
        <Button variant="outline" size="sm" onClick={() => edit((p) => (p.color = freeColor(d.id, s.metas)))}>Usa un colore libero</Button>
      </p>
    )}
    </div>
  );
}

/** Floating bar shown only while there is something to save. */
export function SaveBar() {
  const s = useStore();
  const show = s.draft !== null && (isDirty(s) || !s.draftOnPad);
  if (!show) return null;
  return (
    <div className="pointer-events-none fixed inset-x-0 bottom-4 z-40 flex justify-center px-4">
      <div className="pointer-events-auto flex w-full max-w-md animate-in items-center gap-2 rounded-2xl border bg-popover p-2 pl-4 shadow-2xl duration-300 fade-in-0 slide-in-from-bottom-4">
        <span className="min-w-0 flex-1 truncate text-sm">{s.draftOnPad ? 'Modifiche non salvate' : 'Nuovo profilo non ancora sul pad'}</span>
        <Button variant="ghost" size="sm" disabled={s.busy} onClick={() => void discardChanges()}><Undo2 />Annulla</Button>
        <Button size="sm" disabled={s.busy} onClick={() => void saveDraft()}>
          <Save />Salva sul pad <Kbd className="ml-1 h-5 min-w-5 border-primary-foreground/30 bg-primary-foreground/15 text-[10px] text-primary-foreground">⌘S</Kbd>
        </Button>
      </div>
    </div>
  );
}
