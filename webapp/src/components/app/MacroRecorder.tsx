/**
 * "Record a macro": while it is on, everything typed on the PC keyboard is captured with its timing and,
 * when you stop, turned into the steps of the sequence (model/macro.ts).
 */
import { Circle, Square } from 'lucide-react';
import { useEffect, useRef, useState } from 'react';

import { Button } from '@/components/ui/button';
import { buildMacro, type RawKey } from '@/model/macro';
import type { Step } from '@/model/types';
import { toast } from '@/store';

interface Props {
  usePrimary: boolean;
  /** How many more steps fit in the sequence. */
  room: number;
  onResult: (steps: Step[]) => void;
}

export function MacroRecorder({ usePrimary, room, onResult }: Props) {
  const [recording, setRecording] = useState(false);
  const [count, setCount] = useState(0);
  const events = useRef<RawKey[]>([]);
  const latest = useRef({ usePrimary, room, onResult });
  latest.current = { usePrimary, room, onResult };

  const stop = () => {
    setRecording(false);
    const macro = buildMacro(events.current, latest.current.usePrimary, Math.max(0, latest.current.room));
    events.current = [];
    if (macro.steps.length === 0) return toast('info', 'Non è stato registrato nulla');
    latest.current.onResult(macro.steps);
    toast(macro.truncated ? 'info' : 'ok', macro.truncated ? 'Registrazione troncata: la sequenza è piena' : `Registrati ${macro.steps.length} passi`);
  };

  useEffect(() => {
    if (!recording) return;
    events.current = [];
    setCount(0);
    const capture = (type: 'down' | 'up') => (e: KeyboardEvent) => {
      e.preventDefault();
      e.stopPropagation();
      if (type === 'down' && e.repeat) return;
      events.current.push({ type, code: e.code, key: e.key, altGraph: e.getModifierState?.('AltGraph'), t: performance.now() });
      if (type === 'down') setCount(events.current.filter((x) => x.type === 'down').length);
    };
    const down = capture('down');
    const up = capture('up');
    window.addEventListener('keydown', down, true);
    window.addEventListener('keyup', up, true);
    return () => {
      window.removeEventListener('keydown', down, true);
      window.removeEventListener('keyup', up, true);
    };
  }, [recording]);

  return (
    <div className="flex flex-wrap items-center gap-2 rounded-lg border border-dashed bg-muted/30 p-2.5">
      <Button
        variant={recording ? 'default' : 'outline'} size="sm" disabled={!recording && room <= 0}
        onClick={() => (recording ? stop() : setRecording(true))} aria-live="polite" className={recording ? 'animate-pulse' : ''}
      >
        {recording ? <Square className="fill-current" /> : <Circle className="fill-destructive text-destructive" />}
        {recording ? `Fine registrazione (${count} tasti)` : 'Registra una macro'}
      </Button>
      <p className="min-w-0 flex-1 text-xs text-muted-foreground">
        {recording
          ? 'Scrivi sulla tastiera del PC, con le pause che vuoi: le pause lunghe diventano passi “Pausa”.'
          : 'Scrivi sulla tastiera e il pad lo ripete: testo, scorciatoie e pause. I passi si aggiungono in fondo.'}
      </p>
    </div>
  );
}
