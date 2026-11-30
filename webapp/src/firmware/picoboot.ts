/**
 * Flashing a Raspberry Pi Pico from the browser through its USB bootloader (BOOTSEL / "RPI-RP2"),
 * using the PICOBOOT interface of the RP2040 boot ROM over WebUSB. Same commands as picotool.
 * Reference: RP2040 datasheet, section 2.8.5 "USB PICOBOOT Interface".
 *
 * This only touches the firmware area of the flash (uf2.ts refuses anything else), so the profiles
 * stored at the end of the flash survive an update. The boot ROM cannot be overwritten: a failed
 * update leaves the pad in bootloader mode, ready to try again (or to drag the .uf2 onto RPI-RP2).
 */
import { parseUf2, SECTOR_SIZE, toSectors, type SectorImage, type Uf2Image } from './uf2';

export const BOOTSEL_FILTER = { vendorId: 0x2e8a, productId: 0x0003 }; // RP2040 boot ROM

const PICOBOOT_MAGIC = 0x431fd10b;
const CMD_EXCLUSIVE_ACCESS = 0x01;
const CMD_REBOOT = 0x02;
const CMD_FLASH_ERASE = 0x03;
const CMD_WRITE = 0x05;
const CMD_EXIT_XIP = 0x06;
const REQUEST_INTERFACE_RESET = 0x41;

/** The slice of the WebUSB USBDevice that we use (so tests can provide a fake bootloader). */
export interface UsbDeviceLike {
    configuration: { interfaces: { interfaceNumber: number; alternates: { interfaceClass: number; interfaceSubclass: number; endpoints: { endpointNumber: number; direction: 'in' | 'out'; type: string }[] }[] }[] } | null;
    open(): Promise<void>;
    close(): Promise<void>;
    selectConfiguration(value: number): Promise<void>;
    claimInterface(number: number): Promise<void>;
    controlTransferOut(setup: { requestType: 'vendor'; recipient: 'interface'; request: number; value: number; index: number }): Promise<{ status: string }>;
    transferOut(endpoint: number, data: BufferSource): Promise<{ status: string }>;
    transferIn(endpoint: number, length: number): Promise<{ status: string; data?: DataView }>;
}

export class PicobootError extends Error {}

/** One 32-byte PICOBOOT command. */
export function buildCommand(token: number, id: number, transferLength: number, args: number[]): Uint8Array<ArrayBuffer> {
    const bytes = new Uint8Array(32);
    const view = new DataView(bytes.buffer);
    view.setUint32(0, PICOBOOT_MAGIC, true);
    view.setUint32(4, token, true);
    view.setUint8(8, id);
    view.setUint8(9, args.length * 4 - (id === CMD_EXCLUSIVE_ACCESS ? 3 : 0)); // exclusive access has a single byte argument
    view.setUint32(12, transferLength, true);
    if (id === CMD_EXCLUSIVE_ACCESS) {
        view.setUint8(16, args[0]);
    } else {
        args.forEach((value, index) => view.setUint32(16 + index * 4, value, true));
    }
    return bytes;
}

export class Picoboot {
    private token = 1;
    private constructor(
        private readonly device: UsbDeviceLike,
        private readonly interfaceNumber: number,
        private readonly outEndpoint: number,
        private readonly inEndpoint: number,
    ) {}

    /** Ask the user to pick the pad in bootloader mode. Must be called from a click. */
    static async request(): Promise<UsbDeviceLike> {
        const usb = (navigator as unknown as { usb: { requestDevice(o: unknown): Promise<UsbDeviceLike> } }).usb;
        return usb.requestDevice({ filters: [BOOTSEL_FILTER] });
    }

    /** Open the device and claim its PICOBOOT interface (vendor class 0xFF, two bulk endpoints). */
    static async open(device: UsbDeviceLike): Promise<Picoboot> {
        await device.open();
        if (device.configuration === null) await device.selectConfiguration(1);
        for (const usbInterface of device.configuration?.interfaces ?? []) {
            for (const alternate of usbInterface.alternates) {
                const out = alternate.endpoints.find((e) => e.direction === 'out');
                const into = alternate.endpoints.find((e) => e.direction === 'in');
                if (alternate.interfaceClass === 0xff && alternate.interfaceSubclass === 0 && out && into) {
                    await device.claimInterface(usbInterface.interfaceNumber);
                    return new Picoboot(device, usbInterface.interfaceNumber, out.endpointNumber, into.endpointNumber);
                }
            }
        }
        throw new PicobootError('Il dispositivo non espone l’interfaccia PICOBOOT: è il Pico in modalità aggiornamento?');
    }

    private async expectOk(result: { status: string }, what: string): Promise<void> {
        if (result.status !== 'ok') throw new PicobootError(`USB: ${what} non riuscito (${result.status}).`);
    }

    /** Send one command, then its data (if any), then read the acknowledgement. */
    private async command(id: number, args: number[], data?: Uint8Array<ArrayBuffer>): Promise<void> {
        const command = buildCommand(this.token++, id, data ? data.length : 0, args);
        await this.expectOk(await this.device.transferOut(this.outEndpoint, command), 'invio del comando');
        if (data) await this.expectOk(await this.device.transferOut(this.outEndpoint, data), 'invio dei dati');
        await this.expectOk(await this.device.transferIn(this.inEndpoint, 1), 'conferma del comando');
    }

    /**
     * Erase and write the sectors, then reboot into the new firmware.
     * @param onProgress called with 0..1 after every sector
     */
    async flash(image: Uf2Image, onProgress: (fraction: number) => void = () => {}): Promise<void> {
        const sectors: SectorImage[] = toSectors(image);
        await this.expectOk(
            await this.device.controlTransferOut({ requestType: 'vendor', recipient: 'interface', request: REQUEST_INTERFACE_RESET, value: 0, index: this.interfaceNumber }),
            'reset dell’interfaccia',
        );
        await this.command(CMD_EXCLUSIVE_ACCESS, [1]);
        await this.command(CMD_EXIT_XIP, []);
        for (let index = 0; index < sectors.length; index++) {
            const { address, data } = sectors[index];
            await this.command(CMD_FLASH_ERASE, [address, SECTOR_SIZE]);
            await this.command(CMD_WRITE, [address, data.length], data);
            onProgress((index + 1) / sectors.length);
        }
        try {
            await this.command(CMD_REBOOT, [0, 0, 500]); // pc = 0, sp = 0: boot the new firmware after 500 ms
        } catch {
            /* the pad disconnects while rebooting: that is the success case */
        }
        try {
            await this.device.close();
        } catch {
            /* already gone */
        }
    }
}

/** Parse a .uf2 file and flash it: the whole update in one call. */
export async function flashUf2(device: UsbDeviceLike, file: Uint8Array, onProgress?: (fraction: number) => void): Promise<void> {
    const image = parseUf2(file); // checks the file before anything is erased
    const boot = await Picoboot.open(device);
    await boot.flash(image, onProgress);
}

export function webUsbSupported(): boolean {
    return typeof navigator !== 'undefined' && 'usb' in navigator;
}
