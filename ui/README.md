# Progetto LVGL Pro (editor grafico della UI)

Cartella da aprire con **LVGL Pro Editor** (File → Open Project → questa cartella `ui/`).

- `project.xml`: un solo target, 240×240 (display rotondo GC9A01).
- `globals.xml`: palette (uguale alle costanti `kColor*` di `firmware/src/ui/screens.cpp`), font Montserrat 10/12/14/20/28/40 generati da `fonts/Montserrat-Medium.ttf`, stili.
- `components/`: `ring`, `ring_thin`, `timer_arc`, `key_cell`.
- `screens/`: (file `screen_*.xml`: il nome del file è il nome della schermata e non deve coincidere con elementi riservati dell'editor, es. `preview`) Home, Home con timer, Preview, Selettore, Menu, Impostazioni, Mappa, Test, Timer, Statistiche, Standby. Contengono **dati di esempio** (testi e colori fissi).

## Stato e limiti
- **Non ancora integrato nel firmware**: il firmware disegna ancora con `screens.cpp` (UI "immediata", ricostruita a ogni cambio dello snapshot). Cambiare qui non cambia il pad.
- Il progetto è scritto a mano e **non è stato aperto nell'editor**: se segnala errori di sintassi, vanno corretti qui.
- La documentazione di LVGL Pro cita LVGL **9.6**; il firmware usa la **9.3.0**. Prima di esportare il codice C nel firmware va deciso se aggiornare LVGL (vedi sotto).
- Le icone (glifi LV_SYMBOL e bitmap) non sono incluse: negli esempi sono lettere segnaposto.

## Come si integrerà (da decidere)
1. Esportare il codice C dall'editor (`*_gen.c/.h`), `LV_USE_XML` può restare 0, ma `LV_USE_OBJ_NAME` va a 1.
2. Collegare i dati dello snapshot ai widget (subject/binding o funzioni `set_*` scritte a mano) al posto delle `build_*()`.
3. Probabile aggiornamento del sottomodulo LVGL a 9.6 (da provare su scheda).
