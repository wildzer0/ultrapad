# CLAUDE.md — Macropad

Macropad USB: 9 tasti MX, encoder EC11 con pulsante, display rotondo GC9A01, Raspberry Pi Pico (RP2040).
Profili configurabili dal pad e da una web app (WebSerial). La specifica completa è in **SPEC.md**: leggila prima di ogni lavoro.

## Struttura del repository
```
firmware/   Pico SDK 2.x + TinyUSB + LVGL 9 + littlefs (C/C++17, CMake); lcd_test/ = firmware di prova solo per il display
webapp/     Vite + TypeScript (pagina statica, WebSerial)
schema/     profile.schema.json, unica fonte di verità per il formato dei profili
profiles/   profili predefiniti (JSON), inclusi nel firmware al build
case/       script Python per l'API di Fusion 360 (case parametrico)
hardware/   schema dei collegamenti, piedinatura, distinta componenti
ui/         progetto LVGL Pro Editor (project.xml, screens/, components/ e il codice C generato `*_gen.c`, da non modificare a mano): è il disegno di tutte le schermate del display; il firmware le crea e riempie i widget per nome (vedi ui/README.md)
tools/      script di supporto (es. client Python per testare il protocollo)
docs/       guide di montaggio e d'uso; manual.md e cheatsheet.md (manuale e promemoria in inglese, mostrati anche nella web app su #manual)
```

## Comandi
```bash
# Firmware (richiede PICO_SDK_PATH)
cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j
# Test unitari della logica pura, eseguiti sul PC
cmake -S firmware/test -B build-test && cmake --build build-test && ctest --test-dir build-test
# Client Python e simulatore (senza scheda)
python3 tools/macropad.py --sim build-test/sim_serial list
# Web app
cd webapp && npm install && npm run dev      # sviluppo
cd webapp && npm run build && npm test       # build e test
```

## Regole
- **SPEC.md è il riferimento.** Se un'implementazione richiede di deviare da formato, protocollo, piedinatura o gesti, aggiorna prima SPEC.md e segnala la modifica.
- **Pin e costanti solo in `firmware/src/config.h`**: nessun numero di GPIO sparso nel codice.
- **Schema condiviso**: firmware e web app validano con `schema/profile.schema.json`. Una modifica allo schema richiede di aggiornare entrambi e i profili in `profiles/`.
- **Protocollo versionato**: ogni modifica al protocollo seriale aumenta `proto` e va fatta insieme su firmware, web app e `tools/`.
- **Display = progetto LVGL Pro (`ui/`)**: layout, colori e font delle schermate si cambiano nell'editor, mai a mano nei file `*_gen.c`; il firmware riempie solo i widget con un `name` (`src/ui/screens.cpp`). Dopo ogni modifica agli XML l'utente rigenera dall'editor (io non posso); `tools/check_ui_names.py` (ctest `ui_names`) controlla il contratto dei nomi.
- **Logica testabile senza hardware**: macchina a stati dei gesti, parser, conversione `PRIMARY`, tabelle dei layout vanno in moduli senza dipendenze dall'SDK, con test unitari.
- **Niente allocazioni dinamiche** nel percorso degli input (scansione → azione → report HID).
- Non posso verificare l'hardware: quando una fase richiede una prova fisica, fermati e scrivi all'utente i passi precisi del test e cosa deve osservare.
- Lo script di Fusion non è eseguibile qui: scrivilo in modo difensivo, con parametri utente nominati e commenti per ogni funzione, e chiedi all'utente l'eventuale messaggio d'errore.

## Convenzioni
- Codice, identificatori e commenti nel codice: **inglese**.
- Documentazione per l'utente (README, docs/), messaggi di commit e comunicazioni: **italiano**.
- **Stile del firmware** (decisione utente, 2026-11-30): rientri di **4 spazi** (il tasto TAB inserisce 4 spazi, mai il carattere tab), nomi **significativi**, mai variabili di una lettera (`a`, `b`, `c`, `i`, `e`, `s`…: `key_index`, `gesture`, `snapshot`…; unica eccezione, le coordinate `x` e `y`), assegnazioni, dichiarazioni e commenti a fine riga **allineati**, 120 colonne. Lo stile è in `firmware/.clang-format`: dopo ogni modifica `clang-format -i` sui file toccati (`src/`, `test/`, `lcd_test/`; esclusi `external/` e `ui/lv_conf.h`).
- Commit piccoli, uno per argomento.
- Si procede per fasi (SPEC.md §10): non iniziare una fase prima che l'utente abbia confermato i criteri di accettazione di quella precedente.

## Stato
Ordine cambiato dall'utente (2026-11-28): si parte dalla Fase 6 (case), prima del firmware.
- [x] Fase 6 — Case: chiusa dall'utente (2026-11-29). Stampato e montato, ritocchi manuali in Fusion a cura dell'utente. Cablaggio fatto a mano secondo `hardware/wiring.md` (fili saldati direttamente nei fori del Pico, niente header).
- [ ] Fase 0 — Prototipo: il firmware completo sostituisce quello di prova; manca la verifica su scheda (`docs/test-hardware.md`)
- [ ] Fase 1 — HID di base: scritta (USB composito, gesti, azioni, macro, layout) e testata sul PC; **da provare su scheda**
  - decisioni (2026-11-29): firmware C/C++17 senza Arduino, jsmn per il JSON; core 0 = pad, core 1 = LCD; bootloader software (comando, 1200 baud, encoder premuto all'avvio); Pico SDK in `~/pico-sdk` (2.1.1)
  - l'utente ha chiesto di proseguire con lo sviluppo senza scheda (2026-11-29): le Fasi 2, 3 e 4 sono state scritte di seguito e restano **non verificate sull'hardware**
- [ ] Fase 2 — Profili e memoria: scritta (littlefs, parser, 5 profili predefiniti, `PRIMARY`, layout us/it-win/it-mac con `@ # [ ] { }`; `~ \ | ` €` non mappati), testata sul PC
- [ ] Fase 3 — Interfaccia del display (**2026-12-03, branch `ui-editor`: LVGL 9.6.0 e disegno di tutte le schermate con LVGL Pro Editor (`ui/`), provato sul pad dall'utente; il vecchio codice `build_*` è stato tolto**): scritta (GC9A01 + LVGL, 6 schermate). Provata (2026-11-29): UI e bus funzionano (immagine dritta con MADCTL 0x48, init confrontata con Adafruit), ma il modulo ha un difetto fisico (fascia morta a destra, righe) confermato da `kLcdSelfTest`; **icone bitmap (bug, star, terminal) da `tools/gen_icons.py`; righe Bright/Dim nascoste senza pin BL (2026-11-30); modulo nuovo arrivato (2026-11-30): `kLcdEnabled = true`, `kEncoderButtonSelectsProfile = false` (gesti completi), `kLcdSpiHz` = 10 MHz; da provare su scheda** (`docs/test-hardware.md` §5). Luminosità non regolabile (modulo senza pin BL). **Modulo montato e funzionante (2026-12-02); rifiniture richieste dall'utente lo stesso giorno, scritte e testate sul PC, da provare su scheda**: testi lunghi di Test/Mappa/Home adattati al riquadro (`make_fit_label`), Mappa rifatta (Fn solo con la pressione lunga, click veloce = menu), `home_timeout_s`, `release_trigger` con anteprima e annullo con la manopola, logo di standby (`kStandbyLogo`), pagina Statistics (`/stats.json`, scritto ogni 10 min)
- [ ] Fase 4 — Protocollo seriale: **`proto` 3** (2026-11-30: tempi dei gesti `long_press_ms`/`hold_ms` e `enc_invert`; 2026-12-02: `home_timeout_s` e `release_trigger`), scritta e testata con `tools/macropad.py` contro il simulatore; da provare su scheda. Facoltativo: `tools/autoswitch.py` (cambio profilo per app in primo piano, testato con app finta)
- [ ] Fase 5 — Web app: **ricostruita da zero (2026-11-29)** con React + Tailwind + shadcn/ui (Radix), Sonner, cmdk, Vaul, NumberFlow; display reintegrato (2026-11-30: icona, colore, click della manopola, Home/rotazione/spegnimento, anteprima; niente luminosità); libreria di 5 profili pronti (`profiles/library/`), tempi dei gesti e verso della manopola, aggiornamento firmware via WebUSB/PICOBOOT (`src/firmware/`, testato solo contro un bootrom simulato), test del trasporto WebSerial con porta finta. Profili con elenco riordinabile, pad 3×3 cliccabile, editor delle azioni, registratore di scorciatoie, barra di salvataggio, ricerca comandi (⌘K), test dal vivo, impostazioni (OS e layout), backup, firmware, demo. Il modello, il protocollo e il pad simulato sono quelli di prima (testati). Test con vitest (logica, protocollo, UI in jsdom); controllo visivo fatto in Chrome con la demo; **mai provata con un pad vero** (WebSerial)
- [ ] Fase 8 — Estensioni (decise 2026-12-02, SPEC §11): 8.1 import/export, 8.2 timer e pomodoro (scritto e testato sul PC, `proto` 4, firmware 1.2.0; da provare su scheda), 8.3 combo e doppio/triplo tocco (scritto e testato sul PC, `proto` 5, firmware 1.3.0; da provare su scheda), 8.4 macro avanzate (ripetizioni, toggle, finché premuto, registratore; scritto e testato sul PC, `proto` 6, firmware 1.4.0; da provare su scheda), 8.5 icone personalizzate (da qualsiasi immagine/SVG/emoji, convertite dal browser; regione di flash dedicata) e colori per tasto (scritto e testato sul PC, provato nel browser, `proto` 7, firmware 1.5.0; da provare su scheda), 8.6 dati dal PC solo dalla web app (niente demone). Rifiniture del 2026-12-02 (`proto` 8, firmware 1.6.0): pressione lunga = azzera il timer, il timer tiene acceso lo schermo e riporta alla pagina Timer, screensaver e colori del timer configurabili, voce Profiles nel menu. 8.1 scritta e testata sul PC (dialoghi di esportazione e importazione con anteprima, link `#share=`); le altre non iniziate
- [ ] Fase 9 — Piano UX (**2026-12-04**, scritto e testato sul PC, **da provare su scheda**, `proto` 11, firmware 1.9.0, poi 1.10.0, `proto` 12): una sola Home (icona, nome, pallini dei profili), la mappa è il **peek** a manopola tenuta (≥ 500 ms) con il nome del profilo, il menu si apre dal selettore (premi + ruota fino all'ingranaggio), pressione lunga = indietro fuori dalla Home; tolto `home` dal protocollo; web app con impostazioni Base/Avanzate, doppio/triplo su richiesta, etichetta della manopola e avviso sui colori simili; profili predefiniti e libreria senza "profilo successivo" sul tasto 9 e con colori distinti. Rifiniture (stesso giorno): tolta la voce Profiles dal menu (5 voci; **richiede di rigenerare `ui/` dall'editor**), sul Timer in corso la rotazione è ignorata e si esce con premi + ruota, legenda stampabile dei tasti dalla web app (menu del profilo); **1.10.0 / `proto` 12**: peek con la mappa normale (Fn solo premendo un tasto, soglia 500 ms), tolti luminosità/attenuazione, lo stato Dim, la modalità `kEncoderButtonSelectsProfile` e la voce Map del menu (4 voci: **richiede di rigenerare `ui/`**), Fn/doppio/triplo come azioni avanzate e scelte rapide nell'editor della web app; **1.12.0 / `proto` 13**: nomi opzionali per le azioni lunga/doppio/triplo/Fn (`*_label`), mostrati nel dettaglio del peek, nel Test e nella riga sotto la mappa; **1.13.0 / `proto` 14**: impostazione unica `message_ms` (durata dei messaggi sul display, predefinita 2 s) per etichetta del tasto, dettaglio del peek e riga sotto la mappa; la web app aggiorna un profilo già sul pad invece di duplicarlo; **1.14.0 / `proto` 15**: il trigger press/release è un campo del profilo (`trigger`), non più un'impostazione globale; **1.14.2** (nessun cambio di `proto`, **provata dall'utente su scheda**): dopo lo standby del Mac, dietro un hub, il resume USB andava perso e `tud_suspended()` restava a 1 (logo di standby, tasti morti fino al power reset); `UsbHidSink::pump()` ora controlla il contatore di frame (`usb_hw->sof_rd`) e inietta `DCD_EVENT_RESUME`, limita il wake-up remoto a uno ogni 500 ms e scarta i report in coda da più di 3 s
- [ ] Fase 7 — Rifinitura
