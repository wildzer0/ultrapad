# Progetto LVGL Pro (editor grafico della UI)

Cartella da aprire con **LVGL Pro Editor** (File → Open Project → questa cartella `ui/`).

- `project.xml`: un solo target, 240×240 (display rotondo GC9A01).
- `globals.xml`: palette (uguale alle costanti `kColor*` di `firmware/src/ui/screens.cpp`), font Montserrat 10/12/14/20/28/40 generati da `fonts/Montserrat-Medium.ttf`, stili.
- `components/`: `ring`, `ring_thin`, `timer_arc`, `key_cell`.
- `screens/`: (file `screen_*.xml`: il nome del file è il nome della schermata e non deve coincidere con elementi riservati dell'editor, es. `preview`) Home, Home con timer, Preview, Selettore, Menu, Impostazioni, Mappa, Test, Timer, Statistiche, Standby. Contengono **dati di esempio** (testi e colori fissi).

## Come si lavora
1. Apri `ui/` con LVGL Pro Editor, modifica le schermate, salva: l'editor rigenera i file `*_gen.c/.h` (non modificarli a mano).
2. Compila il firmware (`cmake --build build -j`): `firmware/CMakeLists.txt` compila `ui/` come libreria `lib-ui`.
3. Commit di XML e codice generato insieme.

Il test `ui_names` (`tools/check_ui_names.py`, parte di `ctest`) segnala se un widget che il firmware riempie è stato rinominato o cancellato, o se hai dimenticato di rigenerare.

## Schermate già usate dal firmware
Il firmware crea la schermata con `screen_<nome>_create()` e riempie solo i widget con un `name`. Il resto (posizione, colori, font, bordi) è tuo.

| Schermata (XML) | Quando | Widget con nome |
|---|---|---|
| `screen_home` | Home, stile icona + nome | `home_ring`, `icon_slot`, `home_name`, `home_enc_label` + `home_overlay` |
| `screen_home_name` | Home, stile solo nome | `home_ring`, `home_name` + `home_overlay` |
| `screen_home_icon` | Home, stile solo icona | `home_ring`, `icon_slot` + `home_overlay` |
| `screen_release_preview` | "Release to send" (tasto tenuto) | `preview_ring`, `preview_title`, `preview_action` |
| `screen_release_cancelled` | "Release to send" annullato | `preview_title` |
| `screen_test_idle` | Test, niente premuto | nessuno |
| `screen_test` | Test, un tasto o la manopola | `test_line1`, `test_line2` |
| `screen_standby` | Standby, stile logo | `standby_ring`, `standby_key_0`..`standby_key_8` (il 4 è la manopola), `standby_text` |
| `screen_standby_icon` | Standby, stile icona | `standby_ring`, `icon_slot` |
| `screen_standby_text` | Standby, stile testo | `standby_ring`, `standby_text` |

`home_overlay` è un componente (`components/home_overlay.xml`) con gli elementi comuni di Home: `home_dot` (connesso), `home_test` (modalità test), il timer (`timer_arc_indicator` e `home_timer_time`) e il toast (`home_toast`, `home_toast_text`). Mettilo sempre **per ultimo** nella schermata, così il toast sta sopra. Il firmware nasconde quello che non serve: nell'editor li vedi tutti, come esempio.

Le altre schermate sono ancora disegnate da `firmware/src/ui/screens.cpp` (vedi sotto).

### Regole sui widget con nome
- **Etichette adattate** (`test_line1`, `test_line2`, `standby_text` dello stile testo): larghezza e altezza dell'etichetta sono la **scatola** in cui il firmware fa entrare il testo. Sceglie il font più grande che ci sta, tra quelli indicati nel codice, andando a capo se serve. Con il testo che entra, l'altezza diventa automatica, quindi il testo resta centrato sul punto dove l'hai messo. Nell'editor l'etichetta ha altezza fissa e il testo parte dall'alto: è solo l'anteprima.
- **Colori dello standby**: il firmware imposta il colore (attenuato) di anello, tasti e testo. Quelli dell'XML sono solo esempi.
- **`icon_slot`**: scatola vuota in cui il firmware disegna l'icona (integrata, bitmap o personalizzata) alla dimensione della scatola. Posizione e dimensione le decidi tu.
- Se un widget con nome manca, il firmware lo salta senza errori (ma `ui_names` fallisce).
- Per interrompere l'uso del codice dell'editor: `kDesignedUi = false` in `firmware/src/config.h`.

## Stato e limiti
- **Integrazione in corso**: sono migrate solo le schermate della tabella sopra; le altre (Selettore, Menu, Impostazioni, Mappa, Timer, Statistiche) le disegna ancora `screens.cpp`, quindi cambiare i loro XML non cambia il pad.
- Il firmware usa LVGL **9.6.0**, come l'editor.
- Le icone (glifi LV_SYMBOL e bitmap) non sono incluse: negli esempi sono lettere segnaposto.
