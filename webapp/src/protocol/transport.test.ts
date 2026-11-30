/**
 * SerialTransport against a fake WebSerial port: the bytes really travel through ReadableStream /
 * WritableStream (UTF-8, chunks cut in the middle of a line, cable unplugged), with MockPad playing
 * the firmware on the other side. Everything except the USB hardware itself.
 */
import { afterEach, beforeEach, describe, expect, it } from 'vitest';

import { PadClient } from './client';
import { MockPad } from './mockPad';
import { SerialTransport } from './transport';

/** A serial port whose far end is a MockPad. `chunkSize` cuts the replies into small pieces. */
function fakePort(pad: MockPad, chunkSize: number) {
  let toBrowser!: ReadableStreamDefaultController<Uint8Array>;
  const signals: Record<string, boolean>[] = [];
  const state = { opened: false, closed: false, baudRate: 0 };
  const decoder = new TextDecoder();
  let incoming = '';

  pad.onLine = (line) => {
    const bytes = new TextEncoder().encode(line + '\n');
    try {
      for (let at = 0; at < bytes.length; at += chunkSize) toBrowser.enqueue(bytes.slice(at, at + chunkSize));
    } catch {
      /* the cable was unplugged: nothing can be delivered any more */
    }
  };

  const port = {
    readable: new ReadableStream<Uint8Array>({ start: (controller) => void (toBrowser = controller) }),
    writable: new WritableStream<Uint8Array>({
      write(chunk) {
        incoming += decoder.decode(chunk, { stream: true });
        let newline: number;
        while ((newline = incoming.indexOf('\n')) >= 0) {
          const line = incoming.slice(0, newline);
          incoming = incoming.slice(newline + 1);
          void pad.write(line);
        }
      },
    }),
    async open(options: { baudRate: number }) { state.opened = true; state.baudRate = options.baudRate; },
    async setSignals(s: Record<string, boolean>) { signals.push(s); },
    async close() { state.closed = true; },
  };
  return { port, state, signals, unplug: () => toBrowser.error(new Error('device lost')) };
}

let requestedWith: unknown;

function installSerial(port: unknown) {
  Object.defineProperty(globalThis.navigator, 'serial', {
    configurable: true,
    value: { requestPort: async (options: unknown) => { requestedWith = options; return port; } },
  });
}

afterEach(() => {
  delete (globalThis.navigator as unknown as Record<string, unknown>).serial;
});

describe('SerialTransport (fake port)', () => {
  let pad: MockPad;
  beforeEach(() => { pad = new MockPad(); requestedWith = undefined; });

  it('opens the pad at 115200 baud, filtered by VID/PID, and raises DTR', async () => {
    const fake = fakePort(pad, 64);
    installSerial(fake.port);
    await SerialTransport.connect();
    expect(requestedWith).toEqual({ filters: [{ usbVendorId: 0x1209, usbProductId: 0x0001 }] });
    expect(fake.state.opened).toBe(true);
    expect(fake.state.baudRate).toBe(115200);
    expect(fake.signals).toContainEqual({ dataTerminalReady: true, requestToSend: true });
  });

  it('talks the protocol through the byte streams, even when replies arrive in 5-byte pieces', async () => {
    const fake = fakePort(pad, 5);
    installSerial(fake.port);
    const transport = await SerialTransport.connect();
    const client = new PadClient(transport);
    const info = await client.info();
    expect(info.proto).toBeGreaterThan(0);
    const profiles = await client.list();
    expect(profiles.profiles.length).toBeGreaterThanOrEqual(5);
  });

  it('keeps UTF-8 intact when a multi-byte character is split between two chunks', async () => {
    const fake = fakePort(pad, 1); // one byte at a time: every multi-byte character is cut
    installSerial(fake.port);
    const transport = await SerialTransport.connect();
    const client = new PadClient(transport);
    const profile = { id: 'accenti', name: 'È già così', keys: Array.from({ length: 9 }, (_, i) => ({ label: `K${i + 1}` })) };
    await client.putProfile(profile);
    const back = await client.getProfile('accenti');
    expect(back.name).toBe('È già così');
  });

  it('delivers pad events', async () => {
    const fake = fakePort(pad, 7);
    installSerial(fake.port);
    const transport = await SerialTransport.connect();
    const client = new PadClient(transport);
    const events: unknown[] = [];
    client.onEvent = (e) => events.push(e);
    pad.simulateKey(3, 'down');
    pad.simulateEncoder(-1);
    await new Promise((resolve) => setTimeout(resolve, 20));
    expect(events).toEqual([{ evt: 'key', k: 3, state: 'down' }, { evt: 'enc', dir: -1 }]);
  });

  it('reports the cable being unplugged and fails the request in flight', async () => {
    const fake = fakePort(pad, 64);
    installSerial(fake.port);
    const transport = await SerialTransport.connect();
    const client = new PadClient(transport);
    let closed = false;
    client.onClose = () => { closed = true; };
    fake.unplug();
    await new Promise((resolve) => setTimeout(resolve, 20));
    expect(closed).toBe(true);
    await expect(client.info()).rejects.toBeDefined();
  });

  it('close() releases the port once', async () => {
    const fake = fakePort(pad, 64);
    installSerial(fake.port);
    const transport = await SerialTransport.connect();
    await transport.close();
    expect(fake.state.closed).toBe(true);
    await transport.close(); // a second call does nothing
  });
});
