/**
 * UF2 files (https://github.com/microsoft/uf2): a list of 512-byte blocks, each carrying up to 256 bytes
 * for one flash address. The pad's bootloader writes them one by one; here we read them ourselves so the
 * web app can flash over USB (picoboot.ts).
 */

export const FLASH_BASE = 0x10000000;
/**
 * First flash address that belongs to the profile storage (littlefs, the last 512 KB of the 2 MB flash:
 * firmware/src/storage/flash_fs.h). A firmware image must stay below it, or an update would erase the
 * user's profiles.
 */
export const FLASH_FIRMWARE_END = FLASH_BASE + 0x180000;
export const SECTOR_SIZE = 4096; // flash erase unit
export const PAGE_SIZE = 256; // flash program unit

const MAGIC_START_0 = 0x0a324655;
const MAGIC_START_1 = 0x9e5d5157;
const MAGIC_END = 0x0ab16f30;
const FLAG_NOT_MAIN_FLASH = 0x00000001;
const FLAG_FAMILY_ID_PRESENT = 0x00002000;

export const FAMILY_RP2040 = 0xe48bff56;

export interface Uf2Block {
    address: number;
    data: Uint8Array<ArrayBuffer>; // 256 bytes
}

export interface Uf2Image {
    blocks: Uf2Block[];
    /** Lowest and highest (exclusive) flash address written. */
    start: number;
    end: number;
}

export class Uf2Error extends Error {}

/** Parse and check a UF2 file for the RP2040. Throws Uf2Error with a message the user can read. */
export function parseUf2(bytes: Uint8Array): Uf2Image {
    if (bytes.length === 0 || bytes.length % 512 !== 0) {
        throw new Uf2Error('Il file non è un UF2 valido (la dimensione non è un multiplo di 512 byte).');
    }
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    const blocks: Uf2Block[] = [];
    for (let offset = 0; offset < bytes.length; offset += 512) {
        if (
            view.getUint32(offset, true) !== MAGIC_START_0 ||
            view.getUint32(offset + 4, true) !== MAGIC_START_1 ||
            view.getUint32(offset + 508, true) !== MAGIC_END
        ) {
            throw new Uf2Error(`Il file non è un UF2 valido (blocco ${offset / 512} danneggiato).`);
        }
        const flags = view.getUint32(offset + 8, true);
        if (flags & FLAG_NOT_MAIN_FLASH) continue;
        const address = view.getUint32(offset + 12, true);
        const size = view.getUint32(offset + 16, true);
        if (size !== PAGE_SIZE) throw new Uf2Error(`Blocco ${offset / 512}: sono previsti 256 byte di dati, non ${size}.`);
        if ((flags & FLAG_FAMILY_ID_PRESENT) && view.getUint32(offset + 28, true) !== FAMILY_RP2040) {
            throw new Uf2Error('Questo UF2 non è per il Raspberry Pi Pico (RP2040).');
        }
        if (address % PAGE_SIZE !== 0 || address < FLASH_BASE || address + PAGE_SIZE > FLASH_FIRMWARE_END) {
            throw new Uf2Error(
                `Indirizzo fuori dall’area del firmware (0x${address.toString(16)}): scrivere lì cancellerebbe i profili salvati.`,
            );
        }
        blocks.push({ address, data: bytes.slice(offset + 32, offset + 32 + PAGE_SIZE) });
    }
    if (blocks.length === 0) throw new Uf2Error('Il file UF2 non contiene firmware.');
    const addresses = blocks.map((b) => b.address);
    return { blocks, start: Math.min(...addresses), end: Math.max(...addresses) + PAGE_SIZE };
}

/** One 4 KiB flash sector with the bytes the image puts in it (the rest stays erased, 0xFF). */
export interface SectorImage {
    address: number;
    data: Uint8Array<ArrayBuffer>;
}

/** Group the blocks by erase sector, sorted by address. */
export function toSectors(image: Uf2Image): SectorImage[] {
    const sectors = new Map<number, Uint8Array<ArrayBuffer>>();
    for (const block of image.blocks) {
        const address = block.address - ((block.address - FLASH_BASE) % SECTOR_SIZE);
        let sector = sectors.get(address);
        if (!sector) {
            sector = new Uint8Array(SECTOR_SIZE).fill(0xff);
            sectors.set(address, sector);
        }
        sector.set(block.data, block.address - address);
    }
    return [...sectors.entries()].sort((x, y) => x[0] - y[0]).map(([address, data]) => ({ address, data }));
}
