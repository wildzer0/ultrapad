/** Update the firmware straight from the browser (WebUSB + the boot ROM's PICOBOOT interface). */
import { CircleAlert, CircleCheck, Usb } from 'lucide-react';
import { useEffect, useRef, useState } from 'react';

import { Button } from '@/components/ui/button';
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select';
import { downloadRelease, loadReleases, type FirmwareRelease } from '@/firmware/releases';
import { Picoboot, flashUf2, webUsbSupported } from '@/firmware/picoboot';
import { parseUf2, Uf2Error } from '@/firmware/uf2';
import { toast } from '@/store';

type Status =
  | { kind: 'idle' }
  | { kind: 'loading' }
  | { kind: 'ready'; name: string; kib: number }
  | { kind: 'writing'; fraction: number }
  | { kind: 'done' }
  | { kind: 'error'; message: string };

export function UsbFlasher() {
  const input = useRef<HTMLInputElement>(null);
  const [bytes, setBytes] = useState<Uint8Array | null>(null);
  const [status, setStatus] = useState<Status>({ kind: 'idle' });
  const [releases, setReleases] = useState<FirmwareRelease[]>([]);
  const [release, setRelease] = useState<string>('');

  useEffect(() => {
    let alive = true;
    void loadReleases().then((list) => alive && setReleases(list));
    return () => { alive = false; };
  }, []);

  if (!webUsbSupported()) {
    return <p className="text-xs text-muted-foreground">Questo browser non supporta WebUSB (serve Chrome, Edge o Opera): trascina il file .uf2 sull’unità RPI-RP2.</p>;
  }

  const choose = async (file: File) => {
    try {
      const data = new Uint8Array(await file.arrayBuffer());
      const image = parseUf2(data); // checks the file now, before the pad is involved
      setBytes(data);
      setStatus({ kind: 'ready', name: file.name, kib: Math.round((image.end - image.start) / 1024) });
    } catch (e) {
      setBytes(null);
      setStatus({ kind: 'error', message: e instanceof Uf2Error ? e.message : 'Non riesco a leggere il file.' });
    }
  };

  const chooseRelease = async (tag: string) => {
    const entry = releases.find((r) => r.tag === tag);
    if (!entry) return;
    setRelease(tag);
    setBytes(null);
    setStatus({ kind: 'loading' });
    try {
      const data = await downloadRelease(entry);
      const image = parseUf2(data);
      setBytes(data);
      setStatus({ kind: 'ready', name: entry.name, kib: Math.round((image.end - image.start) / 1024) });
    } catch (e) {
      setStatus({ kind: 'error', message: e instanceof Error ? e.message : 'Non riesco a leggere il firmware.' });
    }
  };

  const flash = async () => {
    if (!bytes) return;
    try {
      const device = await Picoboot.request(); // the browser asks which USB device: pick "RP2 Boot"
      setStatus({ kind: 'writing', fraction: 0 });
      await flashUf2(device, bytes, (fraction) => setStatus({ kind: 'writing', fraction }));
      setStatus({ kind: 'done' });
      toast('ok', 'Firmware scritto: il pad si riavvia.');
    } catch (e) {
      if (e instanceof DOMException && e.name === 'NotFoundError') {
        setStatus({ kind: 'ready', name: '', kib: 0 }); // the user closed the picker
        return;
      }
      setStatus({ kind: 'error', message: e instanceof Error ? e.message : 'Aggiornamento non riuscito.' });
    }
  };

  const busy = status.kind === 'writing';
  return (
    <div className="flex flex-col gap-2 rounded-xl border p-3">
      <p className="text-sm font-medium">Aggiorna da qui, senza trascinare il file</p>
      <p className="text-xs text-muted-foreground">
        Con il pad già in modalità aggiornamento (unità RPI-RP2): scegli una versione pubblicata (o un file .uf2 tuo), poi il pad nell’elenco USB. I profili non vengono toccati.
      </p>
      {releases.length > 0 && (
        <Select value={release} onValueChange={(tag) => void chooseRelease(tag)} disabled={status.kind === 'writing'}>
          <SelectTrigger aria-label="Versione del firmware"><SelectValue placeholder="Scegli una versione pubblicata…" /></SelectTrigger>
          <SelectContent>
            {releases.map((r, index) => (
              <SelectItem key={r.tag} value={r.tag}>{r.name} · {r.tag}{r.date && ` · ${r.date}`}{index === 0 && ' (ultima)'}</SelectItem>
            ))}
          </SelectContent>
        </Select>
      )}
      <input ref={input} type="file" accept=".uf2" hidden onChange={(e) => { const f = e.target.files?.[0]; if (f) void choose(f); e.target.value = ''; }} />
      <div className="flex flex-wrap gap-2">
        <Button variant="outline" size="sm" disabled={busy} onClick={() => input.current?.click()}>Scegli il file .uf2…</Button>
        <Button size="sm" disabled={!bytes || busy} onClick={() => void flash()}><Usb />Scrivi sul pad</Button>
      </div>
      {status.kind === 'loading' && <p className="text-xs text-muted-foreground">Scarico il firmware…</p>}
      {status.kind === 'ready' && status.name && <p className="flex items-center gap-1.5 text-xs text-muted-foreground"><CircleCheck className="size-3.5 text-success" />{status.name} · {status.kib} KB, valido per il Pico</p>}
      {status.kind === 'writing' && (
        <div role="progressbar" aria-valuenow={Math.round(status.fraction * 100)} aria-valuemin={0} aria-valuemax={100} className="h-1.5 overflow-hidden rounded-full bg-muted">
          <div className="h-full bg-primary transition-[width]" style={{ width: `${Math.round(status.fraction * 100)}%` }} />
        </div>
      )}
      {status.kind === 'done' && <p className="flex items-center gap-1.5 text-xs"><CircleCheck className="size-3.5 text-success" />Fatto: il pad si riavvia e si ricollega da solo.</p>}
      {status.kind === 'error' && <p className="flex items-start gap-1.5 text-xs text-destructive"><CircleAlert className="mt-0.5 size-3.5 shrink-0" />{status.message}</p>}
    </div>
  );
}
