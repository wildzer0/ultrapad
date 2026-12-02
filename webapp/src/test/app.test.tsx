// @vitest-environment jsdom
/**
 * UI smoke test: connect the demo pad, edit a key, save, create a profile.
 * It exercises the real store and the real protocol client against MockPad (no hardware).
 */
import { cleanup, render, screen, waitFor, within } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import { afterEach, beforeAll, describe, expect, it } from 'vitest';

import './setup';
import { App } from '@/App';
import { disconnect, getState, setDialog } from '@/store';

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
    expect(screen.getByRole('combobox', { name: /icona del profilo/i })).toBeTruthy();
    expect(screen.getByLabelText(/colore del profilo/i)).toBeTruthy();
  });

  it('creates a new empty profile as an unsaved draft', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /nuovo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /profilo vuoto/i }));
    await screen.findByText('Nuovo profilo non ancora sul pad');
    expect(getState().draftOnPad).toBe(false);
  });
});
