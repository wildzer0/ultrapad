/** User-visible texts that are reused in several places (the UI is in Italian). */
export const SLOT_LABELS: Record<string, string> = {
  tap: 'Tocco', hold: 'Pressione lunga', fn: 'Fn (manopola premuta)',
  cw: 'Orario', ccw: 'Antiorario', click: 'Click',
};

export const TYPE_LABELS: Record<string, string> = {
  none: 'Nessuna azione', keys: 'Combinazione di tasti', text: 'Testo', seq: 'Sequenza',
  media: 'Controllo multimediale', mouse: 'Mouse', profile: 'Cambia profilo', delay: 'Pausa',
};

export const MEDIA_LABELS: Record<string, string> = {
  VOL_UP: 'Volume +', VOL_DOWN: 'Volume −', MUTE: 'Muto', PLAY_PAUSE: 'Play / Pausa',
  NEXT: 'Traccia successiva', PREV: 'Traccia precedente', BRIGHT_UP: 'Luminosità +', BRIGHT_DOWN: 'Luminosità −',
};
