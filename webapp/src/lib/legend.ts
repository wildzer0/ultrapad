/** A printable legend of a profile: the 3x3 pad with each key's name and action, to cut out and slip under the keycaps. */
import { summary } from '@/lib/actionMeta';
import { DEFAULT_COLOR } from '@/model/profile';
import type { Profile } from '@/model/types';

const esc = (text: string) =>
  text.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

/** Self-contained HTML page (A4, cells of 19 mm like an MX keycap) for `profile`. */
export function legendHtml(profile: Profile): string {
  const color = esc(profile.color ?? DEFAULT_COLOR);
  const cells = profile.keys
    .map((key, index) => {
      const action = esc(summary(key.tap) || '');
      const hold = key.hold && key.hold.type !== 'none' ? `<small>lunga: ${esc(summary(key.hold))}</small>` : '';
      return `<div class="cell"><span class="n">${index + 1}</span><b>${esc(key.label || '')}</b><small>${action}</small>${hold}</div>`;
    })
    .join('');
  return `<!doctype html><html lang="it"><head><meta charset="utf-8"><title>Legenda ${esc(profile.name)}</title>
<style>
  @page { size: A4; margin: 15mm; }
  body { font-family: system-ui, sans-serif; color: #111; }
  h1 { font-size: 16pt; margin: 0 0 4mm; border-left: 4mm solid ${color}; padding-left: 3mm; }
  p { font-size: 9pt; color: #555; margin: 0 0 6mm; }
  .grid { display: grid; grid-template-columns: repeat(3, 19mm); gap: 2mm; }
  .cell { position: relative; width: 19mm; height: 19mm; border: 0.3mm dashed #888; box-sizing: border-box;
          display: flex; flex-direction: column; align-items: center; justify-content: center; text-align: center;
          overflow: hidden; padding: 1mm; border-top: 1.2mm solid ${color}; }
  .cell b { font-size: 8pt; line-height: 1.05; }
  .cell small { font-size: 5.5pt; color: #444; line-height: 1.1; }
  .n { position: absolute; top: 0.4mm; left: 1mm; font-size: 5pt; color: #999; }
</style></head><body>
<h1>${esc(profile.name)}</h1>
<p>Stampa al 100%, ritaglia lungo i tratteggi e metti ogni quadrato sotto il tasto corrispondente (K1 in alto a sinistra).</p>
<div class="grid">${cells}</div>
</body></html>`;
}

/** Open the legend in a new window and start the print dialog. */
export function printLegend(profile: Profile): void {
  const win = window.open('', '_blank');
  if (!win) return;
  win.document.write(legendHtml(profile));
  win.document.close();
  win.focus();
  win.print();
}
