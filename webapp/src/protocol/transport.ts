/**
 * A Transport moves JSON lines to and from the pad. Implemented by WebSerial (real pad)
 * and by MockPad (demo mode and tests).
 */
export interface Transport {
  /** Send one line (without the newline). */
  write(line: string): Promise<void>;
  /** Called for every received line (without the newline). */
  onLine: ((line: string) => void) | null;
  /** Called once when the link goes away (cable unplugged, port closed). */
  onClose: (() => void) | null;
  close(): Promise<void>;
}

/** True when this browser can talk to a serial port. */
export function webSerialSupported(): boolean {
  return typeof navigator !== 'undefined' && 'serial' in navigator;
}

const PAD_FILTER = { usbVendorId: 0x1209, usbProductId: 0x0001 };

/** WebSerial transport. Must be created from a user gesture (click). */
export class SerialTransport implements Transport {
  onLine: ((line: string) => void) | null = null;
  onClose: (() => void) | null = null;
  private writer: WritableStreamDefaultWriter<Uint8Array> | null = null;
  private reader: ReadableStreamDefaultReader<Uint8Array> | null = null;
  private closed = false;

  private constructor(private readonly port: SerialPort) {}

  /** Ask the user to pick the pad and open it. */
  static async connect(): Promise<SerialTransport> {
    const port = await navigator.serial.requestPort({ filters: [PAD_FILTER] });
    await port.open({ baudRate: 115200 });
    // The firmware treats DTR as "web app connected" and only then sends events.
    await port.setSignals({ dataTerminalReady: true, requestToSend: true });
    const t = new SerialTransport(port);
    t.startReading();
    return t;
  }

  private startReading(): void {
    const decoder = new TextDecoder();
    this.reader = this.port.readable!.getReader();
    this.writer = this.port.writable!.getWriter();
    let buffer = '';
    const loop = async () => {
      try {
        for (;;) {
          const { value, done } = await this.reader!.read();
          if (done) break;
          buffer += decoder.decode(value, { stream: true });
          let nl: number;
          while ((nl = buffer.indexOf('\n')) >= 0) {
            const line = buffer.slice(0, nl).trim();
            buffer = buffer.slice(nl + 1);
            if (line) this.onLine?.(line);
          }
        }
      } catch {
        // port lost (cable removed): fall through to the close notification
      }
      if (!this.closed) {
        this.closed = true;
        this.onClose?.();
      }
    };
    void loop();
  }

  async write(line: string): Promise<void> {
    if (!this.writer) throw new Error('porta non aperta');
    await this.writer.write(new TextEncoder().encode(line + '\n'));
  }

  async close(): Promise<void> {
    if (this.closed) return;
    this.closed = true;
    try {
      await this.reader?.cancel();
      this.reader?.releaseLock();
      this.writer?.releaseLock();
      await this.port.close();
    } catch {
      /* already closed */
    }
    this.onClose?.();
  }
}
