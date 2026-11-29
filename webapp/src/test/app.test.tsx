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
import { disconnect, getState } from '@/store';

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

/** Text the user can read (libraries inject <style> tags into the page: not part of it). */
function visibleText(): string {
  const clone = document.body.cloneNode(true) as HTMLElement;
  clone.querySelectorAll('style,script').forEach((n) => n.remove());
  return (clone.textContent ?? '').toLowerCase();
}

async function openDemo() {
  const user = userEvent.setup();
  render(<App />);
  await user.click(screen.getByRole('button', { name: /prova senza il pad/i }));
  await screen.findByLabelText('Nome del profilo');
  return user;
}

describe('web app', () => {
  it('shows the welcome screen first, with no LCD wording anywhere', () => {
    render(<App />);
    expect(screen.getByRole('heading', { name: /configura il tuo ultrapad/i })).toBeTruthy();
    expect(visibleText()).not.toMatch(/lcd|display|schermo/);
  });

  it('connects the demo and lists the default profiles', async () => {
    await openDemo();
    const nav = screen.getByRole('complementary', { name: 'Profili' });
    expect(within(nav).getAllByRole('listitem').length).toBeGreaterThanOrEqual(5);
    expect(getState().link).toBe('on');
    expect(visibleText()).not.toMatch(/lcd|display|schermo/);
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

  it('keeps the knob button out of the editor: only rotation is configurable', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: 'Manopola' }));
    const tabs = screen.getAllByRole('tab').map((t) => t.textContent);
    expect(tabs.join(' ')).toMatch(/Orario/);
    expect(tabs.join(' ')).toMatch(/Antiorario/);
    expect(tabs.join(' ')).not.toMatch(/click/i);
  });

  it('creates a new empty profile as an unsaved draft', async () => {
    const user = await openDemo();
    await user.click(screen.getByRole('button', { name: /nuovo/i }));
    await user.click(await screen.findByRole('menuitem', { name: /profilo vuoto/i }));
    await screen.findByText('Nuovo profilo non ancora sul pad');
    expect(getState().draftOnPad).toBe(false);
  });
});
