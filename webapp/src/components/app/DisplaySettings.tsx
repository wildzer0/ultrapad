/** Screensaver and timer colours (Settings dialog). Each change is sent to the pad at once, like the other settings. */
import { Plus, X } from 'lucide-react';
import { useEffect, useState } from 'react';

import { IconPicker } from '@/components/app/IconPicker';
import { ProfileIcon } from '@/components/app/ProfileIcon';
import { Button } from '@/components/ui/button';
import { Input } from '@/components/ui/input';
import { Label } from '@/components/ui/label';
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select';
import { clockText, MAX_CUSTOM_TIMERS, timerSeconds } from '@/lib/actionMeta';
import type { Settings } from '@/model/types';
import { updateSettings, useStore } from '@/store';

const LEVELS = [5, 10, 15, 20, 30, 40, 60];
const STYLES: Record<Settings['standby'], string> = {
  logo: 'Logo del pad',
  icon: 'Un’icona',
  text: 'Un testo',
  blank: 'Nero',
};

/** The text the pad can show: plain printable characters, at most 12 (no quotes or backslashes). */
export function cleanStandbyText(text: string): string {
  return text.replace(/[^\x20-\x7e]|["\\]/g, '').slice(0, 12);
}

const TIMER_COLOURS: { key: 'timer_work' | 'timer_rest' | 'timer_done'; label: string; fallback: string; hint: string }[] = [
  { key: 'timer_work', label: 'Lavoro e conto alla rovescia', fallback: '', hint: 'Predefinito: il colore del profilo' },
  { key: 'timer_rest', label: 'Pausa del pomodoro', fallback: '#2EB67D', hint: 'Predefinito: verde' },
  { key: 'timer_done', label: 'Tempo scaduto', fallback: '#E5484D', hint: 'Predefinito: rosso' },
];
const DEFAULT_COLOURS: Record<string, string> = { timer_work: '', timer_rest: '#2EB67D', timer_done: '#E5484D' };

export function DisplaySettings({ settings }: { settings: Settings }) {
  const s = useStore();
  const [text, setText] = useState(settings.standby_text);
  const [picking, setPicking] = useState(false);
  useEffect(() => setText(settings.standby_text), [settings.standby_text]);
  const profileColor = s.draft?.color ?? '#4C8DFF';
  const commitText = () => {
    const clean = cleanStandbyText(text);
    setText(clean);
    if (clean !== settings.standby_text) void updateSettings({ standby_text: clean });
  };
  const style = settings.standby;
  const tint = `color-mix(in srgb, ${settings.standby_color} ${settings.standby_level}%, black)`;

  return (
    <>
      <section aria-label="Screensaver" className="flex flex-col gap-3 rounded-xl border bg-card px-4 py-3">
        <div>
          <h3 className="text-sm font-medium">Screensaver</h3>
          <p className="text-xs text-muted-foreground">Cosa mostra il display quando va a riposo (dopo “Display spento dopo”). Il modulo non si spegne davvero: lo schermo resta acceso ma scuro.</p>
        </div>
        <div className="flex items-center gap-4">
          <div role="img" aria-label="Anteprima dello screensaver" className="flex size-24 shrink-0 items-center justify-center overflow-hidden rounded-full border-2 bg-black text-center"
            style={{ borderColor: style === 'blank' ? 'transparent' : tint, color: tint }}>
            {style === 'icon' && <ProfileIcon name={settings.standby_icon || s.draft?.icon || 'keyboard'} className="text-4xl" />}
            {style === 'text' && <span className="px-2 text-sm font-semibold leading-tight">{settings.standby_text}</span>}
            {style === 'logo' && (
              <span className="flex flex-col items-center gap-1">
                <span className="grid grid-cols-3 gap-0.5">{Array.from({ length: 9 }, (_, n) => <span key={n} className={n === 4 ? 'size-2 rounded-full bg-current' : 'size-2 rounded-[2px] bg-current opacity-70'} />)}</span>
                <span className="text-[8px]">{settings.standby_text}</span>
              </span>
            )}
          </div>
          <div className="flex min-w-0 flex-1 flex-col gap-2">
            <Select value={style} onValueChange={(v) => void updateSettings({ standby: v as Settings['standby'] })}>
              <SelectTrigger aria-label="Stile dello screensaver"><SelectValue /></SelectTrigger>
              <SelectContent>
                {(Object.keys(STYLES) as Settings['standby'][]).map((k) => <SelectItem key={k} value={k}>{STYLES[k]}</SelectItem>)}
              </SelectContent>
            </Select>
            {(style === 'logo' || style === 'text') && (
              <Input aria-label="Testo dello screensaver" value={text} maxLength={12} placeholder="Testo (max 12 caratteri)"
                onChange={(e) => setText(cleanStandbyText(e.target.value))} onBlur={commitText} onKeyDown={(e) => e.key === 'Enter' && commitText()} />
            )}
            {style === 'icon' && (
              <div className="flex items-center gap-2">
                <Button variant="outline" size="sm" aria-label="Icona dello screensaver" onClick={() => setPicking(true)}>
                  {settings.standby_icon ? <ProfileIcon name={settings.standby_icon} /> : null}{settings.standby_icon ? 'Cambia icona' : 'Come il profilo'}
                </Button>
                {settings.standby_icon && <Button variant="ghost" size="sm" onClick={() => void updateSettings({ standby_icon: '' })}>Come il profilo</Button>}
              </div>
            )}
            {style !== 'blank' && (
              <div className="flex items-center gap-2">
                <input type="color" aria-label="Colore dello screensaver" value={settings.standby_color}
                  onChange={(e) => void updateSettings({ standby_color: e.target.value.toUpperCase() })}
                  className="size-8 cursor-pointer rounded-lg border bg-transparent p-0.5" />
                <Label htmlFor="standby-level" className="text-xs text-muted-foreground">Intensità</Label>
                <Select value={String(settings.standby_level)} onValueChange={(v) => void updateSettings({ standby_level: Number(v) })}>
                  <SelectTrigger id="standby-level" className="w-24"><SelectValue /></SelectTrigger>
                  <SelectContent>
                    {(LEVELS.includes(settings.standby_level) ? LEVELS : [...LEVELS, settings.standby_level].sort((a, b) => a - b)).map((v) => <SelectItem key={v} value={String(v)}>{v}%</SelectItem>)}
                  </SelectContent>
                </Select>
              </div>
            )}
          </div>
        </div>
        <p className="text-xs text-muted-foreground">Con un timer in corso il display resta acceso e mostra la pagina del timer: lo screensaver entra solo a timer fermo.</p>
        <IconPicker open={picking} onOpenChange={setPicking} value={settings.standby_icon || undefined} color={settings.standby_color} allowNone title="Icona dello screensaver"
          onSelect={(ref) => void updateSettings({ standby_icon: ref ?? '' })} />
      </section>

      <CustomTimers settings={settings} />

      <section aria-label="Colori del timer" className="flex flex-col gap-2 rounded-xl border bg-card px-4 py-3">
        <div>
          <h3 className="text-sm font-medium">Colori del timer</h3>
          <p className="text-xs text-muted-foreground">L’anello e le cifre del timer, nella pagina Timer e sulla Home.</p>
        </div>
        {TIMER_COLOURS.map(({ key, label, hint }) => {
          const value = settings[key];
          return (
            <div key={key} className="flex items-center gap-2">
              <input type="color" aria-label={label} value={value || (key === 'timer_work' ? profileColor : DEFAULT_COLOURS[key])}
                onChange={(e) => void updateSettings({ [key]: e.target.value.toUpperCase() })}
                className="size-8 shrink-0 cursor-pointer rounded-lg border bg-transparent p-0.5" />
              <span className="min-w-0 flex-1 text-sm">{label}<span className="block text-xs text-muted-foreground">{value ? value : hint}</span></span>
              {value && value !== DEFAULT_COLOURS[key] && <Button variant="ghost" size="sm" aria-label={`Colore predefinito: ${label}`} onClick={() => void updateSettings({ [key]: DEFAULT_COLOURS[key] })}>Predefinito</Button>}
            </div>
          );
        })}
      </section>
    </>
  );
}

/** The user's own countdowns: they appear in the knob list of the pad's Timer page, in order of length. */
function CustomTimers({ settings }: { settings: Settings }) {
  const [minutes, setMinutes] = useState('4');
  const [seconds, setSeconds] = useState('0');
  const list = settings.timer_presets;
  const total = timerSeconds(Number(minutes), Number(seconds));
  const exists = total !== null && list.includes(total);
  const save = (next: number[]) => void updateSettings({ timer_presets: next });
  return (
    <section aria-label="Timer personalizzati" className="flex flex-col gap-2 rounded-xl border bg-card px-4 py-3">
      <div>
        <h3 className="text-sm font-medium">Timer personalizzati</h3>
        <p className="text-xs text-muted-foreground">
          Durate tue (fino a {MAX_CUSTOM_TIMERS}) che si aggiungono alla lista della manopola nella pagina Timer del pad, in ordine di durata, accanto a Pomodoro e ai tempi di serie (da 1 a 90 minuti).
        </p>
      </div>
      {list.length > 0 && (
        <ul className="flex flex-wrap gap-1.5">
          {list.map((value) => (
            <li key={value} className="flex items-center gap-1 rounded-lg border bg-background py-1 pl-2.5 pr-1 text-sm tabular">
              {clockText(value)}
              <Button variant="ghost" size="icon-sm" aria-label={`Elimina il timer ${clockText(value)}`} onClick={() => save(list.filter((x) => x !== value))}><X /></Button>
            </li>
          ))}
        </ul>
      )}
      {list.length < MAX_CUSTOM_TIMERS && (
        <div className="flex flex-wrap items-center gap-2">
          <Input type="number" min={0} max={720} value={minutes} aria-label="Minuti del timer" className="w-20 tabular" onChange={(e) => setMinutes(e.target.value)} />
          <span className="text-sm text-muted-foreground">min</span>
          <Input type="number" min={0} max={59} value={seconds} aria-label="Secondi del timer" className="w-20 tabular" onChange={(e) => setSeconds(e.target.value)} />
          <span className="text-sm text-muted-foreground">s</span>
          <Button variant="outline" size="sm" disabled={total === null || exists} onClick={() => total !== null && save([...list, total])}><Plus />Aggiungi</Button>
          {total === null && <span className="text-xs text-destructive">Da 5 secondi a 12 ore.</span>}
          {exists && <span className="text-xs text-muted-foreground">C’è già.</span>}
        </div>
      )}
    </section>
  );
}
