# Firmware di prova per il display (lcd_test)

Un'immagine piccola e **separata** dal firmware del pad: serve solo a provare il display GC9A01 su una breadboard, senza tasti, senza USB HID e senza LVGL. Usa lo stesso driver del pad (`src/ui/gc9a01.cpp`) e gli stessi pin (`src/config.h`): se qui funziona, nel pad funziona.

## Collegamenti

| Pin del modulo | Pico (GPIO) | Pin fisico |
|---|---|---|
| VCC | 3V3 | 36 |
| GND | GND | 33 o 38 |
| SDA (MOSI) | GP11 | 15 |
| SCL (SCK) | GP10 | 14 |
| CS | GP9 | 12 |
| DC | GP8 | 11 |
| RST | GP12 | 16 |

Il modulo a 7 pin non ha il pin BL: la retroilluminazione è sempre accesa (vedi `hardware/wiring.md` §3). Facoltativo: il pulsante della manopola (GP22 verso GND) passa al pattern successivo.

## Compilare e caricare

```bash
cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j   # crea anche build/lcd_test.uf2
```

(con VS Code: task **Firmware: build**). Poi tieni premuto BOOTSEL mentre colleghi l'USB e trascina `build/lcd_test.uf2` sull'unità `RPI-RP2`. Le volte successive non serve più BOOTSEL: il tasto `u` (sotto) riavvia il Pico nel bootloader.

## Cosa succede

Appena acceso mostra una serie di pattern che cambiano ogni 3 secondi, partendo da **4 MHz** (sicuro sui fili volanti). Il LED del Pico lampeggia: il firmware è vivo anche se lo schermo resta nero.

Per comandarlo apri la porta seriale (qualsiasi velocità), per esempio su macOS: `screen /dev/cu.usbmodem* 115200` (esci con `Ctrl+A` poi `K`). Si scrive un tasto alla volta:

| Tasto | Effetto |
|---|---|
| `n` / spazio | pattern successivo (ferma il ciclo automatico) |
| `p` | pattern precedente |
| `a` | ciclo automatico acceso/spento |
| `+` / `-` | SPI più veloce / più lenta (1, 2, 4, 8, 10, 16, 20, 32, 40, 50 MHz) |
| `i` | inverte i colori |
| `m` | direzione di scansione (4 valori) |
| `b` | scambia rosso e blu |
| `d` | display spento/acceso |
| `r` | ridisegna |
| `u` | riavvia nel bootloader (per ricaricare senza BOOTSEL) |
| `h` | aiuto |

Ogni cambio stampa sulla seriale pattern, velocità SPI e MADCTL.

## Pattern e come leggerli

| Pattern | Cosa guardare |
|---|---|
| bande di colore | rosso, verde, blu, bianco dall'alto in basso. Colori sbagliati: `b` (rosso/blu) o `i` (invertito) |
| pieni (rosso, verde, blu, bianco, nero) | pixel bloccati, zone morte, uniformità; sul nero si vede la luce della retroilluminazione |
| gradienti | sfumature lisce; una banda a gradini o un canale fisso indica un problema di colore |
| scacchiera 8 px | quadrati netti e uguali |
| colonne / righe da 1 px | **il test della velocità SPI**: righe colorate o rumore = troppo veloce per questi fili, scendi con `-` |
| geometria | cerchio verde completo, tacche gialle ai quattro lati: si vede se manca una fascia (il vecchio modulo ne aveva una a destra) |
| orientamento | una grande **F** dritta con TOP in alto: se è specchiata o girata, premi `m` finché è giusta |
| ordine colori | R su rosso, G su verde, B su blu: se le lettere non coincidono con i colori, premi `b` |
| info | velocità, MADCTL, inversione e numero di pattern (comodo da fotografare) |

## Cosa riportare nel pad

- **Velocità SPI più alta stabile** (colonne e righe pulite): mettila in `kLcdSpiHz` in `src/config.h` (ora 10 MHz).
- **Orientamento** (`m`) e **ordine colori** (`b`) giusti: se non sono quelli predefiniti (MADCTL 0x48), dimmi il valore mostrato in "info" e lo metto in `kMadctl0` (`src/ui/gc9a01.cpp`).
- **Inversione** (`i`): se i colori sono giusti solo con l'inversione spenta, va tolto il comando `0x21` dall'inizializzazione.
- Zone morte o righe che restano sempre uguali al variare del pattern: difetto fisico del modulo.
