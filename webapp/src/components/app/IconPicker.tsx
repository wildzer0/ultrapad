/** Pick an icon: the built-in ones, the ones stored on the pad, or make a new one from an image, an SVG, an emoji or a text. */
import { ImagePlus, Trash2, Type as TypeIcon, Upload } from 'lucide-react';
import { useEffect, useMemo, useRef, useState } from 'react';

import { ProfileIcon } from '@/components/app/ProfileIcon';
import { Button } from '@/components/ui/button';
import { Dialog, DialogContent, DialogDescription, DialogHeader, DialogTitle } from '@/components/ui/dialog';
import { Input } from '@/components/ui/input';
import { Label } from '@/components/ui/label';
import { Select, SelectContent, SelectItem, SelectTrigger, SelectValue } from '@/components/ui/select';
import { Tabs, TabsList, TabsTrigger } from '@/components/ui/tabs';
import {
  DEFAULT_RENDER, encodeIcon, iconDataUrl, loadImageFile, renderPixels, type IconSource, type RenderOptions,
} from '@/lib/iconRender';
import { cn } from '@/lib/utils';
import { customIconRef, iconDataSize, isValidIconId, makeIconId, MAX_ICONS, type MaskFrom } from '@/model/padIcons';
import { ICONS } from '@/model/profile';
import { deleteIcon, saveIcon, toast, useStore } from '@/store';

interface Props {
  open: boolean;
  onOpenChange: (open: boolean) => void;
  /** The current reference: a built-in name or custom:<id>. */
  value?: string;
  /** Colour used to draw the previews of mask icons. */
  color: string;
  /** Called with the chosen reference, or undefined for "no icon". */
  onSelect: (ref: string | undefined) => void;
  /** Offer "no icon" (keys can go without; profiles cannot). */
  allowNone?: boolean;
  title?: string;
}

export function IconPicker({ open, onOpenChange, value, color, onSelect, allowNone, title = 'Scegli un’icona' }: Props) {
  const s = useStore();
  const [creating, setCreating] = useState(false);
  useEffect(() => {
    if (!open) setCreating(false);
  }, [open]);
  const choose = (ref: string | undefined) => {
    onSelect(ref);
    onOpenChange(false);
  };
  const connected = s.link === 'on';

  return (
    <Dialog open={open} onOpenChange={onOpenChange}>
      <DialogContent className="max-h-[90vh] overflow-y-auto sm:max-w-xl">
        <DialogHeader>
          <DialogTitle>{creating ? 'Nuova icona' : title}</DialogTitle>
          <DialogDescription>
            {creating ? 'Da un’immagine, un SVG, un’emoji o un testo: viene convertita in 48 × 48 pixel e salvata sul pad.' : 'Quelle del pad, le tue, oppure creane una nuova.'}
          </DialogDescription>
        </DialogHeader>
        {creating ? (
          <IconCreator color={color} onDone={(ref) => (ref ? choose(ref) : setCreating(false))} />
        ) : (
          <div className="flex flex-col gap-4">
            {allowNone && (
              <Button variant={value === undefined ? 'default' : 'outline'} size="sm" className="self-start" onClick={() => choose(undefined)}>Nessuna icona</Button>
            )}
            <section aria-label="Icone del pad" className="flex flex-col gap-2">
              <h3 className="text-xs font-medium text-muted-foreground">Icone del pad</h3>
              <div className="grid grid-cols-5 gap-1.5 sm:grid-cols-7">
                {ICONS.map((name) => (
                  <button
                    key={name} type="button" aria-label={name} aria-pressed={value === name} title={name} onClick={() => choose(name)}
                    className={cn('press flex aspect-square items-center justify-center rounded-lg border text-2xl outline-none focus-visible:ring-[3px] focus-visible:ring-ring',
                      value === name ? 'border-primary/60 bg-primary/10 text-primary' : 'bg-card hover:bg-accent')}
                  >
                    <ProfileIcon name={name} />
                  </button>
                ))}
              </div>
            </section>
            <section aria-label="Le tue icone" className="flex flex-col gap-2">
              <h3 className="text-xs font-medium text-muted-foreground">Le tue icone ({s.icons.length}/{MAX_ICONS})</h3>
              {!connected && <p className="text-xs text-muted-foreground">Collega il pad per vedere e creare le tue icone.</p>}
              <div className="grid grid-cols-5 gap-1.5 sm:grid-cols-7">
                {s.icons.map((icon) => {
                  const ref = customIconRef(icon.id);
                  return (
                    <div key={icon.id} className="group relative">
                      <button
                        type="button" aria-label={icon.id} aria-pressed={value === ref} title={icon.id} onClick={() => choose(ref)}
                        className={cn('press flex aspect-square w-full items-center justify-center rounded-lg border text-2xl outline-none focus-visible:ring-[3px] focus-visible:ring-ring',
                          value === ref ? 'border-primary/60 bg-primary/10 text-primary' : 'bg-card hover:bg-accent')}
                      >
                        <ProfileIcon name={ref} />
                      </button>
                      <button
                        type="button" aria-label={`Elimina l’icona ${icon.id}`} onClick={() => void deleteIcon(icon.id)}
                        className="absolute -right-1 -top-1 hidden size-5 items-center justify-center rounded-full border bg-background text-destructive shadow group-hover:flex focus-visible:flex"
                      >
                        <Trash2 className="size-3" />
                      </button>
                    </div>
                  );
                })}
                <button
                  type="button" disabled={!connected || s.icons.length >= MAX_ICONS} onClick={() => setCreating(true)} aria-label="Nuova icona"
                  className="press flex aspect-square flex-col items-center justify-center gap-0.5 rounded-lg border border-dashed text-[10px] text-muted-foreground outline-none hover:bg-accent focus-visible:ring-[3px] focus-visible:ring-ring disabled:opacity-40"
                >
                  <ImagePlus className="size-5" />Nuova
                </button>
              </div>
            </section>
          </div>
        )}
      </DialogContent>
    </Dialog>
  );
}

const FONTS: Record<string, string> = {
  emoji: '"Apple Color Emoji","Segoe UI Emoji","Noto Color Emoji",sans-serif',
  sans: 'system-ui, sans-serif',
  serif: 'Georgia, serif',
  mono: 'ui-monospace, Menlo, monospace',
};

/** Source + framing + format, with a live preview; "Salva sul pad" encodes and uploads. */
function IconCreator({ color, onDone }: { color: string; onDone: (ref?: string) => void }) {
  const s = useStore();
  const file = useRef<HTMLInputElement>(null);
  const [tab, setTab] = useState<'image' | 'text'>('image');
  const [image, setImage] = useState<IconSource | null>(null);
  const [text, setText] = useState('★');
  const [font, setFont] = useState('emoji');
  const [bold, setBold] = useState(false);
  const [options, setOptions] = useState<RenderOptions>(DEFAULT_RENDER);
  const [name, setName] = useState('');
  const [saving, setSaving] = useState(false);

  const source: IconSource | null = useMemo(() => {
    if (tab === 'image') return image;
    return text.trim() ? { kind: 'text', text: text.trim(), font: FONTS[font], color: '#ffffff', bold } : null;
  }, [tab, image, text, font, bold]);
  // Text in "colors" mode keeps its own colour; in "mask" mode only its shape counts. Emoji want colours.
  const effective: RenderOptions = options;

  const preview = useMemo(() => {
    if (!source) return null;
    try {
      const pixels = renderPixels(source, effective);
      return encodeIcon('preview', pixels, effective);
    } catch {
      return null;
    }
  }, [source, effective]);
  const previewUrl = preview ? iconDataUrl(preview, color) : '';

  const id = name || makeIconId(tab === 'image' ? image?.kind === 'image' ? image.name : 'icon' : text, s.icons.map((i) => i.id));
  const exists = s.icons.some((i) => i.id === id);
  const idOk = isValidIconId(id);
  const full = !exists && s.icons.length >= MAX_ICONS;
  const set = <K extends keyof RenderOptions>(key: K, value: RenderOptions[K]) => setOptions((o) => ({ ...o, [key]: value }));

  const onFile = async (f: File) => {
    try {
      const loaded = await loadImageFile(f);
      setImage(loaded);
      setName('');
      // A picture usually wants its colours; a black-on-white logo a mask. Start with colours for photos.
      set('format', /\.svg$/i.test(f.name) ? 'mask' : 'color');
      set('maskFrom', 'alpha');
    } catch (e) {
      toast('error', e instanceof Error ? e.message : String(e));
    }
  };

  const save = async () => {
    if (!source || !preview) return;
    const icon = { ...preview, id };
    if (icon.data.length !== iconDataSize(icon.format, icon.w, icon.h)) return;
    setSaving(true);
    const ok = await saveIcon(icon);
    setSaving(false);
    if (ok) {
      toast('ok', `Icona “${id}” salvata sul pad`);
      onDone(customIconRef(id));
    }
  };

  return (
    <div className="flex flex-col gap-4">
      <Tabs value={tab} onValueChange={(v) => { setTab(v as 'image' | 'text'); if (v === 'text') set('format', font === 'emoji' ? 'color' : 'mask'); }}>
        <TabsList aria-label="Sorgente">
          <TabsTrigger value="image"><Upload className="size-3.5" />Immagine o SVG</TabsTrigger>
          <TabsTrigger value="text"><TypeIcon className="size-3.5" />Emoji o testo</TabsTrigger>
        </TabsList>
      </Tabs>

      <div className="flex flex-col gap-4 sm:flex-row">
        <div className="flex shrink-0 flex-col items-center gap-2">
          <div className="flex size-40 items-center justify-center rounded-full border-[6px] bg-black" style={{ borderColor: color }} role="img" aria-label="Anteprima sul display">
            {previewUrl ? <img alt="" src={previewUrl} className="size-24" style={{ imageRendering: 'pixelated' }} /> : <span className="px-6 text-center text-xs text-muted-foreground">{source ? 'Anteprima non disponibile' : 'Scegli una sorgente'}</span>}
          </div>
          <p className="text-[11px] text-muted-foreground">48 × 48 px, come sul pad</p>
        </div>

        <div className="flex min-w-0 flex-1 flex-col gap-3">
          {tab === 'image' ? (
            <div className="flex flex-col gap-1.5">
              <Button variant="outline" size="sm" className="self-start" onClick={() => file.current?.click()}><Upload />{image ? 'Cambia file…' : 'Scegli un file…'}</Button>
              <input ref={file} type="file" hidden accept="image/png,image/jpeg,image/webp,image/svg+xml,image/gif,.svg"
                onChange={(e) => { const f = e.target.files?.[0]; if (f) void onFile(f); e.target.value = ''; }} />
              <p className="text-xs text-muted-foreground">PNG, JPEG, WebP o SVG. Il file non lascia il tuo computer.</p>
            </div>
          ) : (
            <div className="flex flex-col gap-2">
              <Label htmlFor="icon-text">Emoji o testo (poche lettere)</Label>
              <Input id="icon-text" value={text} maxLength={12} onChange={(e) => { setText(e.target.value); setName(''); }} />
              <div className="flex items-center gap-2">
                <Select value={font} onValueChange={(v) => { setFont(v); set('format', v === 'emoji' ? 'color' : 'mask'); }}>
                  <SelectTrigger aria-label="Carattere" className="w-40"><SelectValue /></SelectTrigger>
                  <SelectContent>
                    <SelectItem value="emoji">Emoji</SelectItem>
                    <SelectItem value="sans">Sans</SelectItem>
                    <SelectItem value="serif">Serif</SelectItem>
                    <SelectItem value="mono">Monospazio</SelectItem>
                  </SelectContent>
                </Select>
                <label className="flex items-center gap-1.5 text-sm"><input type="checkbox" className="accent-primary" checked={bold} onChange={(e) => setBold(e.target.checked)} />Grassetto</label>
              </div>
            </div>
          )}

          <div className="flex flex-col gap-1.5">
            <Label>Come si disegna sul pad</Label>
            <div role="radiogroup" aria-label="Formato" className="grid grid-cols-2 gap-1.5">
              {([['mask', 'A tinta', 'Una sola forma, nel colore del tasto'], ['color', 'A colori', 'I colori originali']] as const).map(([value, label, hint]) => (
                <button
                  key={value} type="button" role="radio" aria-checked={options.format === value} title={hint} onClick={() => set('format', value)}
                  className={cn('press rounded-lg border px-2 py-1.5 text-left text-xs outline-none focus-visible:ring-[3px] focus-visible:ring-ring',
                    options.format === value ? 'border-primary/50 bg-primary/10 font-medium text-primary' : 'bg-card hover:bg-accent')}
                >
                  <span className="block font-medium">{label}</span><span className="block text-muted-foreground">{hint}</span>
                </button>
              ))}
            </div>
            {options.format === 'mask' && tab === 'image' && (
              <Select value={options.maskFrom} onValueChange={(v) => set('maskFrom', v as MaskFrom)}>
                <SelectTrigger aria-label="Forma da" className="w-full"><SelectValue /></SelectTrigger>
                <SelectContent>
                  <SelectItem value="alpha">Forma dalla trasparenza (PNG, SVG)</SelectItem>
                  <SelectItem value="light">Forma dalle parti chiare (su fondo scuro)</SelectItem>
                  <SelectItem value="dark">Forma dalle parti scure (su fondo chiaro)</SelectItem>
                </SelectContent>
              </Select>
            )}
          </div>

          <div className="grid grid-cols-[4.5rem_1fr] items-center gap-x-3 gap-y-1 text-xs">
            <Label htmlFor="zoom">Zoom</Label>
            <input id="zoom" type="range" min={0.5} max={3} step={0.05} value={options.zoom} onChange={(e) => set('zoom', Number(e.target.value))} className="accent-primary" />
            <Label htmlFor="off-x">Sposta ↔</Label>
            <input id="off-x" type="range" min={-0.5} max={0.5} step={0.01} value={options.offsetX} onChange={(e) => set('offsetX', Number(e.target.value))} className="accent-primary" />
            <Label htmlFor="off-y">Sposta ↕</Label>
            <input id="off-y" type="range" min={-0.5} max={0.5} step={0.01} value={options.offsetY} onChange={(e) => set('offsetY', Number(e.target.value))} className="accent-primary" />
          </div>
        </div>
      </div>

      <div className="flex flex-wrap items-end gap-2">
        <div className="flex flex-col gap-1">
          <Label htmlFor="icon-name">Nome (max 12: a-z, 0-9, - e _)</Label>
          <Input id="icon-name" value={name || id} className="w-48 font-mono text-[13px]" aria-invalid={!idOk} maxLength={12}
            onChange={(e) => setName(e.target.value.toLowerCase())} />
        </div>
        <Button disabled={!source || !preview || !idOk || full || saving} onClick={() => void save()}>Salva sul pad</Button>
        <Button variant="ghost" onClick={() => onDone(undefined)}>Indietro</Button>
        {exists && <span className="text-xs text-muted-foreground">Sostituisce l’icona “{id}”.</span>}
        {full && <span className="text-xs text-destructive">Il pad ha già {MAX_ICONS} icone: eliminane una.</span>}
      </div>
    </div>
  );
}
