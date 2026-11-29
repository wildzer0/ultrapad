/**
 * "Record" button: press a combination on the PC keyboard and it is converted to the
 * firmware format with KeyboardEvent.code (physical keys, layout independent).
 */
import { Circle, Square } from 'lucide-react';
import { useEffect, useRef, useState } from 'react';

import { Button } from '@/components/ui/button';
import { ComboRecorder, formatCombo } from '@/model/keys';

interface Props {
  usePrimary: boolean;
  onResult: (combo: string) => void;
}

export function KeyRecorder({ usePrimary, onResult }: Props) {
  const [recording, setRecording] = useState(false);
  const onResultRef = useRef(onResult); // keeps the effect stable while the parent re-renders
  onResultRef.current = onResult;

  useEffect(() => {
    if (!recording) return;
    const rec = new ComboRecorder(usePrimary);
    const down = (e: KeyboardEvent) => {
      if (e.repeat) return;
      e.preventDefault();
      e.stopPropagation();
      if (e.code === 'Escape' && !e.ctrlKey && !e.metaKey && !e.altKey && !e.shiftKey) {
        setRecording(false); // plain Esc cancels (Esc as a recorded key: type it by hand)
        return;
      }
      rec.keydown(e.code);
    };
    const up = (e: KeyboardEvent) => {
      e.preventDefault();
      rec.keyup(e.code);
      if (rec.finished && rec.result) {
        setRecording(false);
        onResultRef.current(formatCombo(rec.result));
      }
    };
    window.addEventListener('keydown', down, true);
    window.addEventListener('keyup', up, true);
    return () => {
      window.removeEventListener('keydown', down, true);
      window.removeEventListener('keyup', up, true);
    };
  }, [recording, usePrimary]);

  return (
    <Button
      variant={recording ? 'default' : 'outline'}
      size="sm"
      onClick={() => setRecording((r) => !r)}
      aria-live="polite"
      className={recording ? 'animate-pulse' : ''}
    >
      {recording ? <Square className="fill-current" /> : <Circle className="fill-destructive text-destructive" />}
      {recording ? 'Premi la combinazione…' : 'Registra'}
    </Button>
  );
}
