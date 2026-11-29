/**
 * "Record" button: press a combination on the PC keyboard and it is converted to the
 * firmware format with KeyboardEvent.code (physical keys, layout independent).
 */
import { useEffect, useRef, useState } from 'preact/hooks';

import { ComboRecorder, formatCombo } from '../model/keys';

interface Props {
  usePrimary: boolean;
  onResult: (combo: string) => void;
}

export function KeyRecorder({ usePrimary, onResult }: Props) {
  const [recording, setRecording] = useState(false);
  const recorder = useRef<ComboRecorder | null>(null);

  useEffect(() => {
    if (!recording) return;
    const rec = new ComboRecorder(usePrimary);
    recorder.current = rec;
    const down = (e: KeyboardEvent) => {
      if (e.repeat) return;
      e.preventDefault();
      e.stopPropagation();
      rec.keydown(e.code);
    };
    const up = (e: KeyboardEvent) => {
      e.preventDefault();
      rec.keyup(e.code);
      if (rec.finished && rec.result) {
        setRecording(false);
        onResult(formatCombo(rec.result));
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
    <button type="button" class={recording ? 'btn recording' : 'btn'} onClick={() => setRecording(!recording)}>
      {recording ? 'Premi la combinazione… (clic per annullare)' : '● Registra'}
    </button>
  );
}
