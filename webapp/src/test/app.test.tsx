// @vitest-environment jsdom
/**
 * UI smoke test: connect the demo pad, edit a key, save, create a profile.
 * It exercises the real store and the real protocol client against MockPad (no hardware).
 */
import { cleanup, fireEvent, render, screen, waitFor, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, beforeAll, describe, expect, it, vi } from 'vitest';

import './setup';

// NumberFlow animates through a custom element that jsdom does not implement: a plain number is enough here.
vi.mock('@number-flow/react', () => ({ default: ({ value }: { value: number }) => <span>{value}</span> }));

import { App } from '@/App';
import { buildBundle } from '@/model/exchange';
import { hasAction, newProfile, normalizeProfile } from '@/model/profile';
import { disconnect, getState, importFile, openExternal, setDialog } from '@/store';

beforeAll(() => {
  window.matchMedia = ((q: string) => ({
    matches: true, media: q, onchange: null, addEventListener() {}, removeEventListener() {},
    addListener() {}, removeListener() {}, dispatchEvent: () => false,
  })) as unknown as typeof window.matchMedia;
});
afterEach(async () => {
  cleanup();
  await disconnect(); // the store is a module singleton: start every test disconnected
});

async function openDemo() {
  const user = userEvent.setup();
  render(<App />);
  await user.click(screen.getByRole('button', { name: /prova senza il pad/i }));
  await screen.findByLabelText('Nome del profilo');
  return user;
}

describe('web app', () => {
  it('shows the welcome screen first', () => {
    render(<App />);
    expect(screen.getByRole('heading', { name: /configura il tuo ultrapad/i })).toBeTruthy();
  });

  it('opens the firmware update dialog from the welcome screen, without a pad', async () => {
    const user = userEvent.setup();
    render(<App />);
    await user.click(screen.getByRole('button', { name: /modalità aggiornamento/i }));
    expect(await screen.findByText(/Aggiorna il pad senza premere BOOTSEL/i)).toBeTruthy();
    expect(screen.getByRole('button', { name: /riavvia per aggiornare/i }).hasAttribute('disabled')).toBe(true);
    setDialog(null);
  });

  it('connects the demo and lists the default profiles', async () => {
    await openDemo();
    const nav = screen.getByRole('complementary', { name: 'Profili' });
    expect(within(nav).getAllByRole('listitem').length).toBeGreaterThanOrEqual(5);
    expect(getState().link).toBe('on');
    expect(screen.getByRole('img', { name: /anteprima del display/i })).toBeTruthy();
  });

  it('edits a key name, shows the save bar and saves', async () => {
    const user = await openDemo();
    const input = screen.getByLabelText(/nome \(max 10/i) as HTMLInputElement;
    await user.clear(input);
    await user.type(input, 'Prova');
    await screen.findByText('Modifiche non salvate');
    await user.click(screen.getByRole('button', { name: /salva sul pad/i }));
    await waitFor(() => expect(screen.queryByText('Modifiche non salvate')).toBeNull());
    expect(getState().draft?.keys[0].label).toBe('Prova');
  });

  it('configures the knob rotation and click', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: 'Manopola' }));
    const tabs = screen.getAllByRole('tab').map((t) => t.textContent);
    expect(tabs.join(' ')).toMatch(/Orario/);
    expect(tabs.join(' ')).toMatch(/Antiorario/);
    expect(tabs.join(' ')).toMatch(/Click/);
  });

  it('changes the gesture timings and the knob direction from the settings', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /demo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /impostazioni/i }));
    expect(getState().settings?.enc_invert).toBe(true);
    await user.click(await screen.findByRole('switch', { name: /inverti il verso/i }));
    await waitFor(() => expect(getState().settings?.enc_invert).toBe(false));
    expect(getState().settings?.long_press_ms).toBe(600);
    setDialog(null);
  });

  it('turns on the release trigger from the settings', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /demo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /impostazioni/i }));
    expect(getState().settings?.release_trigger).toBe(false);
    expect(getState().settings?.home_timeout_s).toBe(30);
    await user.click(await screen.findByRole('switch', { name: /esegui al rilascio/i }));
    await waitFor(() => expect(getState().settings?.release_trigger).toBe(true));
    setDialog(null);
  });

  it('lets the user pick an icon and a colour for the profile', async () => {
    await openDemo();
    expect(screen.getByRole('button', { name: /icona del profilo/i })).toBeTruthy();
    expect(screen.getByLabelText(/colore del profilo/i)).toBeTruthy();
  });

  it('creates a new empty profile as an unsaved draft', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /nuovo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /profilo vuoto/i }));
    await screen.findByText('Nuovo profilo non ancora sul pad');
    expect(getState().draftOnPad).toBe(false);
  });

  it('previews a bundle before importing it and keeps both on a name clash', async () => {
    const user = await openDemo();
    const before = getState().metas.length;
    const existing = getState().metas[0].id;
    const bundle = buildBundle([newProfile('from-file', 'Da file'), newProfile(existing, 'Doppione')]);
    const file = { text: async () => JSON.stringify(bundle) } as File;
    await importFile(file);
    await screen.findByRole('heading', { name: /importa profili/i });
    expect(screen.getByText('Da file')).toBeTruthy();
    expect(screen.getByText('già presente')).toBeTruthy();
    await user.click(screen.getByRole('button', { name: /importa 2 profili/i }));
    await waitFor(() => expect(getState().metas.length).toBe(before + 2));
    expect(getState().metas.some((m) => m.id === `${existing}-2`)).toBe(true);
    expect(getState().dialog).toBeNull();
  });

  it('opens a lone profile file straight in the editor', async () => {
    await openDemo();
    await importFile({ text: async () => JSON.stringify(newProfile('solo', 'Solo')) } as File);
    await screen.findByText('Nuovo profilo non ancora sul pad');
    expect(getState().draft?.id).toBe('solo');
    expect(getState().draftOnPad).toBe(false);
  });

  it('lists the profiles to export', async () => {
    await openDemo();
    setDialog('export');
    await screen.findByRole('heading', { name: /esporta profili/i });
    expect(screen.getByRole('button', { name: /copia link/i })).toBeTruthy();
    expect(screen.getByRole('button', { name: /scarica file/i })).toBeTruthy();
    setDialog(null);
  });

  it('offers the timer action in the key editor', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('radio', { name: /^timer/i }));
    await screen.findByRole('combobox', { name: /operazione sul timer/i });
    expect(getState().draft?.keys[0].tap).toEqual({ type: 'timer', op: 'toggle' });
    expect(screen.getByRole('combobox', { name: /che timer avviare/i })).toBeTruthy();
  });

  it('offers double and triple tap slots on a key', async () => {
    const user = await openDemo();
    // They are advanced: hidden until asked for.
    expect(screen.getAllByRole('tab').map((t) => t.textContent).join(' ')).not.toMatch(/Doppio/);
    await user.click(screen.getByRole('button', { name: /doppio e triplo tocco, con manopola/i }));
    const tabs = screen.getAllByRole('tab').map((t) => t.textContent);
    expect(tabs.join(' ')).toMatch(/Doppio/);
    expect(tabs.join(' ')).toMatch(/Triplo/);
    await user.click(screen.getByRole('tab', { name: /doppio/i }));
    await user.click(screen.getByRole('radio', { name: /^testo/i }));
    expect(getState().draft?.keys[0].tap2?.type).toBe('text');
  });

  it('offers one-click picks on an empty slot', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('tab', { name: /lunga/i }));
    await user.click(screen.getByRole('button', { name: /^copia$/i }));
    expect(getState().draft?.keys[0].hold).toEqual({ type: 'keys', keys: 'PRIMARY+C' });
    expect(screen.queryByRole('button', { name: /^copia$/i })).toBeNull(); // the slot is set: the picks go away
  });

  it('lets a non-tap action have its own name, kept only while the action exists', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('tab', { name: /lunga/i }));
    expect(screen.queryByLabelText(/nome di questa azione/i)).toBeNull(); // nothing to name yet
    await user.click(screen.getByRole('button', { name: /^copia$/i }));
    await user.type(screen.getByLabelText(/nome di questa azione/i), 'Duplica');
    expect(getState().draft?.keys[0].hold_label).toBe('Duplica');
  });

  it('opening a profile whose id is already on the pad updates it instead of making a copy', async () => {
    await openDemo();
    const idsBefore = getState().metas.map((m) => m.id);
    const mine = getState().metas[0];
    const existing = { ...newProfile(idsBefore[0], 'Aggiornato'), icon: 'star', color: '#123456' };
    openExternal(existing);
    expect(getState().draft?.id).toBe(idsBefore[0]); // same id: saving replaces it
    expect(getState().draftOnPad).toBe(true);
    // the look you gave the profile on the pad survives the update
    expect(getState().draft?.name).toBe(mine.name);
    expect(getState().draft?.icon).toBe(mine.icon);
    expect(getState().draft?.color).toBe(mine.color);
    const fresh = newProfile('mai-visto', 'Nuovo');
    openExternal(fresh);
    expect(getState().draft?.id).toBe('mai-visto');
    expect(getState().draftOnPad).toBe(false);
  });

  it('an action can be cleared, and an emptied shortcut counts as no action (no ghost badge, saving works)', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /doppio e triplo tocco, con manopola/i }));
    await user.click(screen.getByRole('tab', { name: /doppio/i }));
    await user.click(screen.getByRole('button', { name: /^copia$/i }));
    expect(getState().draft?.keys[0].tap2).toEqual({ type: 'keys', keys: 'PRIMARY+C' });
    // emptying the shortcut text must not leave an action that blocks saving
    await user.clear(screen.getByLabelText(/oppure scrivila/i));
    expect(hasAction(getState().draft?.keys[0].tap2)).toBe(false);
    expect(normalizeProfile(getState().draft!).keys[0].tap2).toBeUndefined();
    // and the explicit way: a delete button
    await user.type(screen.getByLabelText(/oppure scrivila/i), 'A');
    await user.click(screen.getByRole('button', { name: /cancella questa azione/i }));
    expect(getState().draft?.keys[0].tap2).toEqual({ type: 'none' });
    expect(screen.queryByText('×2')).toBeNull(); // no ghost badge on the key
    // and it can be assigned again
    await user.click(screen.getByRole('button', { name: /^incolla$/i }));
    expect(getState().draft?.keys[0].tap2).toEqual({ type: 'keys', keys: 'PRIMARY+V' });
  });

  it('swaps the configuration of two keys from the editor menu, and the combos follow', async () => {
    const user = await openDemo();
    const before = getState().draft!;
    const first = before.keys[0], fifth = before.keys[4];
    await user.click(screen.getByRole('button', { name: /aggiungi/i })); // a combo K1+K2 (opens it)
    await user.click(screen.getByRole('button', { name: /torna al tasto 1/i }));
    expect(getState().draft?.combos?.[0].keys).toEqual([1, 2]);
    await user.click(screen.getByRole('button', { name: /scambia con/i }));
    await user.click(await screen.findByRole('menuitem', { name: /^K5/ }));
    const after = getState().draft!;
    expect(after.keys[4]).toEqual(first); // K5 now has what K1 had
    expect(after.keys[0]).toEqual(fifth);
    expect(after.combos?.[0].keys).toEqual([2, 5]); // the combo K1+K2 followed its key
    expect(getState().selection).toEqual({ kind: 'key', index: 4 }); // the selection follows the content
  });

  it('adds a combo of two keys, opens it and removes it', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /aggiungi/i }));
    await screen.findByRole('heading', { name: /combinazione k1 \+ k2/i });
    expect(getState().draft?.combos).toEqual([{ keys: [1, 2], action: { type: 'none' } }]);
    await user.click(screen.getByRole('radio', { name: /^testo/i }));
    expect(getState().draft?.combos?.[0].action.type).toBe('text');
    await user.click(screen.getByRole('button', { name: /elimina/i }));
    await waitFor(() => expect(getState().draft?.combos ?? []).toHaveLength(0));
  });

  it('sets how a sequence repeats and offers the macro recorder', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('radio', { name: /^sequenza/i }));
    expect(screen.getByRole('button', { name: /registra una macro/i })).toBeTruthy();
    expect(screen.getByRole('combobox', { name: /ripetizione/i })).toBeTruthy();
    expect(getState().draft?.keys[0].tap).toEqual({ type: 'seq', steps: [{ type: 'keys', keys: '' }] });
  });

  it('opens the icon picker, lists built-in and own icons, and sets the profile icon', async () => {
    const user = await openDemo();
    // an icon already on the pad
    const { saveIcon } = await import('@/store');
    expect(await saveIcon({ id: 'logo', format: 'mask', w: 8, h: 8, data: new Uint8Array(64).fill(255) })).toBe(true);
    await user.click(screen.getByRole('button', { name: /icona del profilo/i }));
    const builtIn = await screen.findByRole('region', { name: /icone del pad/i });
    expect(within(builtIn).getByRole('button', { name: 'star' })).toBeTruthy();
    const own = screen.getByRole('region', { name: /le tue icone/i });
    expect(within(own).getByRole('button', { name: 'logo' })).toBeTruthy();
    await user.click(within(own).getByRole('button', { name: 'logo' }));
    expect(getState().draft?.icon).toBe('custom:logo');
    expect(getState().icons.map((i) => i.id)).toEqual(['logo']);
  });

  it('opens the icon creator from the picker', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /icona del profilo/i }));
    await user.click(await screen.findByRole('button', { name: /nuova icona/i }));
    await screen.findByRole('heading', { name: /nuova icona/i });
    expect(screen.getByRole('tab', { name: /immagine o svg/i })).toBeTruthy();
    expect(screen.getByRole('tab', { name: /emoji o testo/i })).toBeTruthy();
    expect(screen.getByRole('button', { name: /salva sul pad/i }).hasAttribute('disabled')).toBe(true); // nothing to save yet
  });

  it('gives a key its own icon and colour', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /icona del tasto/i }));
    const builtIn = await screen.findByRole('region', { name: /icone del pad/i });
    await user.click(within(builtIn).getByRole('button', { name: 'star' }));
    expect(getState().draft?.keys[0].icon).toBe('star');
    fireEvent.change(screen.getByLabelText(/colore del tasto/i), { target: { value: '#ff8800' } });
    expect(getState().draft?.keys[0].color).toBe('#FF8800');
    await user.click(screen.getByRole('button', { name: /colore predefinito/i }));
    expect(getState().draft?.keys[0].color).toBeUndefined();
  });

  it('configures the screensaver and the timer colours from the settings', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /demo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /impostazioni/i }));
    const saver = await screen.findByRole('region', { name: /screensaver/i });
    expect(getState().settings?.standby).toBe('logo');
    expect(within(saver).getByRole('img', { name: /anteprima dello screensaver/i })).toBeTruthy();
    // text: edited locally, sent when the field loses focus; characters the pad cannot show are dropped
    const text = within(saver).getByLabelText('Testo dello screensaver');
    await user.clear(text);
    await user.type(text, 'Ciao "mondo" è');
    await user.tab();
    await waitFor(() => expect(getState().settings?.standby_text).toBe('Ciao mondo '));
    fireEvent.change(within(saver).getByLabelText('Colore dello screensaver'), { target: { value: '#00ff80' } });
    await waitFor(() => expect(getState().settings?.standby_color).toBe('#00FF80'));

    const timer = screen.getByRole('region', { name: /colori del timer/i });
    expect(getState().settings?.timer_work).toBe('');
    fireEvent.change(within(timer).getByLabelText(/lavoro e conto/i), { target: { value: '#ff5f8f' } });
    await waitFor(() => expect(getState().settings?.timer_work).toBe('#FF5F8F'));
    await user.click(within(timer).getByRole('button', { name: /colore predefinito: lavoro/i }));
    await waitFor(() => expect(getState().settings?.timer_work).toBe(''));
    setDialog(null);
  });

  it('lets tall dialogs scroll instead of being cut off by the screen', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /demo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /impostazioni/i }));
    const dialog = await screen.findByRole('dialog', { name: /impostazioni/i });
    expect(dialog.className).toMatch(/max-h-\[calc\(100dvh-2rem\)\]/);
    expect(dialog.className).toMatch(/overflow-y-auto/);
    setDialog(null);
  });

  it('shows the manual and the cheatsheet from the page address, with search', async () => {
    const user = userEvent.setup();
    window.location.hash = '#manual';
    render(<App />);
    expect(await screen.findByRole('heading', { level: 1, name: /ultrapad user manual/i })).toBeTruthy();
    const contents = screen.getByRole('navigation', { name: /^contents$/i });
    expect(within(contents).getByRole('link', { name: 'Timer and Pomodoro' })).toBeTruthy();
    // search narrows the sections and the contents
    await user.type(screen.getByRole('searchbox', { name: /search the manual/i }), 'pomodoro');
    expect(screen.getByRole('status').textContent).toMatch(/sections? match/);
    expect(screen.queryByRole('region', { name: 'Firmware update' })).toBeNull();
    expect(screen.getByRole('region', { name: 'Timer and Pomodoro' })).toBeTruthy();
    await user.clear(screen.getByRole('searchbox', { name: /search the manual/i }));
    await user.type(screen.getByRole('searchbox', { name: /search the manual/i }), 'zzzz');
    expect(screen.getByRole('status').textContent).toMatch(/no section contains/i);
    // a link to a section clears the search
    window.location.hash = '#manual/troubleshooting';
    window.dispatchEvent(new HashChangeEvent('hashchange'));
    await waitFor(() => expect(screen.getByRole('region', { name: 'Troubleshooting' })).toBeTruthy());
    // the cheatsheet
    window.location.hash = '#manual/cheatsheet';
    window.dispatchEvent(new HashChangeEvent('hashchange'));
    expect(await screen.findByRole('heading', { level: 1, name: /cheatsheet/i })).toBeTruthy();
    expect(screen.getByRole('region', { name: 'Knob' })).toBeTruthy();
    expect(screen.getByRole('button', { name: /print/i })).toBeTruthy();
    // back to the app
    window.location.hash = '';
    window.dispatchEvent(new HashChangeEvent('hashchange'));
    expect(await screen.findByRole('heading', { name: /configura il tuo ultrapad/i })).toBeTruthy();
  });

  it('adds and removes the user\'s own timers from the settings', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /demo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /impostazioni/i }));
    const region = await screen.findByRole('region', { name: /timer personalizzati/i });
    expect(getState().settings?.timer_presets).toEqual([]);
    await user.click(within(region).getByRole('button', { name: /aggiungi/i })); // 4 min 0 s by default
    await waitFor(() => expect(getState().settings?.timer_presets).toEqual([240]));
    expect(within(region).getByText('4:00')).toBeTruthy();
    const seconds = within(region).getByLabelText('Secondi del timer');
    await user.clear(seconds);
    await user.type(seconds, '30');
    await user.click(within(region).getByRole('button', { name: /aggiungi/i }));
    await waitFor(() => expect(getState().settings?.timer_presets).toEqual([240, 270]));
    await user.click(within(region).getByRole('button', { name: /elimina il timer 4:00/i }));
    await waitFor(() => expect(getState().settings?.timer_presets).toEqual([270]));
    setDialog(null);
  });
});
