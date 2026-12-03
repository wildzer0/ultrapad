# Guida al firmware

Per chi vuole modificare il firmware del Macropad. Il codice è in `firmware/`, scritto in C++17 per il Pico SDK (niente Arduino); i commenti sono in inglese. Riferimento di progetto: `SPEC.md`.

## Costruire e provare

```bash
export PICO_SDK_PATH=~/pico-sdk
git submodule update --init                       # littlefs e LVGL

# Firmware (produce build/macropad.uf2)
cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j

# Test sul PC (nessuna scheda necessaria)
cmake -S firmware/test -B build-test && cmake --build build-test && ctest --test-dir build-test
```

Il primo flash richiede il tasto BOOTSEL; dopo si entra in modalità UF2 senza (vedi "Aggiornare il firmware" sotto). L'elenco delle prove da fare sull'hardware è in `docs/test-hardware.md`.

## Come è fatto

```
 tasti ─┐                                   ┌─► USB HID (tastiera, media, mouse)
 encoder┴─► main.cpp ─► App ─► Executor ────┘
                         │  ▲
                         │  └── GestureEngine (tap / hold / fn / click / lunga / selettore)
                         ├────► ProfileStore + Settings ─► littlefs (flash)
                         ├────► Protocol ◄──► CDC (web app, tools/macropad.py)
                         └────► UiSnapshot ═══► core 1: LVGL + GC9A01
```

| Core | Cosa fa | File |
|---|---|---|
| **0 (pad)** | scansione, gesti, azioni, HID, seriale, flash | `main.cpp`, `app/`, `input/`, `actions/`, `hid/`, `storage/`, `protocol/` |
| **1 (LCD)** | legge una copia di `UiSnapshot` e la disegna | `ui/` |

Il core 1 non tocca mai input, USB né flash. Tutto lo stato dell'interfaccia (quale schermata, quale voce) vive nel core 0 (`App`) ed è passato al core 1 con un seqlock (`App::publish` / `App::read_snapshot`).

**Il core 1 deve partire per primo, anche senza display.** Ogni scrittura in flash (formattazione al primo avvio, profili predefiniti, salvataggi) passa da `flash_safe_execute`, che ferma per un attimo l'altro core e rifiuta di scrivere se quel core non si è registrato con `multicore_lockout_victim_init()`. Per questo `main()` lo avvia subito dopo il controllo dell'encoder e aspetta che sia pronto, prima di montare il file system. Con `kLcdEnabled = false` il core 1 resta avviato ma fermo (non tocca nessun pin dell'LCD). Se una scrittura fallisce, il messaggio di errore contiene un codice (`storage write error (code N)`, formato in `storage/flash_fs.h`).

**Regola d'oro:** la logica non dipende dall'SDK. Solo questi file includono header del Pico: `main.cpp`, `input/hw_input.cpp`, `hid/*`, `storage/flash_fs.cpp`, `ui/*`. Tutto il resto compila ed è testato sul PC.

## Dal tasto al PC (flusso di una pressione)

1. `main.cpp`: legge il GPIO, `Debouncer` (5 ms), chiama `App::on_key`.
2. `App`: aggiunge l'evento per la web app e lo passa a `GestureEngine`.
3. `GestureEngine` (`input/gesture.cpp`): decide se è tap, hold o Fn e produce `GestureEvent`.
4. `App::dispatch_*`: sulla Home cerca l'azione nel profilo attivo (con `kEncoderButtonSelectsProfile` il click della manopola diventa "profilo successivo" e la pressione lunga "precedente"); negli altri schermi naviga nei menu.
5. `Executor` (`actions/executor.cpp`): trasforma l'`Action` in report e li manda a `HidSink`.
6. `UsbHidSink` (`hid/usb_hid_sink.cpp`): mette il report in coda e lo spedisce con TinyUSB.

## Dove tocco per…

| Voglio… | Modifica |
|---|---|
| cambiare un pin o un tempo (debounce, pressione lunga, velocità di scrittura) | `firmware/src/config.h` (e SPEC.md §2.3 / `hardware/wiring.md` se è un pin) |
| invertire il verso dell'encoder o cambiare gli scatti per click | `kEncoderInvert`, `kEncoderStepsPerDetent` in `config.h` |
| cambiare un gesto (es. doppio click) | `input/gesture.cpp` + un test in `test/test_gesture.cpp` |
| cambiare cosa fa il pulsante della manopola (profilo successivo/precedente, oppure i gesti completi con selettore e menu) | `kEncoderButtonSelectsProfile` in `config.h`, logica in `App::dispatch_home` |
| lavorare senza display (modulo guasto o non montato) | `kLcdEnabled = false` e `kEncoderButtonSelectsProfile = true` in `config.h` |
| spegnere o cambiare i lampeggi del LED verde | `kProfileBlinkEnabled`, `kHeartbeatEnabled` in `config.h` |
| aggiungere un tipo di azione | `actions/action.h` (enum), `storage/profile_parser.cpp` (lettura), `actions/executor.cpp` (esecuzione), `actions/describe.cpp`, `schema/profile.schema.json`, test |
| aggiungere un tasto con nome (es. `KP_ENTER`) | `kNamedKeys` in `actions/hid_keys.cpp` |
| aggiungere un codice media | `kMediaCodes` in `actions/hid_keys.cpp` e lo `enum` in `schema/profile.schema.json` |
| aggiungere un layout di tastiera per il testo | `Layout` e tabelle in `actions/layout.cpp`, nome in `storage/settings.cpp`, test in `test/test_executor.cpp` |
| aggiungere un comando seriale | `protocol/protocol.cpp`, SPEC.md §7, test in `test/test_protocol.cpp`, poi `tools/macropad.py` (e `proto` in `version.h` se non è retrocompatibile) |
| aggiungere un'impostazione | `storage/settings.{h,cpp}`, riga in `App::settings_row_text` / `settings_edit`, SPEC.md §4 e §7 |
| aggiungere o modificare una schermata | disegno in LVGL Pro (`ui/`), `Screen` in `app/ui_snapshot.h`, logica in `App::dispatch_*`, dati in `create_*_screen()` di `src/ui/screens.cpp`: passi in `ui/README.md` |
| cambiare colori, font, dimensioni, posizioni | LVGL Pro Editor (`ui/`); i colori dinamici (profilo, standby, timer) li imposta `src/ui/screens.cpp` |
| cambiare l'aspetto di un'icona | `ui/icons.cpp` (e `kIconNames` in `storage/profile.h` + schema per aggiungerne) |
| cambiare i profili predefiniti | file in `profiles/*.json` (vengono incorporati in compilazione) |
| cambiare VID/PID o il nome USB | `hid/usb_descriptors.c` |
| cambiare le risorse di LVGL (memoria, font) | `ui/lv_conf.h` |
| cambiare come il LED del Pico indica il profilo (N lampeggi = profilo N) o spegnerlo | `kProfileBlink*` in `config.h`, logica in `output/led_blinker.h` |
| correggere i colori o l'orientamento del display | `ui/gc9a01.cpp` (`kMadctl0`, comando `0x21`, `kLcdSpiHz` in `config.h`) |

## Convenzioni nel codice

- Commenti in inglese. Ogni file ha in testa `@file` con a cosa serve e dove modificare; ogni funzione pubblica è spiegata nel `.h` (parametri, core, cosa non fare) e le parti non ovvie nel `.cpp` (perché, non solo cosa).
- Niente allocazioni dinamiche (`new`, `malloc`, `std::string`, contenitori STL) nel percorso di input, nel protocollo e nei profili: buffer statici e dimensioni fisse.
- Gli stati di attesa non bloccano mai: si controlla il tempo a ogni giro del ciclo principale (`reached(now, t)`, sicuro al giro del contatore a 32 bit).
- Pin e tempi solo in `config.h`.

## Profili e formato

`schema/profile.schema.json` è la fonte di verità, e `storage/profile_parser.cpp` ne applica le regole. Se cambi uno, cambia l'altro e aggiungi un caso in `test/test_profile_parser.cpp`. `test_profile_parser` controlla anche che tutti i file in `profiles/` siano validi.

Limiti (in `storage/profile.h`): 16 profili, 4 KB per profilo, 24 passi di sequenza e 512 byte di testo per profilo, 10 caratteri per etichetta.

## Memoria flash

```
0x10000000  firmware (UF2)                          ← deve restare sotto il limite
  ...
fine - 512 KB  littlefs (profili e impostazioni)    ← mai toccata da un nuovo UF2
```

La build fallisce (`tools/check_flash_size.py`) se il firmware invade l'area dei dati. Un nuovo `.uf2` non cancella profili e impostazioni.

## Aggiornare il firmware senza BOOTSEL

Tre modi, tutti implementati (SPEC.md §6.4): comando `bootloader` (`python3 tools/macropad.py bootloader` o la web app), apertura della seriale a 1200 baud, oppure encoder premuto mentre colleghi l'USB (controllato in `main()` prima di tutto il resto). Con `kEncoderButtonSelectsProfile = false` e un display c'è anche Settings → Update FW (due click); con `kEncoderButtonSelectsProfile = true` (senza display) il menu non è raggiungibile.

Se il firmware si blocca prima di `main()` il bootloader software non è raggiungibile: serve il tasto BOOTSEL.

## Test

| File | Cosa verifica |
|---|---|
| `test_debounce`, `test_encoder` | filtraggio dei contatti e decodifica della quadratura |
| `test_hid_keys` | nomi dei tasti, combinazioni, `PRIMARY` |
| `test_profile_parser` | validazione con percorso dell'errore, profili in `profiles/` |
| `test_gesture` | tutte le regole dei gesti (SPEC.md §3) |
| `test_executor` | report HID, macro, testo per layout |
| `test_profile_store` | salvataggio, ordine, limiti, ripristino, impostazioni |
| `test_protocol` | ogni comando e gli errori |
| `test_app` | comportamento completo: menu, selettore, Fn, risparmio energetico, cambio profilo, pulsante della manopola, uso senza display |
| `test_led_blinker` | sequenze di lampeggi (anche con il contatore del tempo che riparte da zero) |
| `client_sim` | `tools/macropad.py` contro il simulatore (`sim_serial`) |

Il simulatore `build-test/sim_serial` esegue il vero `App` + `Protocol` su stdin/stdout: utile per provare un client senza scheda (`python3 tools/macropad.py --sim build-test/sim_serial list`).

## VS Code

La cartella `.vscode/` è pronta (estensioni consigliate: clangd, CMake Tools, CodeLLDB):

- **Path e squiggle**: clangd legge `build/compile_commands.json` (firmware, compilatore arm) e `build-test/compile_commands.json` (test sul PC), scelti da `.clangd` in base alla cartella. Si creano con il task **Firmware: configure** e **Tests: configure**; poi, se serve, *clangd: Restart language server*. L'estensione C/C++ di Microsoft va tenuta disattivata (`C_Cpp.intelliSenseEngine`).
- **CMake**: il progetto predefinito di CMake Tools è il firmware (`build/`, `PICO_BOARD=pico`, `PICO_SDK_PATH=~/pico-sdk`); i test hanno i loro task.
- **Task** (Terminal → Run Task): `Cmd+Shift+B` compila il firmware, `Cmd+Shift+T` compila ed esegue i test; ci sono anche copia dell'`.uf2` su `RPI-RP2`, riavvio nel bootloader, formattazione (`clang-format`), simulatore e web app.
- **Stile**: 4 spazi, nessun carattere tab, 120 colonne (`firmware/.clang-format`).
