/** Settings, backup, firmware, confirmations and the command palette. */
import { Download, FileUp, HardDriveDownload, Layers, Moon, Plus, RotateCcw, Save, Settings2, Sun, Upload } from 'lucide-react';
import { useRef } from 'react';

import { Button } from '@/components/ui/button';
import {
  AlertDialog, AlertDialogAction, AlertDialogCancel, AlertDialogContent, AlertDialogDescription, AlertDialogTitle,
  Dialog, DialogContent, DialogDescription, DialogFooter, DialogHeader, DialogTitle,
} from '@/components/ui/dialog';
import { CommandDialog, CommandEmpty, CommandGroup, CommandInput, CommandItem, CommandList, CommandShortcut } from '@/components/ui/command';
import { Label } from '@/components/ui/label';
import { DisplaySettings } from '@/components/app/DisplaySettings';
import { ExportDialog, ImportDialog } from '@/components/app/ExchangeDialogs';
import { UsbFlasher } from '@/components/app/UsbFlasher';
import { Switch } from '@/components/ui/switch';
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select';
import { useTheme } from '@/lib/theme';
import { PROTO, type HostLayout, type HostOs } from '@/model/types';
import {
  askConfirm, createProfile, deleteProfile, dismissOutdated, updateOutdatedPad, exportBackup, exportDraft, factoryReset, guard, importFile, isDirty,
  rebootToBootloader, resolveNav, saveDraft, selectProfile, setDialog, updateSettings, useStore,
} from '@/store';

/** Allowed values for the display-off timeout, in seconds (0 = never): same steps as the firmware. */
const OFF_STEPS = [0, 60, 120, 300, 600, 1800];
const secs = (v: number) => (v === 0 ? 'mai' : v >= 60 ? `${v / 60} min` : `${v} s`);

/** Choices offered for the gesture timings, in milliseconds (the pad accepts any value in range). */
const LONG_PRESS_STEPS = [300, 400, 500, 600, 800, 1000, 1500];
const HOME_TIMEOUT_STEPS = [0, 10, 20, 30, 60, 120];
const MESSAGE_STEPS = [500, 1000, 2000, 3000, 5000];
const msText = (v: number) => `${v / 1000} s`.replace('.', ',');
const HOLD_STEPS = [200, 300, 400, 500, 700, 1000];
const COMBO_STEPS = [30, 50, 80, 120, 200];
const TAP_STEPS = [150, 200, 300, 400, 500];

/** Offer the saved value too, even when it is not one of the usual steps (e.g. set with the Python tool). */
const withCurrent = (steps: number[], current: number) => (steps.includes(current) ? steps : [...steps, current].sort((x, y) => x - y));

const RELEASES = 'https://github.com/wildzer0/ultrapad/releases';

export function SettingsDialog() {
  const s = useStore();
  return (
    <Dialog open={s.dialog === 'settings'} onOpenChange={(o) => !o && setDialog(null)}>
      <DialogContent>
        <DialogHeader>
          <DialogTitle>Impostazioni</DialogTitle>
          <DialogDescription>Dicono al pad com’è fatto il tuo computer, così scorciatoie e testi escono giusti, e come si comporta il display.</DialogDescription>
        </DialogHeader>
        {s.settings && (
          <div className="flex flex-col gap-5">
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="os">Sistema operativo del PC</Label>
              <Select value={s.settings.os} onValueChange={(v) => void updateSettings({ os: v as HostOs })}>
                <SelectTrigger id="os"><SelectValue /></SelectTrigger>
                <SelectContent>
                  <SelectItem value="win">Windows</SelectItem>
                  <SelectItem value="mac">macOS</SelectItem>
                  <SelectItem value="linux">Linux</SelectItem>
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">Decide se “Ctrl/⌘” è Ctrl (Windows, Linux) o ⌘ (Mac).</p>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="layout">Layout della tastiera del PC</Label>
              <Select value={s.settings.layout} onValueChange={(v) => void updateSettings({ layout: v as HostLayout })}>
                <SelectTrigger id="layout"><SelectValue /></SelectTrigger>
                <SelectContent>
                  <SelectItem value="us">Americana (US)</SelectItem>
                  <SelectItem value="it-win">Italiana, Windows</SelectItem>
                  <SelectItem value="it-mac">Italiana, Mac</SelectItem>
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">Serve alle azioni “Testo”: lo stesso carattere si scrive con tasti diversi.</p>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="rotation">Rotazione del display</Label>
              <Select value={String(s.settings.rotation)} onValueChange={(v) => void updateSettings({ rotation: Number(v) as 0 | 180 })}>
                <SelectTrigger id="rotation"><SelectValue /></SelectTrigger>
                <SelectContent>
                  <SelectItem value="0">0°</SelectItem>
                  <SelectItem value="180">180°</SelectItem>
                </SelectContent>
              </Select>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="off">Display spento dopo</Label>
              <Select value={String(s.settings.off_s)} onValueChange={(v) => void updateSettings({ off_s: Number(v) })}>
                <SelectTrigger id="off"><SelectValue /></SelectTrigger>
                <SelectContent>
                  {OFF_STEPS.map((v) => <SelectItem key={v} value={String(v)}>{secs(v)}</SelectItem>)}
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">
                Il modulo non ha il pin della retroilluminazione: la luminosità non si regola e non c’è attenuazione, solo lo spegnimento.
              </p>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="message-ms">Durata dei messaggi sul display</Label>
              <Select value={String(s.settings.message_ms)} onValueChange={(v) => void updateSettings({ message_ms: Number(v) })}>
                <SelectTrigger id="message-ms"><SelectValue /></SelectTrigger>
                <SelectContent>
                  {withCurrent(MESSAGE_STEPS, s.settings.message_ms).map((v) => <SelectItem key={v} value={String(v)}>{msText(v)}</SelectItem>)}
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">Quanto restano il nome del tasto premuto, il suo dettaglio (tenendo premuta la manopola) e la riga sotto la mappa.</p>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="home-timeout">Ritorno alla Home dopo</Label>
              <Select value={String(s.settings.home_timeout_s)} onValueChange={(v) => void updateSettings({ home_timeout_s: Number(v) })}>
                <SelectTrigger id="home-timeout"><SelectValue /></SelectTrigger>
                <SelectContent>
                  {withCurrent(HOME_TIMEOUT_STEPS, s.settings.home_timeout_s).map((v) => <SelectItem key={v} value={String(v)}>{secs(v)}</SelectItem>)}
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">Se lasci Mappa, Test o Impostazioni aperti, il display torna da solo alla Home.</p>
            </div>
            <div className="flex items-center justify-between gap-3 rounded-xl border bg-card px-4 py-3">
              <div className="min-w-0">
                <Label htmlFor="enc-invert">Inverti il verso della manopola</Label>
                <p className="text-xs text-muted-foreground">Se girando in senso orario succede l’azione “antiorario”.</p>
              </div>
              <Switch id="enc-invert" checked={s.settings.enc_invert} onCheckedChange={(on) => void updateSettings({ enc_invert: on })} />
            </div>
            <details className="rounded-xl border bg-card px-4 py-3">
              <summary className="cursor-pointer text-sm font-medium">Avanzate: tempi dei gesti, schermo e timer</summary>
              <div className="mt-4 flex flex-col gap-5">
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="long-press">Pressione lunga della manopola (indietro nei menu)</Label>
              <Select value={String(s.settings.long_press_ms)} onValueChange={(v) => void updateSettings({ long_press_ms: Number(v) })}>
                <SelectTrigger id="long-press"><SelectValue /></SelectTrigger>
                <SelectContent>
                  {withCurrent(LONG_PRESS_STEPS, s.settings.long_press_ms).map((v) => <SelectItem key={v} value={String(v)}>{v} ms</SelectItem>)}
                </SelectContent>
              </Select>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="key-hold">Pressione lunga dei tasti</Label>
              <Select value={String(s.settings.hold_ms)} onValueChange={(v) => void updateSettings({ hold_ms: Number(v) })}>
                <SelectTrigger id="key-hold"><SelectValue /></SelectTrigger>
                <SelectContent>
                  {withCurrent(HOLD_STEPS, s.settings.hold_ms).map((v) => <SelectItem key={v} value={String(v)}>{v} ms</SelectItem>)}
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">Vale per i tasti che hanno un’azione “Lunga”.</p>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="combo-ms">Tempo per le combinazioni</Label>
              <Select value={String(s.settings.combo_ms)} onValueChange={(v) => void updateSettings({ combo_ms: Number(v) })}>
                <SelectTrigger id="combo-ms"><SelectValue /></SelectTrigger>
                <SelectContent>
                  {withCurrent(COMBO_STEPS, s.settings.combo_ms).map((v) => <SelectItem key={v} value={String(v)}>{v} ms</SelectItem>)}
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">Due tasti premuti entro questo tempo contano come insieme. I tasti di una combinazione partono con questo ritardo.</p>
            </div>
            <div className="flex flex-col gap-1.5">
              <Label htmlFor="tap-ms">Tempo tra i tocchi (doppio e triplo)</Label>
              <Select value={String(s.settings.tap_ms)} onValueChange={(v) => void updateSettings({ tap_ms: Number(v) })}>
                <SelectTrigger id="tap-ms"><SelectValue /></SelectTrigger>
                <SelectContent>
                  {withCurrent(TAP_STEPS, s.settings.tap_ms).map((v) => <SelectItem key={v} value={String(v)}>{v} ms</SelectItem>)}
                </SelectContent>
              </Select>
              <p className="text-xs text-muted-foreground">Vale per i tasti con un’azione “Doppio” o “Triplo”: il tocco singolo parte dopo questo tempo.</p>
            </div>
            <div className="flex items-center justify-between gap-3 rounded-xl border bg-card px-4 py-3">
              <div className="min-w-0">
                <Label htmlFor="release-trigger">Esegui al rilascio</Label>
                <p className="text-xs text-muted-foreground">Premendo un tasto il display mostra cosa farebbe; l’azione parte solo quando lo rilasci. Girando la manopola mentre lo tieni premuto annulli.</p>
              </div>
              <Switch id="release-trigger" checked={s.settings.release_trigger} onCheckedChange={(on) => void updateSettings({ release_trigger: on })} />
            </div>
                <DisplaySettings settings={s.settings} />
              </div>
            </details>
          </div>
        )}
      </DialogContent>
    </Dialog>
  );
}

export function BackupDialog() {
  const s = useStore();
  const file = useRef<HTMLInputElement>(null);
  return (
    <Dialog open={s.dialog === 'backup'} onOpenChange={(o) => !o && setDialog(null)}>
      <DialogContent>
        <DialogHeader>
          <DialogTitle>Backup e ripristino</DialogTitle>
          <DialogDescription>Un file con tutti i profili e le impostazioni, da conservare o da portare su un altro pad.</DialogDescription>
        </DialogHeader>
        <div className="flex flex-col gap-2">
          <Button variant="outline" className="justify-start" onClick={() => void exportBackup()}><Download />Scarica il backup</Button>
          <Button variant="outline" className="justify-start" onClick={() => setDialog('export')}><FileUp />Esporta alcuni profili o copia un link…</Button>
          <Button variant="outline" className="justify-start" onClick={() => file.current?.click()}><Upload />Importa o ripristina da un file…</Button>
          <input ref={file} type="file" accept="application/json,.json" hidden
            onChange={(e) => {
              const f = e.target.files?.[0];
              if (f) void importFile(f);
              e.target.value = '';
            }} />
        </div>
        <div className="rounded-xl border border-destructive/25 bg-destructive/5 p-3">
          <p className="text-sm font-medium">Ricomincia da capo</p>
          <p className="mb-2 text-xs text-muted-foreground">Cancella i tuoi profili e rimette quelli di fabbrica.</p>
          <Button variant="destructive" size="sm" onClick={() => askConfirm({ kind: 'reset' })}><RotateCcw />Ripristina i profili di fabbrica…</Button>
        </div>
      </DialogContent>
    </Dialog>
  );
}

export function FirmwareDialog() {
  const s = useStore();
  const i = s.info;
  return (
    <Dialog open={s.dialog === 'firmware'} onOpenChange={(o) => !o && setDialog(null)}>
      <DialogContent>
        <DialogHeader>
          <DialogTitle>Firmware</DialogTitle>
          <DialogDescription>Aggiorna il pad senza premere BOOTSEL.</DialogDescription>
        </DialogHeader>
        {i && (
          <dl className="tabular grid grid-cols-2 gap-x-4 gap-y-1 rounded-xl bg-muted/50 p-3 text-sm">
            <dt className="text-muted-foreground">Versione</dt><dd className="text-right font-mono">{i.fw}</dd>
            <dt className="text-muted-foreground">Protocollo</dt><dd className="text-right font-mono">{i.proto}</dd>
            <dt className="text-muted-foreground">Profili</dt><dd className="text-right font-mono">{i.profiles} / {i.max_profiles}</dd>
          </dl>
        )}
        <ol className="list-decimal space-y-1.5 pl-5 text-sm text-muted-foreground">
          <li>Scarica l’ultimo file <span className="font-mono text-foreground">.uf2</span> dalle <a className="text-primary underline underline-offset-2" href={RELEASES} target="_blank" rel="noreferrer">release</a>.</li>
          <li>Premi “Riavvia per aggiornare”: sul computer compare l’unità <span className="font-mono text-foreground">RPI-RP2</span>.</li>
          <li>Trascina il file .uf2 sull’unità. Il pad si riavvia da solo.</li>
        </ol>
        <Button disabled={s.demo || s.busy || s.link !== 'on'} onClick={() => void rebootToBootloader()}>
          <HardDriveDownload />Riavvia per aggiornare{s.demo && ' (non disponibile nella demo)'}{!s.demo && s.link !== 'on' && ' (collega prima il pad)'}
        </Button>
        <UsbFlasher />
        <details className="text-sm">
          <summary className="cursor-pointer text-muted-foreground">Il pad non risponde?</summary>
          <ul className="mt-2 list-disc space-y-1 pl-5 text-muted-foreground">
            <li>Tieni <b className="text-foreground">premuta la manopola</b> mentre colleghi il cavo USB: entra comunque in modalità aggiornamento.</li>
            <li>Sul pad: pressione lunga sulla manopola → <i>Settings</i> → <i>Update FW</i> (due click).</li>
            <li>Ultima risorsa: apri il case e tieni premuto BOOTSEL mentre colleghi l’USB.</li>
          </ul>
        </details>
      </DialogContent>
    </Dialog>
  );
}

/** Asks what to do with unsaved edits before leaving the open profile. */
export function UnsavedDialog() {
  const s = useStore();
  return (
    <AlertDialog open={s.pendingNav !== null}>
      <AlertDialogContent>
        <AlertDialogTitle>Salvare le modifiche?</AlertDialogTitle>
        <AlertDialogDescription>Il profilo “{s.draft?.name}” ha modifiche che non sono ancora sul pad.</AlertDialogDescription>
        <DialogFooter>
          <AlertDialogCancel onClick={() => void resolveNav('cancel')}>Resta qui</AlertDialogCancel>
          <Button variant="outline" onClick={() => void resolveNav('discard')}>Scarta</Button>
          <AlertDialogAction onClick={() => void resolveNav('save')}>Salva e continua</AlertDialogAction>
        </DialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  );
}

/** The pad has an older firmware than this page speaks: offer the way out (update it). */
export function OutdatedDialog() {
  const s = useStore();
  return (
    <AlertDialog open={s.outdated !== null}>
      <AlertDialogContent>
        <AlertDialogTitle>Il firmware del pad è più vecchio</AlertDialogTitle>
        <AlertDialogDescription>
          Il pad parla il protocollo {s.outdated?.padProto}, questa pagina il {PROTO}. Per usarlo va aggiornato il firmware: il pad si riavvia in modalità aggiornamento e poi scrivi il file .uf2 (dalla stessa finestra, o trascinandolo sull’unità RPI-RP2).
        </AlertDialogDescription>
        <DialogFooter>
          <AlertDialogCancel onClick={dismissOutdated}>Non ora</AlertDialogCancel>
          <AlertDialogAction onClick={() => void updateOutdatedPad()}>Riavvia per aggiornare</AlertDialogAction>
        </DialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  );
}

/** Confirmation of destructive actions (delete a profile, factory reset). */
export function ConfirmDialog() {
  const s = useStore();
  const c = s.confirm;
  return (
    <AlertDialog open={c !== null}>
      <AlertDialogContent>
        <AlertDialogTitle>{c?.kind === 'reset' ? 'Ripristinare i profili di fabbrica?' : `Eliminare “${c?.kind === 'delete' ? c.name : ''}”?`}</AlertDialogTitle>
        <AlertDialogDescription>
          {c?.kind === 'reset' ? 'Tutti i tuoi profili verranno cancellati dal pad. Non si può annullare.' : 'Il profilo verrà cancellato dal pad. Non si può annullare.'}
        </AlertDialogDescription>
        <DialogFooter>
          <AlertDialogCancel onClick={() => askConfirm(null)}>Annulla</AlertDialogCancel>
          <AlertDialogAction
            className="bg-destructive text-white hover:bg-destructive/90"
            onClick={() => {
              askConfirm(null);
              if (c?.kind === 'delete') void deleteProfile(c.id);
              else if (c?.kind === 'reset') void factoryReset().then(() => setDialog(null));
            }}
          >
            {c?.kind === 'reset' ? 'Ripristina' : 'Elimina'}
          </AlertDialogAction>
        </DialogFooter>
      </AlertDialogContent>
    </AlertDialog>
  );
}

export function CommandPalette() {
  const s = useStore();
  const { dark, toggle } = useTheme();
  const run = (fn: () => void) => () => {
    setDialog(null);
    fn();
  };
  return (
    <CommandDialog
      open={s.dialog === 'palette'}
      onOpenChange={(o) => setDialog(o ? 'palette' : null)}
      title="Cerca o esegui"
      description="Cerca un profilo o un comando"
    >
      <CommandInput placeholder="Cerca un profilo o un comando…" />
      <CommandList>
        <CommandEmpty>Nessun risultato.</CommandEmpty>
        <CommandGroup heading="Profili">
          {s.metas.map((m) => (
            <CommandItem key={m.id} value={`profilo ${m.name}`} onSelect={run(() => guard(() => void selectProfile(m.id)))}>
              <Layers />{m.name}{s.active === m.id && <CommandShortcut>attivo</CommandShortcut>}
            </CommandItem>
          ))}
        </CommandGroup>
        <CommandGroup heading="Azioni">
          <CommandItem value="nuovo profilo" onSelect={run(() => guard(() => createProfile()))}><Plus />Nuovo profilo</CommandItem>
          <CommandItem value="salva sul pad" disabled={!isDirty(s) && s.draftOnPad} onSelect={run(() => void saveDraft())}><Save />Salva sul pad<CommandShortcut>⌘S</CommandShortcut></CommandItem>
          <CommandItem value="esporta profilo file" onSelect={run(exportDraft)}><FileUp />Esporta il profilo aperto</CommandItem>
          <CommandItem value="esporta condividi link profili" onSelect={run(() => setDialog('export'))}><FileUp />Esporta o condividi profili…</CommandItem>
          <CommandItem value="backup ripristino" onSelect={run(() => setDialog('backup'))}><Download />Backup e ripristino</CommandItem>
          <CommandItem value="impostazioni sistema layout" onSelect={run(() => setDialog('settings'))}><Settings2 />Impostazioni</CommandItem>
          <CommandItem value="firmware aggiornamento" onSelect={run(() => setDialog('firmware'))}><HardDriveDownload />Firmware</CommandItem>
          <CommandItem value="tema chiaro scuro" onSelect={run(toggle)}>{dark ? <Sun /> : <Moon />}Cambia tema</CommandItem>
        </CommandGroup>
      </CommandList>
    </CommandDialog>
  );
}

/** Every dialog of the app, mounted once. */
export function Dialogs() {
  return (
    <>
      <SettingsDialog />
      <BackupDialog />
      <ExportDialog />
      <ImportDialog />
      <FirmwareDialog />
      <UnsavedDialog />
      <ConfirmDialog />
      <OutdatedDialog />
      <CommandPalette />
    </>
  );
}
