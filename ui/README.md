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

## Schermate usate dal firmware
Il firmware crea la schermata con `screen_<nome>_create()` e riempie solo i widget con un `name`. Il resto (posizione, colori, font, bordi) è tuo. Le parti ripetute (celle della mappa, righe delle statistiche) sono componenti: ne cambi l'aspetto una volta sola.

| Schermata (XML) | Quando | Widget con nome |
|---|---|---|
| `screen_home` | Home (una sola) | `home_ring`, `icon_slot`, `home_name`, `home_enc_label`, `home_dots` (pallini dei profili) + `home_overlay` |
| `screen_home_map` | Il peek: la mappa dei tasti sopra la Home, a manopola tenuta | `home_ring`, `peek_title`, `map_key_0..8`, `map_knob_label` + `home_overlay` |
| `screen_release_preview`, `_release_cancelled` | Tasto tenuto ("trigger al rilascio") | `preview_ring`, `preview_title`, `preview_action` |
| `screen_selector` | Selettore: profili su un anello e, ultima posizione, l'ingranaggio (menu) | `selector_ring`, `selector_orbit`, `icon_slot`, `selector_name`, `selector_hint` (oggi sempre nascosto) |
| `screen_menu` | Menu principale | `menu_ring`, `menu_item_0..4` (Map, Test, Timer, Settings, Exit) |
| `screen_settings` | Impostazioni | `settings_ring`, `settings_row_0..4` |
| `screen_map`, `_map_fn` | Mappa e livello Fn | `map_ring`, `map_key_0..8` (componente `key_cell`, con `cell_number`, `cell_extras`, `cell_label`, `cell_icon_slot`, `cell_label_small`), `map_knob_label` |
| `screen_stats`, `_stats_keys` | Statistiche: pagine di testo / mappa di calore | `stats_ring`, `stats_title`, `stats_row_0..4`, `heat_cell_0..8`, `stats_dot_0..2` |
| `screen_timer` | Timer | `timer_caption`, `timer_time`, `timer_hint1`, `timer_hint2`, `timer_arc_indicator` |
| `screen_test_idle`, `_test` | Test | `test_line1`, `test_line2` |
| `screen_standby`, `_standby_icon`, `_standby_text` | Standby, stile logo / icona / testo | `standby_ring`, `standby_key_0..8`, `standby_text`, `icon_slot` |

`home_overlay` è un componente (`components/home_overlay.xml`) con gli elementi comuni di Home: `home_dot` (connesso), `home_test` (modalità test), il timer (`timer_arc_indicator`, `home_timer_time`) e il toast (`home_toast`, `home_toast_text`). Mettilo sempre **per ultimo** nella schermata, così il toast sta sopra. Il firmware nasconde quello che non serve: nell'editor li vedi tutti, come esempio.

### Regole sui widget con nome
- **Etichette adattate**: larghezza e altezza dell'etichetta sono la **scatola** in cui il firmware fa entrare il testo. Sceglie il font più grande che ci sta, tra quelli indicati nel codice, andando a capo se serve. Con il testo che entra, l'altezza diventa automatica, quindi il testo resta centrato sul punto dove l'hai messo. Nell'editor l'etichetta ha altezza fissa e il testo parte dall'alto: è solo l'anteprima.
- **`icon_slot`** (e `cell_icon_slot`): scatola vuota in cui il firmware disegna l'icona (integrata, bitmap o personalizzata) alla dimensione della scatola. Posizione e dimensione le decidi tu.
- **Colori dinamici** (profilo, tasto, standby, timer): li imposta il firmware sui widget con nome; quelli scritti nell'XML sono solo esempi.
- Se un widget con nome manca, il firmware lo salta senza errori (ma `ui_names` fallisce).

## Aggiungere una schermata e collegarla al menu principale
Esempio: una schermata "Info". Servono quattro cose: il disegno (editor), l'elenco delle schermate, il collegamento nel menu e il disegno con i dati.

1. **Disegno** (editor): crea `screens/screen_info.xml` (il nome del file è il nome della schermata: niente nomi riservati come `preview`). Dai un `name` ai widget che il firmware deve riempire, es. `info_title`. Rigenera.
2. **Schermata** (`firmware/src/app/ui_snapshot.h`): aggiungi `Info` all'enum `Screen`. Se mostra dati, aggiungi i campi a `UiSnapshot` e riempili in `App::refresh_snapshot()` (`app.cpp`).
3. **Voce di menu**:
   - In `components`/`screens/screen_menu.xml` aggiungi `menu_item_6` (testo, posizione) e, se serve, riposiziona le altre: oggi 5 righe da 32 px: con 6 o 7 devi stringerle o ridurre il font.
   - In `ui_snapshot.h` porta `kMenuItems` (oggi 5) a 6.
   - In `App::dispatch_menu()` (`app.cpp`) l'ordine delle voci è l'ordine dei `case`: l'ultima, **Exit**, è il `default`. Inserisci la voce prima di Exit: `case 5: go(Screen::Info); break;` e Exit resta nel `default`. L'ordine nell'XML deve essere lo stesso.
4. **Gestione dei gesti** (`app.cpp` e `app.h`): aggiungi `dispatch_info(const GestureEvent&)` e il `case Screen::Info:` nello `switch` di `App::dispatch`. Di norma la pressione lunga (`MenuOpen`) torna al menu con `go(Screen::Menu)`: copia `dispatch_stats`.
5. **Disegno con i dati** (`firmware/src/ui/screens.cpp`): includi `screens/screen_info_gen.h`, scrivi `create_info_screen(snapshot)` come le altre (`screen_info_create()` + `fit_named`/`set_text` per i widget con nome) e aggiungi `case Screen::Info:` in `create_designed_screen()`. Il compilatore avvisa se dimentichi il `case`.
6. **Controlli**: aggiungi la schermata e i suoi nomi a `REQUIRED` in `tools/check_ui_names.py`, e un test di navigazione in `firmware/test/test_app.cpp` (menu → Info → pressione lunga → menu). Poi aggiorna SPEC.md e il manuale (`docs/manual.md`) con la nuova voce.

## Stato e limiti
- **Tutte le schermate** sono disegnate dal codice generato dall'editor. Il vecchio disegno in `screens.cpp` è stato tolto; restano i font integrati 20, 28 e 40 px di LVGL, che servono per le icone a glifo.
- Il firmware usa LVGL **9.6.0**, come l'editor.
- Le icone (glifi LV_SYMBOL e bitmap) non sono incluse: negli esempi sono lettere segnaposto.
