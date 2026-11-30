/**
 * UF2 parsing and the PICOBOOT update sequence, against a fake bootloader that checks every command
 * the way the RP2040 boot ROM expects it (32-byte command, optional data, acknowledgement).
 */
import { describe, expect, it } from 'vitest';

import { buildCommand, flashUf2, Picoboot, type UsbDeviceLike } from './picoboot';
import { FAMILY_RP2040, FLASH_BASE, FLASH_FIRMWARE_END, parseUf2, toSectors, Uf2Error } from './uf2';

/** Build a UF2 file from (address, fill byte) pairs: one 256-byte block each. */
function makeUf2(pages: [number, number][], family = FAMILY_RP2040, flags = 0x2000): Uint8Array {
    const out = new Uint8Array(pages.length * 512);
    const view = new DataView(out.buffer);
    pages.forEach(([address, fill], index) => {
        const offset = index * 512;
        view.setUint32(offset, 0x0a324655, true);
        view.setUint32(offset + 4, 0x9e5d5157, true);
        view.setUint32(offset + 8, flags, true);
        view.setUint32(offset + 12, address, true);
        view.setUint32(offset + 16, 256, true);
        view.setUint32(offset + 20, index, true);
        view.setUint32(offset + 24, pages.length, true);
        view.setUint32(offset + 28, family, true);
        out.fill(fill, offset + 32, offset + 32 + 256);
        view.setUint32(offset + 508, 0x0ab16f30, true);
    });
    return out;
}

interface Logged { id: number; size: number; transfer: number; args: number[]; data?: Uint8Array }

/** A bootloader: records the commands and answers with the acknowledgements. */
function fakeBootrom(options: { failOnWrite?: boolean } = {}) {
    const commands: Logged[] = [];
    const log = { resets: 0, closed: false, claimed: -1 };
    let expectData: Logged | null = null;
    const device: UsbDeviceLike = {
        configuration: {
            interfaces: [
                { interfaceNumber: 0, alternates: [{ interfaceClass: 0x08, interfaceSubclass: 6, endpoints: [{ endpointNumber: 1, direction: 'out', type: 'bulk' }] }] },
                { interfaceNumber: 1, alternates: [{ interfaceClass: 0xff, interfaceSubclass: 0, endpoints: [
                    { endpointNumber: 4, direction: 'out', type: 'bulk' }, { endpointNumber: 5, direction: 'in', type: 'bulk' },
                ] }] },
            ],
        },
        async open() {},
        async close() { log.closed = true; },
        async selectConfiguration() {},
        async claimInterface(n) { log.claimed = n; },
        async controlTransferOut(setup) { if (setup.request === 0x41) log.resets++; return { status: 'ok' }; },
        async transferOut(endpoint, data) {
            const bytes = new Uint8Array(data as ArrayBuffer);
            if (expectData) {
                expectData.data = bytes.slice();
                expectData = null;
                return { status: options.failOnWrite ? 'stall' : 'ok' };
            }
            expect(endpoint).toBe(4);
            expect(bytes.length).toBe(32);
            const view = new DataView(bytes.buffer, bytes.byteOffset);
            expect(view.getUint32(0, true)).toBe(0x431fd10b);
            const size = view.getUint8(9);
            const args: number[] = [];
            if (view.getUint8(8) === 0x01) args.push(view.getUint8(16));
            else for (let i = 0; i < size / 4; i++) args.push(view.getUint32(16 + i * 4, true));
            const entry: Logged = { id: view.getUint8(8), size, transfer: view.getUint32(12, true), args };
            commands.push(entry);
            if (entry.transfer > 0) expectData = entry;
            return { status: 'ok' };
        },
        async transferIn(endpoint) {
            expect(endpoint).toBe(5);
            return { status: 'ok', data: new DataView(new ArrayBuffer(0)) };
        },
    };
    return { device, commands, log };
}

describe('UF2', () => {
    it('reads blocks and the address range', () => {
        const image = parseUf2(makeUf2([[FLASH_BASE, 1], [FLASH_BASE + 256, 2], [FLASH_BASE + 0x2000, 3]]));
        expect(image.blocks.length).toBe(3);
        expect(image.start).toBe(FLASH_BASE);
        expect(image.end).toBe(FLASH_BASE + 0x2000 + 256);
    });

    it('rejects files that are not UF2, for another chip, or outside the firmware area', () => {
        expect(() => parseUf2(new Uint8Array(100))).toThrow(Uf2Error);
        expect(() => parseUf2(new Uint8Array(512))).toThrow(/danneggiato/);
        expect(() => parseUf2(makeUf2([[FLASH_BASE, 1]], 0xe48bff59))).toThrow(/RP2040/);
        expect(() => parseUf2(makeUf2([[FLASH_FIRMWARE_END, 1]]))).toThrow(/profili/); // would erase the saved profiles
        expect(() => parseUf2(makeUf2([[0x20000000, 1]]))).toThrow(Uf2Error); // RAM
    });

    it('groups pages into 4 KiB sectors, leaving the gaps erased (0xFF)', () => {
        const sectors = toSectors(parseUf2(makeUf2([[FLASH_BASE, 7], [FLASH_BASE + 512, 9], [FLASH_BASE + 4096, 5]])));
        expect(sectors.map((s) => s.address)).toEqual([FLASH_BASE, FLASH_BASE + 4096]);
        expect(sectors[0].data[0]).toBe(7);
        expect(sectors[0].data[256]).toBe(0xff); // page 1 not in the file
        expect(sectors[0].data[512]).toBe(9);
        expect(sectors[1].data[0]).toBe(5);
    });
});

describe('PICOBOOT', () => {
    it('packs a command like the boot ROM expects', () => {
        const bytes = buildCommand(7, 0x05, 4096, [0x10001000, 4096]);
        const view = new DataView(bytes.buffer);
        expect(view.getUint32(0, true)).toBe(0x431fd10b);
        expect(view.getUint32(4, true)).toBe(7);
        expect(view.getUint8(8)).toBe(0x05);
        expect(view.getUint8(9)).toBe(8);
        expect(view.getUint32(12, true)).toBe(4096);
        expect(view.getUint32(16, true)).toBe(0x10001000);
        expect(view.getUint32(20, true)).toBe(4096);
        expect(bytes.length).toBe(32);
    });

    it('finds the vendor interface, not the mass-storage one', async () => {
        const { device, log } = fakeBootrom();
        await Picoboot.open(device);
        expect(log.claimed).toBe(1);
    });

    it('flashes: reset, exclusive access, exit XIP, erase+write each sector, reboot', async () => {
        const { device, commands, log } = fakeBootrom();
        const progress: number[] = [];
        await flashUf2(device, makeUf2([[FLASH_BASE, 1], [FLASH_BASE + 256, 2], [FLASH_BASE + 4096, 3]]), (f) => progress.push(f));
        expect(log.resets).toBe(1);
        expect(commands.map((c) => c.id)).toEqual([0x01, 0x06, 0x03, 0x05, 0x03, 0x05, 0x02]);
        expect(commands[0].args).toEqual([1]);
        expect(commands[2].args).toEqual([FLASH_BASE, 4096]); // erase sector 0
        expect(commands[3].args).toEqual([FLASH_BASE, 4096]); // write sector 0
        expect(commands[3].data?.length).toBe(4096);
        expect(commands[3].data?.[0]).toBe(1);
        expect(commands[3].data?.[256]).toBe(2);
        expect(commands[4].args).toEqual([FLASH_BASE + 4096, 4096]);
        expect(commands[6].args).toEqual([0, 0, 500]); // reboot into the application
        expect(progress).toEqual([0.5, 1]);
        expect(log.closed).toBe(true);
    });

    it('checks the file before erasing anything', async () => {
        const { device, commands } = fakeBootrom();
        await expect(flashUf2(device, new Uint8Array(512))).rejects.toThrow(Uf2Error);
        expect(commands.length).toBe(0);
    });

    it('reports a USB failure while writing', async () => {
        const { device } = fakeBootrom({ failOnWrite: true });
        await expect(flashUf2(device, makeUf2([[FLASH_BASE, 1]]))).rejects.toThrow(/invio dei dati/);
    });
});
