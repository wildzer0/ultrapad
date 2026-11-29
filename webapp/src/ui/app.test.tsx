// @vitest-environment jsdom
// Smoke test of the whole UI in a simulated DOM, driven through the demo pad.
import { render } from 'preact';
import { afterEach, describe, expect, it } from 'vitest';

import { App } from '../App';
import { getState } from '../store';

const wait = (ms = 150) => new Promise((r) => setTimeout(r, ms));

function button(root: ParentNode, text: string): HTMLButtonElement {
  const b = [...root.querySelectorAll('button')].find((x) => x.textContent?.includes(text));
  if (!b) throw new Error(`button not found: ${text}`);
  return b as HTMLButtonElement;
}

function type(el: HTMLInputElement | HTMLTextAreaElement, value: string): void {
  el.value = value;
  el.dispatchEvent(new Event('input', { bubbles: true }));
}

describe('web app (demo pad)', () => {
  const host = document.createElement('div');
  document.body.appendChild(host);
  afterEach(() => render(null, host));

  it('connects to the demo pad and shows the profiles and the 3x3 grid', async () => {
    render(<App />, host);
    expect(host.textContent).toContain('non collegato');
    button(host, 'Prova senza pad').click();
    await wait();
    expect(host.textContent).toContain('demo');
    expect(host.querySelectorAll('.plist li').length).toBeGreaterThanOrEqual(5);
    expect(host.querySelectorAll('.key')).toHaveLength(9);
    expect(getState().draft?.keys).toHaveLength(9);
  });

  it('edits a key label and an action, then saves it to the pad', async () => {
    render(<App />, host);
    if (getState().link !== 'on') {
      button(host, 'Prova senza pad').click();
      await wait();
    }
    (host.querySelectorAll('.key')[2] as HTMLButtonElement).click();
    await wait(40);
    const label = host.querySelector('.panel input[maxlength="10"]') as HTMLInputElement;
    type(label, 'Mine');
    await wait(40);
    expect(getState().draft?.keys[2].label).toBe('Mine');
    expect(button(host, 'Salva sul pad').disabled).toBe(false);

    button(host, 'Salva sul pad').click();
    await wait(50);
    expect(getState().toasts.some((t) => t.kind === 'ok')).toBe(true);
    expect(host.textContent).toContain('Salvato');
  });

  it('creates a new profile, rejects an invalid combination and keeps Save usable', async () => {
    render(<App />, host);
    if (getState().link !== 'on') {
      button(host, 'Prova senza pad').click();
      await wait();
    }
    button(host, 'Nuovo profilo').click();
    await wait(40);
    expect(getState().draftOnPad).toBe(false);
    expect(host.textContent).toContain('nuovo, non ancora sul pad');

    // Set the first key's tap action to "keys" with a bad combination.
    const typeSelect = host.querySelector('.fields > select') as HTMLSelectElement;
    typeSelect.value = 'keys';
    typeSelect.dispatchEvent(new Event('change', { bubbles: true }));
    await wait(40);
    const combo = host.querySelector('.fields input') as HTMLInputElement;
    type(combo, 'CTRL+NOPE');
    await wait(40);
    expect(host.querySelector('.issues')?.textContent).toContain('keys[0].tap.keys');

    type(combo, 'ctrl+shift+p');
    await wait(40);
    expect(host.querySelector('.issues')).toBeNull();
    button(host, 'Salva sul pad').click();
    await wait(50);
    expect(getState().metas.some((m) => m.name === 'Nuovo profilo')).toBe(true);
  });

  it('builds a sequence with a delay and a text step', async () => {
    render(<App />, host);
    if (getState().link !== 'on') {
      button(host, 'Prova senza pad').click();
      await wait();
    }
    (host.querySelectorAll('.key')[0] as HTMLButtonElement).click();
    await wait(40);
    const typeSelect = host.querySelector('.fields > select') as HTMLSelectElement;
    typeSelect.value = 'seq';
    typeSelect.dispatchEvent(new Event('change', { bubbles: true }));
    await wait(40);
    button(host, 'Aggiungi passo').click();
    await wait(40);
    const a = getState().draft!.keys[0].tap!;
    expect(a.type).toBe('seq');
    expect(a.type === 'seq' && a.steps).toHaveLength(2);
  });

  it('switches tabs and shows device information and settings', async () => {
    render(<App />, host);
    button(host, 'Firmware').click();
    await wait(40);
    expect(host.textContent).toContain('Versione firmware');
    button(host, 'Impostazioni').click();
    await wait(40);
    expect(host.textContent).toContain('Sistema operativo del PC');
  });
});
