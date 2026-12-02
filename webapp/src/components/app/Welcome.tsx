/** Shown while no pad is connected: what to do, in one screen. */
import { AlertTriangle, MousePointerClick, Plug } from 'lucide-react';

import { Button } from '@/components/ui/button';
import { cn } from '@/lib/utils';
import { connectDemo, connectSerial, setDialog, useStore } from '@/store';

function PadIllustration() {
  return (
    <div className="relative mx-auto grid w-56 grid-cols-[1fr_auto] items-end gap-3" aria-hidden="true">
      <div className="grid grid-cols-3 gap-2">
        {Array.from({ length: 9 }, (_, i) => (
          <span
            key={i}
            className={cn(
              'aspect-square rounded-xl border bg-gradient-to-b from-card to-muted shadow-sm',
              i === 4 && 'border-primary/50 from-primary/20 to-primary/5 ring-2 ring-primary/30',
            )}
          />
        ))}
      </div>
      <span className="size-16 rounded-full border bg-gradient-to-b from-card to-muted shadow-sm" />
    </div>
  );
}

export function Welcome() {
  const s = useStore();
  const supported = typeof navigator !== 'undefined' && 'serial' in navigator;
  return (
    <main className="mx-auto flex min-h-[calc(100dvh-3.5rem)] max-w-xl flex-col items-center justify-center gap-8 px-6 py-12 text-center">
      <PadIllustration />
      <div className="flex flex-col gap-2">
        <h1 className="text-3xl font-semibold text-balance">Configura il tuo UltraPad</h1>
        <p className="text-balance text-muted-foreground">
          Assegna scorciatoie, testi e macro ai nove tasti e alla manopola. Si fa tutto qui, dal browser: niente da installare.
        </p>
      </div>

      <div className="flex flex-col items-center gap-3">
        <Button size="lg" disabled={!supported || s.link === 'connecting'} onClick={() => void connectSerial()}>
          <Plug />{s.link === 'connecting' ? 'Collego…' : 'Collega il pad'}
        </Button>
        <Button variant="ghost" onClick={() => void connectDemo()}>
          <MousePointerClick />Prova senza il pad
        </Button>
        <Button asChild variant="link" size="sm" className="text-muted-foreground"><a href="#manual">Manual and cheatsheet (in English)</a></Button>
        <Button variant="link" size="sm" className="text-muted-foreground" onClick={() => setDialog('firmware')}>
          Il pad è in modalità aggiornamento? Aggiorna il firmware
        </Button>
      </div>

      {!supported ? (
        <p className="flex max-w-sm items-start gap-2 rounded-xl border border-destructive/30 bg-destructive/10 p-3 text-left text-sm">
          <AlertTriangle className="mt-0.5 size-4 shrink-0 text-destructive" />
          Questo browser non può parlare con il pad. Apri la pagina con Chrome, Edge o Opera su computer.
        </p>
      ) : (
        <p className="text-xs text-muted-foreground">Collega il pad con il cavo USB, poi premi “Collega il pad” e scegli la porta.</p>
      )}
    </main>
  );
}
