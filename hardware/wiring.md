# Cablaggio del Macropad

Riferimento: SPEC.md §2 (piedinatura). I numeri dei GPIO vivono in `firmware/src/config.h`: se cambiano, aggiorna prima SPEC.md e poi questo file.

Regole generali:
- Tutto a **3V3** (pin fisico 36). I GPIO del Pico **non tollerano 5 V**: non collegare mai VBUS/VSYS ai moduli.
- Tasti e pulsante dell'encoder collegano il GPIO a **GND**. Le pull-up sono interne al Pico, quindi niente resistenze esterne.
- Gli switch MX sono interruttori semplici: i due pin non hanno polarità. Niente diodi, niente matrice.

## 1. Tasti (9 switch MX)

Ogni switch ha un pin verso il suo GPIO e l'altro verso il **bus GND**.

| Tasto | Posizione | GPIO | Pin fisico Pico |
|-------|-----------|------|-----------------|
| K1 | riga 1, col 1 | GP2 | 4 |
| K2 | riga 1, col 2 | GP1 | 2 |
| K3 | riga 1, col 3 | GP0 | 1 |
| K4 | riga 2, col 1 | GP5 | 7 |
| K5 | riga 2, col 2 | GP4 | 6 |
| K6 | riga 2, col 3 | GP3 | 5 |
| K7 | riga 3, col 1 | GP14 | 19 |
| K8 | riga 3, col 2 | GP7 | 10 |
| K9 | riga 3, col 3 | GP6 | 9 |

### Bus GND dei tasti
Collega a catena un pin di ogni switch (sempre lo stesso lato, per ordine) con un filo nudo o un filo sottile, poi porta **un solo filo** a un GND del Pico (consigliato pin 3 o 8).

```
 K1 ──┬── K2 ──┬── K3
      │        │
 K4 ──┴── K5 ──┴── K6      (pin GND di ogni switch in catena)
      │
 K7 ──┴── K8 ─── K9  ──────►  GND Pico (pin 3)
```

Dettagli:
- Lascia 2–3 cm di filo in più sui segnali: la piastra deve potersi sollevare per arrivare al Pico.
- Guaina termorestringente o Kapton sulle saldature del bus: lo spazio sotto la piastra è poco.

## 2. Encoder (modulo KY-040)

| Pin del modulo | Va a | Pin fisico Pico |
|----------------|------|-----------------|
| GND | GND | 28 |
| + | **3V3** | 36 |
| SW | GP22 | 29 |
| DT (B) | GP21 | 27 |
| CLK (A) | GP20 | 26 |

- Il KY-040 ha già le sue pull-up verso `+`: per questo `+` va a 3V3 e **mai a 5 V**.
- Se il verso di rotazione risulta invertito, si scambia in firmware (non risaldare).
- Opzionali: due condensatori da 10 nF, uno tra CLK e GND e uno tra DT e GND, sul lato del Pico.

## 3. Display GC9A01

Il modulo ha **7 pin** (verificato dalle foto): `VCC, GND, SCL, SDA, DC, CS, RST`. **Non esiste il pin BL**:
la retroilluminazione è sempre accesa e alimentata da VCC, quindi la luminosità non si può regolare.
`SDA` è il MOSI (DIN) e `SCL` è il clock (SCK).

| Pin del display | Va a | GPIO | Pin fisico Pico |
|-----------------|------|------|-----------------|
| VCC | 3V3 | — | 36 |
| GND | GND | — | 33 o 38 |
| SDA (MOSI) | SPI1 TX | GP11 | 15 |
| SCL (SCK) | SPI1 SCK | GP10 | 14 |
| CS | SPI1 CSn | GP9 | 12 |
| DC | | GP8 | 11 |
| RST | | GP12 | 16 |

GP13 resta libero. La serigrafia sul retro dice che CS e RST si potrebbero lasciare scollegati, ma
collegali: il firmware usa RST per il reset all'avvio e CS per il bus.

I nomi dei pin sulla serigrafia possono variare da un modulo all'altro: segui il nome, non la posizione.

## 4. Riepilogo dei pin usati

```
Lato sinistro del Pico (pin 1–20)      Lato destro (pin 21–40)
 1 GP0  K3     11 GP8  LCD DC           26 GP20 Enc A
 2 GP1  K2     12 GP9  LCD CS           27 GP21 Enc B
 3 GND  bus    14 GP10 LCD SCK          28 GND  Enc
 4 GP2  K1     15 GP11 LCD MOSI         29 GP22 Enc SW
 5 GP3  K6     16 GP12 LCD RST         33 GND  LCD
 6 GP4  K5     17 GP13 (libero)        36 3V3  LCD + Enc
 7 GP5  K4     19 GP14 K7
 9 GP6  K9
10 GP7  K8
```

Pin liberi per usi futuri: GP15–GP19, GP26–GP28.

## 5. Montaggio del Pico

- Pico **a faccia in su** (BOOTSEL accessibile), sotto la griglia dei tasti, avvitato con 4 viti M2 su colonnine alte 3,5 mm (decisione 2026-11-30).
- **Niente header**: i fili si saldano direttamente nei fori del Pico (decisione 2026-11-29). Il filo entra dal lato dei componenti e si salda da sotto; le punte sporgono poco e le colonnine da 3,5 mm le tengono lontane dalla base.
- Un pin alla volta, controllando che lo stagno non faccia ponte con il pin accanto. Prima 3V3 e GND, poi i segnali.
- Fascio di fili legato a 2–3 cm dal Pico e fissato (nodo, fascetta o goccia di colla a caldo), così la trazione non arriva alle saldature. Lascia lunghezza sufficiente per sollevare la piastra.
- Etichetta ogni filo (K1…K9, A, B, SW, DC, CS, SCK, MOSI, RST).
- Non coprire il pulsante BOOTSEL con fili o colla.

## 6. Prove prima di chiudere il case

Con il multimetro in continuità e il Pico **non** collegato al PC:

1. Tra ogni GPIO dei tasti e GND: nessuna continuità a tasto rilasciato, continuità premendolo.
2. Tra 3V3 (pin 36) e GND: nessuna continuità (se suona, c'è un corto).
3. Tra SW dell'encoder e GND: continuità solo premendo la manopola.

Poi collega il Pico via USB, **senza firmware di prova** all'inizio, e controlla che il Pico compaia come unità `RPI-RP2` tenendo premuto BOOTSEL. Il test funzionale dei tasti si fa in Fase 0.
