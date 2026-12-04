# Usare UltraPad

> Il manuale completo (in inglese) e il cheatsheet stampabile sono nella web app (pulsante **Manual** in alto) e in [manual.md](manual.md) / [cheatsheet.md](cheatsheet.md). Questa pagina è la guida breve.

Guida per chi ha il pad in mano. La configurazione si fa dalla web app: https://wildzer0.github.io/ultrapad/ (Chrome, Edge o Opera su computer).

## Cosa fa il pad

- **Nove tasti**, ognuno con tre momenti: **tocco**, **pressione lunga** (se impostata, il tocco parte al rilascio e la lunga dopo 0,4 s) e **con manopola** (tieni premuta la manopola e premi il tasto).
- **La manopola** ruota in due versi, e per ciascuno puoi assegnare un'azione per scatto (volume, scorrimento, zoom…).
- **Il pulsante della manopola**, con il display montato, ha i gesti completi:

| Gesto | Effetto |
|---|---|
| ruota | azione del profilo (volume, scorrimento…) |
| click | azione **Click** del profilo (se impostata) |
| premi e ruota | selettore: profili e, ultima posizione, l'ingranaggio; rilasciando si attiva il profilo o si apre il menu (Settings, Update FW) |
| tenuta (0,25 s) senza ruotare | mappa dei tasti sul display finché resta premuta |

Dall'ultimo profilo si torna al primo, e viceversa.

## Sapere quale profilo è attivo

Il LED verde sulla scheda lampeggia **N volte** quando il profilo N diventa attivo (anche all'accensione): 3 lampeggi = terzo profilo dell'elenco. Con più di 4 o 5 profili contare diventa scomodo: tieni pochi profili. La web app mostra sempre quello attivo.

## Primo uso

1. Collega il pad con il cavo USB: si presenta come una tastiera. Funziona subito con i profili di fabbrica.
2. Apri la web app, premi **Collega il pad** e scegli la porta del pad.
3. Nelle **Impostazioni** (menu "Collegato") scegli il **sistema operativo** e il **layout della tastiera**: servono perché le scorciatoie con "Ctrl/⌘" e i testi escano giusti su Windows, Mac e Linux.

## Creare e modificare un profilo

1. **Nuovo** → profilo vuoto, da file o dalla libreria di fabbrica.
2. Clicca un tasto: scegli il tipo di azione.

| Tipo | Cosa fa |
|---|---|
| Scorciatoia | una combinazione di tasti; premi **Registra** e usa la tastiera |
| Testo | scrive un testo (max 120 caratteri; dipende dal layout della tastiera) |
| Sequenza | più azioni di fila, con pause (max 12 passi) |
| Media | volume, muto, play/pausa, brano successivo/precedente, luminosità del computer |
| Mouse | scorrimento verticale o orizzontale, click |
| Profilo | passa a un profilo preciso, al successivo o al precedente |

3. **Salva sul pad** (`⌘S` o `Ctrl+S`). Il pad ricorda tutto anche scollegato.
4. **Rendi attivo** per usarlo subito, oppure cambialo dal pad con la manopola.

Ogni profilo ha 9 tasti con nome (max 10 caratteri) e fino a 16 profili stanno sul pad.

**Libreria**: *Nuovo → Dalla libreria* propone, oltre ai 5 profili di fabbrica, altri pronti: Browser, Terminal, Git, Presentation, Reader. Si aprono come bozza: li modifichi e li salvi sul pad quando vuoi.

**Tempi e verso della manopola**: in Impostazioni scegli quanto dura la pressione lunga (manopola e tasti) e inverti il verso di rotazione se serve.

## Provare senza scrivere sul computer

**Test dal vivo** (nella web app): il pad non invia nulla al PC e i tasti premuti si illuminano nella pagina. Si spegne da solo scollegando il pad.

## Backup

Menu "Collegato" → **Backup e ripristino**: scarica un file con tutti i profili e le impostazioni, o ripristina da uno già scaricato. Lì c'è anche il ripristino dei profili di fabbrica (cancella i tuoi).

## Aggiornare il firmware

Scarica l'ultimo `.uf2` dalle [release](https://github.com/wildzer0/ultrapad/releases), poi in web app: menu "Collegato" → **Firmware** → **Riavvia per aggiornare**. Compare l'unità `RPI-RP2`. Due modi:

- **dal browser** (Chrome, Edge, Opera): nella stessa finestra scegli il file `.uf2` e premi *Scrivi sul pad*, poi scegli "RP2 Boot" nell'elenco USB;
- **a mano**: trascina il file sull'unità `RPI-RP2`.

Profili e impostazioni restano in entrambi i casi.

## Cambio profilo automatico (facoltativo)

Il pad non guarda il computer, ma c'è uno script che lo fa per te: `tools/autoswitch.py` osserva l'app in primo piano e attiva il profilo giusto. Serve Python con `pyserial` (`pip install pyserial`); su Linux anche `xdotool` (solo X11).

1. `python3 tools/autoswitch.py --print-active` stampa il nome dell'app che hai davanti: servirà nelle regole.
2. Copia `tools/autoswitch.example.json` in `~/.config/macropad/autoswitch.json` e adatta le regole (`app` e `title` sono espressioni regolari, vince la prima che corrisponde).
3. `python3 tools/autoswitch.py` (con `--dry-run` mostra cosa farebbe senza toccare il pad).

La porta seriale è usata da un programma solo: **ferma lo script (Ctrl+C) prima di collegare la web app** e riavvialo dopo. Se una regola nomina un profilo che il pad non ha, lo script lo dice una volta sola.

Se il pad non risponde: tieni premuta la manopola mentre colleghi l'USB (entra in modalità aggiornamento); come ultima risorsa, tieni premuto BOOTSEL sulla scheda mentre colleghi l'USB.

## Se qualcosa non va

| Sintomo | Cosa provare |
|---|---|
| La pagina non vede il pad | chiudi gli altri programmi che usano la porta seriale; usa Chrome, Edge o Opera |
| Una scorciatoia non fa quello che dovrebbe | controlla sistema operativo e layout nelle Impostazioni |
| I tasti F con il Mac fanno altro | macOS usa i tasti F per luminosità e volume: tieni premuto Fn sulla tastiera del Mac o cambia l'impostazione di macOS |
| La manopola gira al contrario | `kEncoderInvert` in `firmware/src/config.h` (richiede di ricompilare, vedi `docs/firmware.md`) |
| Un tasto non risponde | controlla il cablaggio (`hardware/wiring.md`) e `python3 tools/macropad.py watch --no-hid` |
