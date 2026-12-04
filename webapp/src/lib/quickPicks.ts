/** Ready-made actions for the "what do you want it to do?" step: one click instead of choosing a type and filling it in. */
import type { Action } from '@/model/types';

export interface QuickPick {
  label: string;
  action: Action;
}
export interface QuickGroup {
  title: string;
  picks: QuickPick[];
}

const keys = (combo: string): Action => ({ type: 'keys', keys: combo });
const media = (code: 'VOL_UP' | 'VOL_DOWN' | 'MUTE' | 'PLAY_PAUSE' | 'NEXT' | 'PREV'): Action => ({ type: 'media', code });

/** PRIMARY is Ctrl on Windows/Linux and ⌘ on Mac, so the same pick works everywhere. */
export const QUICK_GROUPS: QuickGroup[] = [
  {
    title: 'Modifica',
    picks: [
      { label: 'Copia', action: keys('PRIMARY+C') },
      { label: 'Incolla', action: keys('PRIMARY+V') },
      { label: 'Taglia', action: keys('PRIMARY+X') },
      { label: 'Annulla', action: keys('PRIMARY+Z') },
      { label: 'Ripristina', action: keys('PRIMARY+SHIFT+Z') },
      { label: 'Salva', action: keys('PRIMARY+S') },
      { label: 'Seleziona tutto', action: keys('PRIMARY+A') },
      { label: 'Trova', action: keys('PRIMARY+F') },
    ],
  },
  {
    title: 'Media',
    picks: [
      { label: 'Play / Pausa', action: media('PLAY_PAUSE') },
      { label: 'Successiva', action: media('NEXT') },
      { label: 'Precedente', action: media('PREV') },
      { label: 'Volume +', action: media('VOL_UP') },
      { label: 'Volume −', action: media('VOL_DOWN') },
      { label: 'Muto', action: media('MUTE') },
    ],
  },
  {
    title: 'Altro',
    picks: [
      { label: 'Nuova scheda', action: keys('PRIMARY+T') },
      { label: 'Chiudi scheda', action: keys('PRIMARY+W') },
      { label: 'Aggiorna pagina', action: keys('PRIMARY+R') },
      { label: 'Invio', action: keys('ENTER') },
      { label: 'Esc', action: keys('ESC') },
      { label: 'Timer Pomodoro', action: { type: 'timer', op: 'toggle', mode: 'pomodoro' } as Action },
    ],
  },
];
