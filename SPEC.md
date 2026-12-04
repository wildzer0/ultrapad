# Macropad 3×3 + encoder + display rotondo — Specifica di progetto

> Documento di riferimento per lo sviluppo. Ogni modifica a formati, protocollo o piedinatura va riportata qui.

## 1. Obiettivo

Macropad USB portatile con 9 tasti meccanici, un encoder con pulsante e un display rotondo GC9A01, pensato per:
- scorciatoie e macro, organizzate in **profili** selezionabili direttamente dal pad;
- controllo del debug in **VS Code** ed **Eclipse** tramite profili dedicati;
- configurazione da una **web app** nel browser (WebSerial), senza installare nulla sul PC;
- funzionamento su **Windows e macOS** (prioritari) e Linux.

Principi: interfaccia del display minimale, nessun driver da installare, nessun software residente sul PC, oggetto compatto e trasportabile.

### Fuori ambito (per ora)
- Cambio automatico del profilo in base all'app attiva **dentro il pad o la web app** (nessun software residente obbligatorio). Esiste uno strumento facoltativo, `tools/autoswitch.py`, per chi lo vuole: guarda l'app in primo piano e manda `activate` al pad
- Programma residente sul PC / estensione per VS Code
- LED, Wi-Fi, Bluetooth, bottoni extra

---

## 2. Hardware

### 2.1 Distinta componenti

| Q.tà | Componente | Note |
|---|---|---|
| 1 | Raspberry Pi Pico (RP2040) | micro-USB. Compatibile anche Pico 2 (RP2350) |
| 1 | Display GC9A01 1,28" 240×240 SPI | modulo rotondo: PCB Ø37,8 × 1,5 mm, lunghezza totale 45,6 mm, pannello Ø35,6, spessore totale 3,5 mm; header a 7 pin su un'appendice larga 22,8 mm. Visto dal lato schermo con l'appendice in basso: 2 fori Ø2 mm, il sinistro a 1,7 mm dal bordo sinistro, interasse 19,2 mm (17,2 tra i bordi dei fori), centri a 6 mm dal bordo inferiore |
| 9 | Switch meccanici MX-compatibili | Glorious Mako, altezza totale con keycap sopra la piastra 14 mm |
| 1 | Encoder EC11 con pulsante | usato come **modulo KY-040** (EC11 su PCB 26 × 19 × 1,5 mm con header a 5 pin GND/+/SW/DT/CLK, sporgenza 4,6 mm). Corpo alto 6,2 mm sopra il PCB, 12 × 12 mm; albero 19,5 mm e filetto M7 di 5,5 mm misurati dal piano superiore del corpo |
| 1 | Manopola | Ø14,4 × 16,8 mm (misurata) |
| n | Magneti al neodimio 4×2 mm | decisione 2026-11-28: l'utente ha solo magneti 4×2 (molti pezzi), quindi ne servono più di 8: ~2 per angolo (quantità da fissare in 6b); stesse sedi su base e coperchio, attenzione alla polarità |
| 4 | Viti M3 | chiusura base/piastra. Decisione 2026-11-28: l'utente non ha inserti in ottone, quindi le viti vanno **direttamente nella plastica** (fori guida ~Ø2,6 mm in colonnine robuste); in alternativa dado M3 incassato, se disponibile. Lunghezza e testa delle viti da confermare |
| 4 | Piedini in gomma | sotto la base |
| 1 | Cavo micro-USB corto (20–30 cm) | riposto nel coperchio |
| — | Filo sottile (AWG 26–28), millefori opzionale | cablaggio diretto |
| 2 | Condensatori 10 nF (opzionali) | debounce hardware su A/B dell'encoder |

### 2.2 Cablaggio

Ogni tasto ha il suo GPIO, senza matrice e senza diodi. Tasti e pulsante dell'encoder collegano il GPIO a **GND**, con le **pull-up interne** attive. Il comune (C) dell'encoder va a GND.

### 2.3 Piedinatura (Pico)

| Funzione | GPIO | Note |
|---|---|---|
| K1 (riga 1, col 1) | GP2 | |
| K2 | GP1 | |
| K3 | GP0 | |
| K4 | GP5 | |
| K5 | GP4 | |
| K6 | GP3 | |
| K7 | GP14 | |
| K8 | GP7 | |
| K9 (riga 3, col 3) | GP6 | |
| LCD DC | GP8 | |
| LCD CS | GP9 | SPI1 CSn |
| LCD SCK | GP10 | SPI1 SCK |
| LCD MOSI (DIN) | GP11 | SPI1 TX |
| LCD RST | GP12 | |
| LCD BL | GP13 | PWM per la luminosità; **non collegato**: il modulo a 7 pin non ha il pin BL (`kLcdHasBacklightPin = false`) |
| Encoder A | GP20 | |
| Encoder B | GP21 | |
| Encoder SW | GP22 | |
| LCD VCC | 3V3 (pin 36) | |
| GND | GND | |

Liberi per usi futuri: GP15–GP19, GP26–GP28.

La numerazione dei tasti va da sinistra a destra e dall'alto in basso, guardando il pad dal lato dell'utente:
```
K1 K2 K3
K4 K5 K6
K7 K8 K9
```

---

## 3. Interazione

### 3.1 Gesti dell'encoder (non ci sono bottoni extra)

| Gesto | Effetto |
|---|---|
| Rotazione | Azione del profilo (`encoder.cw` / `encoder.ccw`) |
| Click (rilascio < 600 ms, senza rotazione) | Azione del profilo (`encoder.click`) |
| **Premi + ruota** | Apre il **selettore**: un anello con i profili e, **ultima posizione, la voce Menu** (icona ingranaggio); al rilascio conferma il profilo scelto o apre il menu. Identico su ogni stile di Home (2026-12-04, **deviazione**: prima sulla Home a mappa apriva direttamente il menu) |
| **Tenuta lunga** (≥ 500 ms, senza rotazione) | **Peek** sulla Home (2026-12-04, **deviazione**: prima la pressione lunga apriva il menu): al posto della Home compare la mappa dei tasti finché la manopola resta premuta; la mappa mostra le etichette dei tasti (riga sotto: *press a key: details*); **premendo un tasto** (2026-12-04) compare il **dettaglio del tasto** al posto della mappa: `K5 nome` e una riga per ogni azione che ha (*tap*, *hold*, *x2*, *x3*, *fn*, *+Kn* se è in una combinazione), per `message_ms` (predefinito 2 s) dopo il rilascio o finché il tasto è giù; l'azione **Fn** del tasto, se c'è, parte come sempre (con i profili predefiniti non ce ne sono: premere un tasto serve solo a leggerlo); in questo stato un click della manopola non parte (la soglia della Home è `kFnShowMs`, non `long_press_ms`); al rilascio non succede nulla e torna la Home. Fuori dalla Home la pressione lunga (≥ `long_press_ms`) resta "indietro" |
| **Encoder premuto + tasto Kn** | Azione **Fn** del tasto (secondo livello) |

Regole per evitare ambiguità (macchina a stati, da coprire con test unitari):
- Se durante la pressione si ruota l'encoder, il click e la pressione lunga vengono annullati.
- Se durante la pressione si preme un tasto, il click e la pressione lunga vengono annullati e si esegue l'azione Fn del tasto.
- Il click si esegue al rilascio: niente doppio click, per non introdurre ritardi.
- Le soglie (600 ms, debounce) sono costanti configurabili in `config.h`.
- **Senza display** (`kLcdEnabled = false`): il menu non si apre (sarebbe invisibile); il selettore profili funziona e il LED della scheda lampeggia N volte per il profilo evidenziato (profilo N), anche durante la selezione (`kProfileBlinkEnabled`). In alternativa si può assegnare a due tasti l'azione `profile` (precedente/successivo). La vecchia modalità "il pulsante cambia profilo" (`kEncoderButtonSelectsProfile`) è stata tolta il 2026-12-04.

### 3.2 Tasti
- **Tocco**: esegue `tap`.
- **Pressione lunga** (≥ 400 ms, opzionale): se il tasto ha `hold`, esegue `hold` invece di `tap`. Se `hold` non è definito, `tap` parte subito alla pressione, senza attese.
- **Doppio e triplo tocco** (2026-12-02, `tap2` e `tap3`, opzionali): i tocchi veloci vengono contati; l'azione dell'ultimo tocco parte come impulso breve quando il conteggio raggiunge il massimo definito o passano `tap_ms` (predefinito 200 ms) senza un altro tocco. **Conseguenza**: un tasto con `tap2`/`tap3` ritarda il tocco singolo di `tap_ms` e non lo tiene premuto; i tasti senza `tap2`/`tap3` non cambiano. Con `tap3` ma non `tap2`, il doppio tocco non fa nulla. Si combina con `hold`: la pressione lunga resta la pressione lunga, i tocchi veloci contano come tocchi.
- **Combinazioni** (`combos` del profilo, fino a 6): due tasti premuti entro `combo_ms` (predefinito 50 ms) eseguono **un'unica azione** al posto delle loro; resta premuta finché si tiene premuto uno dei due. **Conseguenza**: i tasti che appartengono a una combinazione aspettano fino a `combo_ms` il compagno prima di agire (gli altri tasti non cambiano); un tasto già premuto da più di `combo_ms` non forma una combinazione. Il livello Fn della manopola ha la precedenza. Con `trigger: release` la combinazione mostra l'anteprima ("K2 + K3") e si annulla con la manopola; i doppi/tripli tocchi partono invece a impulso, senza anteprima.
- **Macro ripetute** (`seq` con `repeat` o `loop`, 2026-12-02): un ciclo senza fine propria non deve poter bloccare il pad, quindi lo ferma: la **pressione della manopola** (qualunque), un **cambio o un ricaricamento del profilo** (anche dal salvataggio nella web app), il test remoto e la sospensione dell'USB; un `toggle` si ferma anche premendo di nuovo lo stesso tasto. Con `trigger: release` e con il doppio/triplo tocco l'azione è un impulso: `held` gira **una volta sola**, `toggle` funziona (l'impulso successivo lo ferma), `repeat` funziona. Una macro alla volta (come prima): un altro tasto premuto mentre una macro gira viene ignorato.
- Debounce software di 5 ms.
- Per le azioni `keys`, i tasti restano premuti finché si tiene premuto lo switch fisico. Così Shift+F11 tenuto premuto si comporta come sulla tastiera vera.

### 3.3 Accensione e riposo
- Display attenuato dopo 30 s di inattività e spento dopo 2 min (valori configurabili). **Il modulo non ha il pin BL, quindi non si spegne davvero**: con `kStandbyLogo` (predefinito se manca il pin BL) lo "spegnimento" disegna uno **screensaver** molto scuro e lascia il pannello acceso. **Personalizzabile** (`proto` 8): `standby` = `logo` (i 9 tasti con la manopola al centro e un testo, predefinito `ULTRAPAD`), `icon` (un'icona, anche personalizzata; vuota = quella del profilo), `text` (un testo di al massimo 12 caratteri ASCII) o `blank` (nero); `standby_color` disegnato all'`standby_level` percento (5–60, predefinito 15) per non abbagliare. **Con un timer in corso (o la scritta "Time!" non ancora tolta) lo screensaver non entra**: il display resta acceso e, dopo `home_timeout_s` di inattività, torna alla **pagina Timer** invece che alla Home; con il timer in pausa vale la regola normale. Con un pin BL lo schermo si spegne davvero e il logo non serve.
- Qualsiasi input riaccende il display, e l'azione viene comunque eseguita.
- Se il PC sospende l'USB, il display si spegne.

---

## 4. Interfaccia del display (240×240, rotondo)

Vincoli: l'area utile per il testo è il quadrato inscritto, circa 170×170 px. Il bordo circolare si usa per anelli e archi. Gli stili sono minimali: sfondo nero, un colore d'accento per profilo, un solo font in due misure.

| Schermata | Contenuto | Come si entra / esce |
|---|---|---|
| **Home** | Icona e nome del profilo al centro; anello sul bordo nel colore del profilo; piccolo arco che mostra la funzione dell'encoder (es. "Step"). **Un solo stile** (dal 2026-12-04, `proto` 11): icona, nome, funzione della manopola e **pallini dei profili** (uno per profilo, quello attivo più grande e nel colore del profilo); l'anello resta nel colore del profilo anche con un timer. La mappa dei tasti non è più una Home: è il **peek** a manopola tenuta, con il nome del profilo in alto. Sulla mappa un tasto premuto si illumina (colore del profilo) per ~250 ms dopo il rilascio; con la manopola tenuta ≥ 500 ms mostra la mappa (e, premendo un tasto, il suo dettaglio) finché resta premuta: su questo stile la pressione lunga **non apre il menu** (il motore dei gesti resta nello stato "tenuta lunga": un tasto è ancora Fn, il rilascio non fa niente); dal 2026-12-04 questo vale per **tutti gli stili di Home** (la mappa compare come *peek* a manopola tenuta anche con icona/nome) e il **menu si apre dal selettore** (premi + ruota fino alla voce ingranaggio); col trigger al rilascio il tasto tenuto ha il bordo e la riga sotto dice cosa farà con il gesto (*F10*, *x2 F10*, *hold Pause*, *combo …*; un solo rigo, più piccolo e poi con "..." se non ci sta) e lo tiene 1,5 s dopo l'esecuzione; piccoli segni nell'angolo della cella (`H` lunga, `2` doppio, `3` triplo, `+` combinazione) indicano le altre azioni del tasto, anche sulla voce **Map** del menu, girando la manopola diventa rosso (*not sent*); l'anteprima a tutto schermo degli altri stili non c'è. La voce **Map** del menu resta il promemoria, che non esegue nulla | predefinita |
| **Conferma azione** | Per `message_ms`: il nome del tasto per un tocco semplice; per lunga, doppio, triplo e Fn il gesto e cosa esegue ("x2 Circle", "hold Rect"), così un doppio tocco non sembra un tocco singolo (1.14.1) | automatica a ogni azione |
| **Selettore profili** | Profili disposti su un anello, quello selezionato ingrandito al centro; **ultima posizione = Menu** (ingranaggio), solo quando si apre con premi + ruota | premi + ruota; esce al rilascio |
| **Menu** | Voci: Test · Timer · Settings · Exit (testi in inglese; dal 2026-12-04 non ci sono più *Profiles*, che è il selettore, né *Map*, che è il peek); si apre su Test | dal selettore (premi + ruota fino all'ingranaggio, rilascia); ruota per scegliere, click per entrare, pressione lunga per tornare indietro |
| **Test** | Premendo un tasto o ruotando l'encoder, mostra etichetta e azione **senza inviarla** al PC (es. "K5 · Step Over · F10"). I testi lunghi si rimpiccioliscono e vanno a capo (stesso criterio della Mappa) | da menu; pressione lunga per uscire |
| **Timer** | Orologio grande dentro un anello che si svuota. Da fermo la manopola sceglie il timer: **Pomodoro** (25 min di lavoro, 5 di pausa, pausa lunga di 15 dopo 4 cicli: `cfg::kPomodoro*`) oppure un conto alla rovescia (1, 2, 3, 5, 10, 15, 20, 25, 30, 45, 60, 90 min) **o uno dei timer personalizzati** (`timer_presets`, `proto` 9: fino a 6 durate di 5 s–12 h scelte nella web app, es. 4:00; entrano nella lista in ordine di durata, i doppioni con quelli di serie si fondono; se se ne cancella uno selezionato la lista riparte dal Pomodoro). **Click** = avvia / pausa / riprendi; con il timer in pausa **girare la manopola lo azzera**; con il timer in corso la rotazione è ignorata (niente azzeramenti per sbaglio). **Pressione lunga** = **azzera** il timer (a timer fermo torna al menu); con il timer in corso la rotazione è ignorata; si esce dalla pagina con **premi + ruota** (selettore: rilasciando si torna alla Home, il timer continua). I **tasti funzionano** anche sulla pagina Timer | da menu, o con un tasto (azione `timer`) |
| **Impostazioni** | Sistema operativo (Win/Mac/Linux), layout della tastiera del PC, spegnimento (screensaver), rotazione, **Messages** (durata dei messaggi, 0,5–5 s), **Auto home** (timeout di ritorno alla Home), **Statistics**, aggiornamento firmware, info firmware | da menu |
| **Statistiche** | 3 pagine (si gira l'encoder): **Time** (sessione corrente, tempo totale acceso, accensioni, tempo di standby), **Usage** (pressioni dei tasti, tasto più usato, scatti e click della manopola, cambi di profilo), **Keys** (mappa di calore dei 9 tasti) | da Impostazioni → Statistics; click o pressione lunga per tornare |
| **Anteprima (trigger al rilascio)** | Con `trigger: release` nel profilo, mentre un tasto è premuto la Home è sostituita da etichetta e azione del tasto ("RELEASE TO SEND"); si **annulla ruotando la manopola** ("NOT SENT"); l'azione parte solo al rilascio | automatica |
| **Standby** | Logo scuro (vedi §3.3) | automatica dopo il tempo di spegnimento o con l'USB sospeso |
| **Connesso** | Indicatore discreto quando la web app è collegata | automatica |

**Timer e pomodoro** (2026-12-02, `proto` 4): il tempo corre sul pad (orologio interno, `time_us_64`), anche a PC bloccato. Se un timer è attivo, la **Home** mostra un arco sul bordo che si accorcia (rosso a tempo scaduto, verde nelle pause) e il tempo restante in basso. Il pomodoro passa da solo alla fase successiva; un conto alla rovescia finito mostra "Time!" (anello rosso) e il toast "Time!". Quando una fase finisce il display si **risveglia** (anche dallo standby). **Qualsiasi input** (tasto o manopola) toglie l'avviso di fine, e l'azione che ha causato l'input viene comunque eseguita (il click della manopola che lo toglie non avvia un nuovo timer); senza reazione l'avviso scompare dopo 2 minuti. Il timer non è salvato: uno spegnimento lo azzera. **Colori configurabili** (`timer_work`, `timer_rest`, `timer_done`; vuoto = predefinito: colore del profilo, verde, rosso).

Etichette: massimo 10 caratteri (la mappa mostra tutti i 10 con il font più piccolo, 10 px). Icone: set fisso incluso nel firmware, 19 nomi (`keyboard, bug, play, pause, step-over, step-into, step-out, stop, breakpoint, media, window, code, home, settings, edit, copy, star, volume, terminal`), disegnati con i simboli LVGL (`firmware/src/ui/icons.cpp`), tranne `bug`, `star` e `terminal` che LVGL non ha: sono bitmap 48×48 (maschere di trasparenza, colorate con il colore del profilo) generate da `tools/gen_icons.py` per firmware e web app insieme (`icon_bitmaps.cpp`, `iconBitmaps.ts`). **Icone personalizzate** (2026-12-02, `proto` 7): oltre alle 19 incorporate, profili e tasti possono usare icone caricate dall'utente (`icon: \"custom:<id>\"`, id di 1–12 caratteri `a-z 0-9 - _`). La web app le crea da PNG, JPEG, WebP, **SVG**, emoji o testo (zoom, spostamento, anteprima sul display) e le converte in bitmap fino a 48×48: **`mask`** (un byte di alfa per pixel, disegnata nel colore del tasto/profilo) o **`color`** (RGB565 little endian per ogni pixel, poi un byte di alfa: formato RGB565A8 di LVGL; circa 2,3 KB la mask, 6,9 KB la color). Stanno in una **regione di flash dedicata** (32 slot da 8 KB = 256 KB, subito sotto littlefs: `[ firmware | libero | icone | littlefs ]`, controllata da `tools/check_flash_size.py`), non nel file system: il core del display le legge direttamente dalla flash (XIP) senza copie né accesso al file system; le scritture usano lo stesso blocco del core 1 di littlefs e l'intestazione dello slot si scrive per ultima, quindi un'interruzione di corrente non lascia mai mezza icona (la sostituzione scrive il nuovo slot prima di invalidare il vecchio). Un'icona mancante ricade sulla tastiera. Un tasto può avere anche `icon` e `color` propri: sulla **Mappa** la cella mostra l'icona (22 px) sopra l'etichetta e si tinge del colore. Il firmware non disegna grafica vettoriale: l'SVG è rasterizzato dal browser. Aggiornare il firmware non cancella le icone; il ripristino di fabbrica dei profili nemmeno.

**Ritorno alla Home** (2026-12-02): qualunque schermata diversa dalla Home torna da sola alla Home dopo `home_timeout_s` secondi senza input (predefinito 30, 0 = mai; non scatta mentre l'encoder è premuto).

**Trigger al rilascio** (2026-12-02; dal 2026-12-04, `proto` 15, è un campo **del profilo**, `"trigger": "press"|"release"`, predefinito `press`: non è più un'impostazione globale): premendo un tasto il display mostra cosa farebbe e l'azione parte solo quando il tasto viene rilasciato; ruotando la manopola mentre il tasto è premuto l'azione viene annullata (rotazione e tasto non fanno nulla). Vale per `tap`, `hold` (l'anteprima passa da tap a hold dopo `hold_ms`) e Fn. Conseguenza: l'azione è un impulso (pressione e rilascio rapidi), quindi un tasto tenuto premuto non resta premuto sul PC come avviene col trigger alla pressione. L'azione della manopola (rotazione, click) non cambia.

**Statistiche** (2026-12-02): `/stats.json` nel file system del pad (accensioni, secondi di accensione, pressioni per tasto, scatti e click della manopola, cambi di profilo). Scritto al massimo ogni 10 minuti e mai durante una macro (le scritture in flash fermano il core LCD e consumano cicli di cancellazione); un'interruzione di corrente fa perdere al più gli ultimi minuti. Non passano dal protocollo seriale (non servono alla web app).

Personalizzazione dal pad e dalla web app: per profilo nome, icona, colore ed etichetta dell'encoder; globali OS, layout, spegnimento (screensaver), rotazione (0/180), tempo della pressione lunga (manopola e tasti) e verso di rotazione (`proto` 2), timeout di ritorno alla Home e trigger al rilascio (`proto` 3); azione `timer` e schermata Timer (`proto` 4); doppio/triplo tocco, combinazioni, `combo_ms` e `tap_ms` (`proto` 5); `repeat` e `loop` delle sequenze e limiti più larghi (`proto` 6); icone personalizzate, `icon` e `color` per tasto e comandi `icon_*` (`proto` 7); screensaver e colori del timer configurabili, voce Profiles nel menu (`proto` 8); timer personalizzati (`proto` 9); stile di Home `map` (`proto` 10); **`proto` 11** (2026-12-04): una sola Home, tolto `home` da `get_settings`/`set_settings` (un client vecchio che lo manda non è un errore, viene ignorato), `long_press_ms` vale fuori dalla Home (“indietro”); **`proto` 15** (2026-12-04): `release_trigger` passa dalle impostazioni al profilo (`trigger`: `press`|`release`; un client vecchio che manda `release_trigger` non causa errori, il valore è ignorato; sul pad sparisce la riga Trigger di Settings); **`proto` 14** (2026-12-04): `message_ms`, un'unica impostazione per la durata dei messaggi (prima costanti: 1 s, 2,5 s e 1,5 s); **`proto` 13** (2026-12-04): nomi opzionali per le azioni lunga, doppio, triplo e Fn (`hold_label`, `tap2_label`, `tap3_label`, `fn_label`); **`proto` 12** (2026-12-04): tolti `brightness` e `dim_s` (il modulo non ha il pin BL: non avevano effetto; ignorati se un client li manda), niente stato "Dim", tolta la schermata Map dal menu.

> La web app (§8) espone nome, icona, colore, azioni di tasti e manopola (rotazione e click), OS, layout, rotazione e spegnimento del display, tempi dei gesti e verso della rotazione, con un'anteprima. **Luminosità e attenuazione non esistono più** (`proto` 12): il modulo non ha il pin BL; con un pin BL la luminosità è fissa (`cfg::kLcdBrightness`).

---

## 5. Profili

### 5.1 Memorizzazione
- File JSON nella flash (LittleFS), uno per profilo: `/profiles/<id>.json`.
- `/settings.json` contiene impostazioni globali e ordine dei profili.
- Massimo **16 profili** e **4 KB** per profilo.
- Lo schema JSON in `schema/profile.schema.json` è l'**unica fonte di verità**: lo usano sia la validazione del firmware sia la web app.

### 5.2 Formato del profilo
```json
{
  "id": "vscode-debug",
  "name": "VS Debug",
  "icon": "bug",
  "color": "#E5534B",
  "keys": [
    { "label": "Continue", "tap": { "type": "keys", "keys": "F5" } },
    { "label": "Over",     "tap": { "type": "keys", "keys": "F10" } },
    { "label": "Into",     "tap": { "type": "keys", "keys": "F11" } },
    { "label": "Out",      "tap": { "type": "keys", "keys": "SHIFT+F11" } },
    { "label": "Stop",     "tap": { "type": "keys", "keys": "SHIFT+F5" },
                           "hold": { "type": "keys", "keys": "PRIMARY+SHIFT+F5" } },
    { "label": "BP",       "tap": { "type": "keys", "keys": "F9" } },
    { "label": "Palette",  "tap": { "type": "keys", "keys": "PRIMARY+SHIFT+P" } },
    { "label": "Debug",    "tap": { "type": "keys", "keys": "PRIMARY+SHIFT+D" } },
    { "label": "Term",     "tap": { "type": "keys", "keys": "CTRL+GRAVE" },
                           "fn":  { "type": "profile", "target": "next" } }
  ],
  "combos": [
    { "keys": [5, 6], "action": { "type": "media", "code": "MUTE" } }
  ],
  "encoder": {
    "label": "Step",
    "cw":    { "type": "keys", "keys": "F10" },
    "ccw":   { "type": "keys", "keys": "SHIFT+F11" },
    "click": { "type": "keys", "keys": "F11" }
  }
}
```
- `keys` contiene sempre 9 elementi, nell'ordine K1…K9.
- Per ogni tasto: `label` è obbligatoria; `icon` (nome o `custom:<id>`) e `color` (`#RRGGBB`) sono opzionali (§4, Mappa); `tap`, `tap2`, `tap3`, `hold` e `fn` sono opzionali (`tap2` e `tap3` sono il doppio e il triplo tocco, §3.2). **Nomi delle azioni** (`proto` 13): `hold_label`, `tap2_label`, `tap3_label` e `fn_label` (opzionali, max 10 caratteri) danno un nome all'azione corrispondente; il pad lo mostra al posto della descrizione automatica ("hold Rect" invece di "hold R") nel dettaglio del peek, nella schermata Test e nella riga sotto la mappa. Il tocco semplice si chiama come il tasto (`label`).
- `combos` (opzionale, massimo 6): `{ "keys": [a, b], "action": {…} }` con **numeri di tasto 1–9** (come K1…K9), due tasti diversi, ogni coppia una sola volta (anche invertita).

### 5.3 Tipi di azione

| `type` | Campi | Descrizione |
|---|---|---|
| `keys` | `keys` | Combinazione, es. `PRIMARY+SHIFT+P`. Modificatori: `CTRL`, `SHIFT`, `ALT`, `GUI`, `PRIMARY`. Nomi dei tasti secondo gli HID usage (`A`…`Z`, `0`…`9`, `F1`…`F24`, `ENTER`, `ESC`, `TAB`, `SPACE`, `GRAVE`, `MINUS`, `UP`…) |
| `text` | `text` | Scrive un testo, con conversione in base al layout del PC (§5.4) |
| `seq` | `steps[]`, `repeat`, `loop` | Sequenza di azioni, con passi `{ "type": "delay", "ms": 100 }` (fino a 24 passi). **Ripetizione** (facoltativa ed esclusiva): `repeat` (1–255) la esegue N volte; `loop: "held"` la ripete **finché il tasto è premuto** (si ferma al rilascio, anche dentro un giro); `loop: "toggle"` la avvia e la **ferma con una nuova pressione dello stesso tasto**. Tra un giro e l'altro passano 20 ms (`cfg::kLoopGapMs`). Vedi sotto per le protezioni |
| `media` | `code` | Consumer control: `VOL_UP`, `VOL_DOWN`, `MUTE`, `PLAY_PAUSE`, `NEXT`, `PREV`, `BRIGHT_UP`, `BRIGHT_DOWN` |
| `mouse` | `scroll` / `hscroll` / `click` | Scroll verticale e orizzontale, click |
| `profile` | `target` | `next`, `prev` oppure l'`id` di un profilo |
| `timer` | `op`, `mode`, `seconds` | Comanda il timer del pad (§4). `op`: `toggle` (avvia / pausa / riprendi), `start` (avvia, o riprende se in pausa e senza parametri), `pause`, `reset`. Facoltativi ed esclusivi: `mode: "pomodoro"` oppure `seconds` (1–43200, conto alla rovescia); senza nessuno dei due usa il timer scelto sul pad (predefinito: Pomodoro). Con parametri espliciti `start` riparte sempre da capo. Ammessa anche dentro `seq` |
| `none` | — | Nessuna azione |

### 5.4 Differenze tra sistemi operativi e layout
- **`PRIMARY`** diventa `CTRL` se l'impostazione `os` è `win` o `linux`, e `GUI` (Cmd) se è `mac`. È ciò che rende i profili portabili tra sistemi.
- Le azioni `keys` inviano **codici fisici** (HID usage), indipendenti dal layout. L'editor della web app li registra con `KeyboardEvent.code`.
- Le azioni `text` dipendono dal layout del PC: l'impostazione `host_layout` sceglie la tabella di conversione. Da supportare almeno `us`, `it-win` e `it-mac`. Su `it-mac` sono mappati `@ # [ ] { }` (Option sui tasti `ò à è +`); `~ \ | ` €` non lo sono finché non verificati su un Mac (un carattere non mappato viene saltato, uno mappato male verrebbe scritto sbagliato).

### 5.5 Profili predefiniti (in `profiles/`)
1. **VS Code Debug** (sopra)
2. **Eclipse Debug**: Resume F8, Step Over F6, Step Into F5, Step Return F7, Terminate `PRIMARY+F2`, Toggle Breakpoint `PRIMARY+SHIFT+B`, Debug Last `F11`, Run Last `PRIMARY+F11`, Skip All Breakpoints (solo etichetta, da assegnare). Encoder: Step Over / Step Return / Step Into.
3. **Media**: play/pausa, traccia precedente/successiva, muto; encoder per il volume.
4. **Finestre e desktop**: cambio desktop, schermata, mostra desktop, tutti con `PRIMARY` dove serve.
5. **Editing**: copia, incolla, annulla, ripeti, cerca, salva, commenta riga, multi-cursore.

> Nota su macOS: di default F11 = "Mostra Scrivania" e altri tasti F possono essere intercettati dal sistema. Il README deve spiegare come disattivare queste scorciatoie in *Impostazioni di Sistema → Tastiera → Abbreviazioni*.

---

## 6. Firmware

### 6.1 Strumenti
- **Pico SDK 2.x** (C/C++17), CMake, TinyUSB (incluso nell'SDK)
- **LVGL 9.6** per l'interfaccia, con driver GC9A01 via SPI + DMA e buffer parziali (1/10 dello schermo, doppio buffer). L'aspetto delle schermate si disegna con **LVGL Pro Editor** nel progetto `ui/` (XML + codice C generato, decisione del 2026-12-03): il firmware crea le schermate con le funzioni generate e riempie solo i widget con un `name` (contratto controllato da `tools/check_ui_names.py`); vedi `ui/README.md`
- **littlefs** in un'area dedicata della flash (es. 512 KB)
- Parser JSON: **jsmn** (tokenizer in un header, senza allocazioni dinamiche) con un piccolo livello di accesso e un serializzatore minimo scritti nel progetto
- **Nessuna dipendenza da Arduino**: né il core né `Arduino.h`. C++17 senza eccezioni né RTTI (`-fno-exceptions -fno-rtti`)
- Target: `rp2040` (Pico); il build per `rp2350` (Pico 2) deve funzionare senza modifiche al codice

### 6.2 USB composito
- **HID** con report ID: tastiera (6KRO, abbondante per scorciatoie e macro), consumer control, mouse (scroll e click)
- **CDC** (porta seriale) per la web app
- VID/PID per uso personale: **0x1209 / 0x0001** (coppia di test condivisa di pid.codes); non in vendita. Report ID: 1 tastiera, 2 consumer, 3 mouse
- Nome del prodotto: "Macropad" (configurabile)

### 6.3 Moduli
```
firmware/
  src/
    main.cpp            avvio e ciclo del core 0 (collega i moduli)
    app/                App: gesti → azioni, menu, selettore, test, impostazioni, stato UI (puro, testato)
    input/              debounce, decodifica encoder, macchina a stati dei gesti, lettura GPIO
    actions/            esecutore delle azioni, tabelle HID, layout dei testi, descrizioni
    hid/                descrittori USB, invio dei report, trasporto CDC
    storage/            littlefs, profili, impostazioni, parser JSON e validazione (jsmn)
    protocol/           comandi CDC (§7) ed eventi
    ui/                 core LCD: driver GC9A01, LVGL, riempimento delle schermate, icone (il disegno è nel progetto ../ui)
    config.h            pin e costanti (unica posizione)
    version.h           versione del firmware e del protocollo
  test/                 test unitari e simulatore, eseguiti sul PC
```
- La logica pura (gesti, parsing, conversione dei modificatori, layout) non dipende dall'hardware ed è **testabile sul PC** con CMake.
- Nessuna allocazione dinamica nel percorso caldo degli input.
- Latenza dalla pressione all'invio del report: < 10 ms.

**Due core (decisione 2026-11-29)**
- **Core 0 (pad)**: TinyUSB, scansione di tasti ed encoder, gesti, azioni, report HID, protocollo CDC, littlefs. Niente LVGL.
- **Core 1 (LCD)**: LVGL, driver GC9A01 (SPI1 + DMA), retroilluminazione, attenuazione e spegnimento.
- Tutta la logica dell'interfaccia (menu, selettore, impostazioni) sta nel core 0 (`app/`); il core 1 legge solo una copia coerente di `UiSnapshot` (seqlock) e disegna.
- Comunicazione solo con code SPSC a dimensione fissa (eventi UI da core 0 a core 1, scelte dei menu in senso inverso) e uno snapshot del profilo attivo copiato al cambio profilo. Il core 1 non tocca né littlefs né l'USB.
- Le scritture in flash passano da `flash_safe_execute`, che sospende il core 1; il codice dell'ISR USB e del percorso HID sta in RAM.

### 6.4 Aggiornamento del firmware
Dopo il primo flash il tasto BOOTSEL non serve più. Si entra in modalità UF2 (`reset_usb_boot`) in tre modi:
1. comando `bootloader` dalla web app (§7);
2. apertura della porta seriale a **1200 baud** (compatibile con gli strumenti standard);
3. **encoder premuto all'accensione**, controllato prima di ogni altra inizializzazione (serve se UI o protocollo sono difettosi).

Poi si trascina il file `.uf2` sull'unità `RPI-RP2`. L'aggiornamento diretto dalla web app c'è (WebUSB, interfaccia PICOBOOT della ROM del Pico, `webapp/src/firmware/`): si sceglie il file `.uf2` e si scrive solo l'area del firmware (mai quella dei profili). Funziona dal pad in modalità aggiornamento; resta valido il trascinamento del file.
- Limite: se il firmware si blocca prima di `main()`, il bootloader software non è raggiungibile e serve BOOTSEL: si apre il case (4 viti M3, la piastra con il display si toglie) e lo si preme, a Pico a faccia in su. Nessun foro sul fondo (decisione 2026-11-29). Un filo dal pad TP6 a un foro o a un pulsante sarà valutato a case chiuso.

---

## 7. Protocollo seriale (CDC)

- Una riga JSON per messaggio (newline-delimited), UTF-8, 115200 baud (il valore è indifferente con il CDC).
- Ogni richiesta ha un `id`; la risposta riporta lo stesso `id`.
- Gli eventi non richiesti hanno `"evt"` invece di `"id"`.

| Comando | Richiesta | Risposta |
|---|---|---|
| Info | `{"id":1,"cmd":"info"}` | versione firmware e protocollo, spazio libero, numero di profili |
| Lista | `{"id":2,"cmd":"list"}` | `[{id,name,icon,color}]` nell'ordine attuale |
| Leggi | `{"id":3,"cmd":"get","profile":"vscode-debug"}` | profilo completo |
| Scrivi | `{"id":4,"cmd":"put","profile":{...}}` | `ok` oppure un errore di validazione con il percorso del campo |
| Elimina | `{"id":5,"cmd":"delete","profile":"id"}` | `ok` |
| Ordine | `{"id":6,"cmd":"order","ids":[...]}` | `ok` |
| Impostazioni | `get_settings` / `set_settings` | oggetto impostazioni |
| Attiva | `{"id":7,"cmd":"activate","profile":"id"}` | `ok` |
| Test remoto | `{"id":8,"cmd":"test","on":true}` | `ok`; finché è attivo il pad non invia HID |
| Bootloader | `{"id":9,"cmd":"bootloader"}` | `ok`, poi riavvio |
| Icone (proto 7) | `{"cmd":"icon_list"}`; `{"cmd":"icon_put","icon":"logo","format":"mask","w":48,"h":48,"offset":0,"data":"<base64>","last":true}` (a blocchi di 2048 byte: `offset` deve proseguire il caricamento, `last` lo conclude e lo salva); `{"cmd":"icon_get","icon":"logo","offset":0,"len":2048}`; `{"cmd":"icon_delete","icon":"logo"}` | `icon_list` → `{max:32, icons:[{id,format,w,h}]}`; `icon_get` → `{icon,format,w,h,total,offset,data}`; errori `bad_request` (id non valido), `validation` (formato, dimensioni, blocco fuori sequenza, base64, icona incompleta), `not_found`, `failed` (32 slot pieni o errore di flash) |
| Reset di fabbrica | `{"id":10,"cmd":"factory_reset"}` | `ok`, ripristina i profili predefiniti |

Eventi: `{"evt":"key","k":5,"state":"down"}`, `{"evt":"enc","dir":1}`, `{"evt":"enc_btn","state":"up"}`, `{"evt":"profile","id":"..."}`.

Errori: `{"id":4,"ok":false,"error":"validation","path":"keys[3].tap.keys","msg":"..."}`. Codici: `bad_request`, `unknown_cmd`, `validation`, `not_found`, `failed`, `too_large`, `line_too_long`.

Dettagli implementati (firmware `protocol/protocol.cpp`, client `tools/macropad.py`):
- Riga massima 4608 byte; una sola richiesta alla volta. Le risposte arrivano in ordine; gli eventi si intercalano solo tra una risposta e l'altra.
- Il pad considera la web app "collegata" quando la porta seriale ha **DTR** attivo, e solo allora invia gli eventi.
- `info` → `{name, fw, proto, profiles, max_profiles, free, icons[]}` (la lista `icons` serve all'editor).
- `list` → `{active, profiles:[{id,name,icon,color}]}`; `get` → `{profile:{...}}` (il JSON salvato).
- `put` valida con le stesse regole di `schema/profile.schema.json` (id `[a-z0-9_-]{1,23}`, 9 tasti, `seq` non annidabile, `delay` solo dentro `seq`, testo ≤ 120 caratteri, 24 passi per `seq`, 64 passi e 512 byte di testo per profilo, 4 KB per profilo, max 16 profili). Sostituisce un profilo con lo stesso `id` mantenendone la posizione; se è quello attivo viene ricaricato.
- `delete` rifiuta di eliminare l'ultimo profilo; `order` richiede **tutti** gli id esattamente una volta.
- Impostazioni (`get_settings` / `set_settings`, anche parziali): `os` (`win|mac|linux`), `layout` (`us|it-win|it-mac`), `off_s` (0–7200), `rotation` (0|180), `long_press_ms` (300–2000, pressione lunga della manopola, predefinito 600), `hold_ms` (150–1500, pressione lunga dei tasti, predefinito 400), `enc_invert` (bool, inverte il verso della rotazione, predefinito `true`: così è cablato il pad), `message_ms` (300–10000, predefinito 2000: quanto restano sul display i messaggi, cioè il nome del tasto premuto sulla Home, il dettaglio del tasto nel peek e la riga sotto la mappa), `home_timeout_s` (0–3600, secondi di inattività dopo i quali ogni schermata torna alla Home, 0 = mai, predefinito 30), `combo_ms` (20–200, finestra delle combinazioni, predefinito 50), `tap_ms` (100–600, attesa tra i tocchi del doppio/triplo tocco, predefinito 200), `standby` (`logo|icon|text|blank`), `standby_text` (≤ 12 caratteri ASCII stampabili, senza `"` e `\`), `standby_icon` (nome, `custom:<id>` o vuoto), `standby_color` (`#RRGGBB`), `standby_level` (5–60), `timer_work`, `timer_rest`, `timer_done` (`#RRGGBB` non nero, o vuoto = predefinito), `timer_presets` (elenco di fino a 6 durate in secondi, 5–43200, predefinito `[]`); in lettura anche `active` e `order`.
- `bootloader`: risponde `ok` e dopo ~100 ms riavvia in modalità UF2. La stessa modalità si ottiene aprendo la porta a 1200 baud.

Il protocollo è versionato (`proto: 9`). Ogni modifica va fatta insieme su firmware, web app e su questo documento.

---

## 8. Web app

> **Manuale** (2026-12-02): `docs/manual.md` e `docs/cheatsheet.md` (inglese, un'unica fonte per GitHub e per la web app) sono inclusi nella web app all'indirizzo `#manual` (`#manual/cheatsheet`, `#manual/<sezione>`): indice, ricerca nel testo e cheatsheet stampabile (A4 orizzontale). Vanno tenuti aggiornati insieme alle funzioni; un test controlla sezioni, collegamenti interni e limiti citati.

- Pagina statica: **Vite + TypeScript**, framework leggero (Preact o Svelte) o nessuno. Si pubblica su GitHub Pages.
- **WebSerial**: funziona su Chrome, Edge e Opera, non su Safari e Firefox. La pagina lo rileva e lo spiega.
- Funzioni:
  - collegamento e scollegamento, informazioni sul dispositivo;
  - lista dei profili: crea, duplica, elimina, riordina con trascinamento;
  - **editor visivo 3×3** più encoder: clicchi un tasto e ne imposti etichetta, icona, `tap`, `hold` e `fn`;
  - **registrazione delle combinazioni**: premi la combinazione sulla tastiera del PC e viene convertita nel formato `keys` usando `KeyboardEvent.code`; interruttore per usare `PRIMARY` al posto di Ctrl/Cmd;
  - **anteprima del display** rotondo (Home e Mappa) con i colori del profilo;
  - **test dal vivo**: premendo un tasto sul pad, si evidenzia nell'editor (eventi `key`);
  - impostazioni: sistema operativo, layout, tempi dei gesti, schermo;
  - **import ed export** di singoli profili, di gruppi di profili (`macropad-profiles`) e di backup completi (`macropad-backup`, JSON); l'importazione mostra un'anteprima (profili nuovi o già presenti, scelta di quali importare, «tieni entrambi» o «sovrascrivi», ripristino facoltativo di OS e layout); **link condivisibile** (`#share=…`, profili in JSON compresso deflate e base64url, massimo 8000 caratteri) che all'apertura propone l'importazione; libreria dei profili predefiniti;
  - validazione con lo stesso `profile.schema.json` del firmware prima dell'invio;
  - aggiornamento firmware guidato (comando `bootloader` + istruzioni);
  - **implementata** in `webapp/` (Preact, Vite): vedi `webapp/README.md`. Modalità demo con un pad simulato nel browser (`MockPad`), interfaccia in italiano, cache per l'uso offline (`public/sw.js`).
- Funziona offline una volta caricata (PWA facoltativa).

---

## 9. Case (Fusion 360)

### 9.1 Forma
- Layout **orizzontale**, ingombro indicativo **~115 × 75 mm** (larghezza × profondità):
  ```
  ┌───────────────────┬──────────┐
  │  [K1] [K2] [K3]   │  ( LCD ) │   ← lato posteriore (più alto, USB)
  │  [K4] [K5] [K6]   │          │
  │  [K7] [K8] [K9]   │   (ENC)  │   ← lato utente
  └───────────────────┴──────────┘
  ```
  - A sinistra la griglia 3×3 a passo 19,05 mm (57,15 mm per lato).
  - A destra una colonna di ~44 mm: **display in alto** (verso il retro, dove il cuneo lo rende più alto e quindi più leggibile) ed **encoder in basso**, vicino alla mano.
  - Parametro `mirror` per invertire le due zone (encoder a sinistra, per mancini).
  - La profondità dipende soprattutto dalla colonna destra (diametro del modulo display + manopola + spazi): verificata con le misure reali (§9.4). L'appendice dei pin del display è rivolta **verso il basso** (verso l'encoder) e sporge 26,7 mm dal centro del display: la distanza centro display → centro encoder deve essere ≥ ~35 mm. Con 75 mm di profondità resta spazio sufficiente; ingombro 115 × 75 mm confermato in via provvisoria.
- **Cuneo fisso di 12°** rivolto verso l'utente (era 8°; decisione 2026-11-30): davanti 16 mm, dietro ~32 mm (tasti esclusi). Sotto la piastra, all'encoder, servono ~6,2 (corpo) + 1,5 (PCB del modulo) + ~2 (saldature) ≈ 10 mm di spazio interno. Il parametro `front_h` vale 16 mm.
- **Pico sotto la griglia dei tasti** (decisione 2026-11-30, non più sotto display ed encoder: sospetta causa del vetro del display rotto), a faccia in su, con la presa USB sul lato posteriore. Si fissa alla base con **4 viti M2 autofilettanti da 6 mm** in colonnine da Ø5,5 mm (foro guida Ø1,7 mm), niente più perni a incastro.
- Due parti: **piastra superiore** (1,5 mm nella zona degli switch, fori 14,0 × 14,0 mm) e **guscio inferiore**, unite da viti nei quattro angoli.
- Presa micro-USB del Pico sul **lato posteriore**, sotto la colonna centrale dei tasti, con apertura 11,5 × 8,5 mm centrata sull'asse del connettore (la spina del cavo misura 10,5 × 7,5 mm + 1 mm di gioco; decisione 2026-11-30).
- Sedi per i piedini in gomma. Nessun foro per il BOOTSEL: si raggiunge aprendo il case.
  - Forme morbide (decisione 2026-11-29): spigoli verticali esterni raccordati a 6 mm, bordi inferiori e superiori a 2–3 mm. Dal 2026-11-30 il raccordo inferiore della base (2 mm) gira su tutto il perimetro, angoli compresi, così segue il contorno arrotondato della piastra. Logo sulla piastra: griglia 3 × 3 di puntini incisi, con i puntini che formano una U più profondi.
- Display: inserito da sotto, schermo verso la piastra. Alloggio **semplice e generoso**: tasca rettangolare (PCB + 0,5 mm di gioco) che non segue il contorno del PCB; il PCB è posizionato da **due perni stampati** nei suoi fori (uno tondo Ø1,5, uno a lama 1,0 × 1,7 mm che assorbe l'errore sull'interasse), da fissare con colla o nastro. Il PCB poggia su un risalto di 1,3 mm sotto la piastra. Il pannello entra in una tasca Ø36,0 mm coperta da una cornice di ~0,6 mm con finestra visibile Ø33,4 mm (area attiva Ø32,4 + 1 mm). Sopra il PCB ci sono tre incavi rettangolari semplici: uno largo come la tasca del vetro, con le pareti laterali dritte (tangenti al cerchio) che scendono verso il connettore, senza seguirne la forma (altezza come la tasca del vetro), uno per il connettore FPC (17 mm, sporge 3,5 mm dal cerchio del pannello, alto 1,9 mm) e uno per le punte saldate dei pin (~1,5 mm). La piastra di prova verifica tutto questo.
- Encoder (modulo KY-040): foro da 7,0 + 0,2 + `tol` = 7,35 mm (era 7,2 mm; il parametro è `encoder_hole_d`); linguetta antirotazione non visibile nelle foto. Il PCB del modulo (26 × 19 mm) resta sotto il corpo e si fissa con i suoi due fori (misure da prendere, 6b).
- Regola di tolleranza: ogni foro o tasca stampata = misura nominale + `tol` (0,15 mm totali: verificato con la stampa per switch ed encoder; per il display `display_tol` = 0,4 mm per vetro e FPC, `display_pcb_tol` = 0,5 mm per PCB e linguetta, provvisori).

### 9.2 Coperchio da trasporto
- Si chiude a scatto sopra il pad e copre tasti e manopola. Tolleranza di 0,3 mm per lato.
- **Magneti 4×2 mm** negli angoli della base e del coperchio, ~2 per angolo (sedi ~4,1 × 2,1 mm, a pressione o incollati, da tarare con una prova). Attenzione alla polarità.
- **Doppio uso come supporto**: tolto dal pad, si aggancia **sotto** la base con gli stessi magneti e porta l'inclinazione a circa 15°. Servono quindi sedi per i magneti compatibili su entrambe le facce, oppure un secondo gruppo di magneti sotto la base.
- **Portacavo**: vano nella parte superiore del coperchio per un cavo micro-USB arrotolato (20–30 cm), chiuso da uno sportello scorrevole o a scatto.
- Altezza complessiva da chiuso: con i parametri attuali circa 52 mm davanti e 62 mm dietro (il vano portacavo pesa circa 13 mm); riducibile con `bay_h`. La manopola reale (16,8 mm, sopra la piastra ~18 mm con 1 mm di gioco) è più alta dei 15 mm previsti, ma sta nel volume del coperchio perché l'encoder è sul lato basso del cuneo.

### 9.3 Realizzazione
- **Script Python per l'API di Fusion 360**: crea schizzi e funzioni con la cronologia (timeline) e **parametri utente** con nomi chiari (`key_pitch`, `switch_cutout`, `plate_thickness`, `tilt_angle`, `wall`, `display_pcb_d`, `display_glass_d`, `encoder_hole_d`, `magnet_d`, `magnet_h`, `lid_clearance`, `tol`…).
- Un componente per ogni parte: `TopPlate`, `Base`, `Lid`, `CableDoor`.
- Nel README: orientamento di stampa consigliato, materiale (PLA o PETG), supporti necessari.

### 9.4 Misure da rilevare (da fare prima del case)
- [x] Modulo GC9A01: scheda Ø37,8 × 1,5, pannello Ø35,6 (più largo vicino al connettore FPC), spessore totale 3,5 mm; appendice 22,8 × 10,5 mm; 2 fori Ø2, interasse 17,7, a 6,15 mm dal bordo esterno dell'appendice. Lunghezza totale 45,6 mm, quindi 26,7 mm dal centro al bordo dell'appendice.
- [x] Switch: Glorious Mako, 14 mm sopra la piastra con keycap
- [x] Encoder KY-040: corpo 6,2 mm (12 × 12), albero 19,5 e filetto 5,5 mm dal piano del corpo, PCB 26 × 19 × 1,5, header 4,6 mm
- [x] Fori del PCB del KY-040: Ø2,7 mm, interasse ~15,5 mm, linea dei fori a 7,5–8 mm dall'asse dell'albero (posizione esatta del PCB rispetto all'asse da verificare nel case completo)
- [x] Manopola Ø14,4 × 16,8 mm
- [x] Spina micro-USB: nessuna misura, l'apertura sarà generosa per qualsiasi cavo
- [x] Piano di stampa: Bambu Lab X2D

---

## 10. Fasi di sviluppo

Ogni fase si chiude solo quando i criteri di accettazione sono verificati sull'hardware.

| Fase | Contenuto | Criteri di accettazione |
|---|---|---|
| **0. Prototipo su breadboard** | Schema dei collegamenti, firmware di prova: LED, log dei tasti via seriale, encoder, "Hello" sul display | tutti i 9 tasti, l'encoder e il display rispondono |
| **1. HID di base** | USB composito, profilo fisso nel codice, debounce, macchina a stati dei gesti con test | VS Code va in debug dal pad su Windows e macOS |
| **2. Profili e memoria** | littlefs, JSON, validazione, profili predefiniti, `PRIMARY`, layout | i profili sopravvivono al riavvio; il cambio profilo funziona |
| **3. Interfaccia del display** | LVGL, tutte le schermate del §4, attenuazione e spegnimento | Mappa e Test usabili senza manuale |
| **4. Protocollo seriale** | Comandi ed eventi del §7 | testabile da uno script Python sul PC |
| **5. Web app** | Tutte le funzioni del §8 | un profilo creato nel browser funziona sul pad senza toccare il codice |
| **6. Case** | Script Fusion, prima stampa, correzioni | tutto si monta; il coperchio si chiude e fa da supporto |
| **7. Rifinitura** | README, guida al montaggio con foto, release del firmware `.uf2` | un'altra persona può costruirlo dal repository |

---

## 11. Estensioni (Fase 8, decisa il 2026-12-02)

Richieste dall'utente a pad funzionante. Si procede **una alla volta, nell'ordine sotto**; ogni passo ha test sul PC, aggiornamento di schema/protocollo/web app/`tools/` e una checklist per la prova su scheda in `docs/test-hardware.md`. Ogni passo che cambia formato dei profili o comandi aumenta `proto`.

| # | Funzione | Cosa cambia | `proto` |
|---|---|---|---|
| 8.1 | **Import/export e libreria** (fatto, 2026-12-02) | Solo web app: file `.macropad.json` (uno o più profili, validati con lo schema), esportazione di un profilo o di tutti, importazione con anteprima e scelta di cosa sovrascrivere, link condivisibile (profilo compresso nel frammento `#`). Nessuna modifica al firmware. | 3 |
| 8.2 | **Timer e pomodoro** (fatto, 2026-12-02: scritto e testato sul PC, da provare su scheda) | Firmware + schermata: nuova schermata Timer (menu), timer a conto alla rovescia e modalità pomodoro (lavoro/pausa, cicli), segnale visivo a fine tempo, il conto continua in Home (anello sul bordo). Nuovo tipo di azione `timer` (`start`, `pause`, `reset`, `toggle`, con `seconds` o `preset`) per comandarlo da un tasto. Il tempo viene da `time_us_64()`, quindi funziona anche a PC bloccato. | 4 |
| 8.3 | **Combo e tap-dance** (fatto, 2026-12-02: scritto e testato sul PC, da provare su scheda; `proto` 5, non 4 perché la 4 era già uscita con il timer) | Motore dei gesti: `combos` nel profilo (coppie di tasti premuti entro `combo_ms`, predefinito 50 ms, che eseguono un'azione al posto delle due) e `taps` per tasto (`tap2`, `tap3`: doppio e triplo tocco entro `tap_ms`). Con `tap2` definito il singolo tocco viene ritardato di `tap_ms` (come in QMK); senza, nessuna attesa. Compatibile con `hold` e con `trigger: release`. | 4 |
| 8.4 | **Macro avanzate** (fatto, 2026-12-02: scritto e testato sul PC, da provare su scheda; `proto` 6) | Nuovi passi dentro `seq`: `repeat` (n volte), azione `toggle` (primo tocco avvia la ripetizione, il secondo la ferma), `while_held` (ripete finché il tasto è premuto). Registratore di macro nella web app (tasti reali con i tempi, riusando il registratore di scorciatoie). Limiti di passi e memoria come nel §7, nessuna allocazione dinamica. | 4 |
| 8.5 | **Icone personalizzate e colori per tasto** (fatto, 2026-12-02: scritto e testato sul PC e provato nel browser; sul pad da provare; `proto` 7) | Ogni tasto e ogni profilo può usare un'**icona caricata dall'utente** (`icon` = nome di una icona incorporata oppure `custom:<id>`) e un `color` proprio. La **web app converte qualsiasi sorgente in bitmap**: PNG, JPEG, WebP, **SVG** (rasterizzato dal browser), emoji, un testo/glifo con font e colore a scelta, con ritaglio/zoom e anteprima sul display rotondo. Formati nel pad: `mask` (alfa a 8 bit, tinta con il colore del tasto, come le icone attuali) o `color` (RGB565 + alfa, a colori); massimo 48×48 px (≈ 2,3 KB mask, ≈ 6,9 KB color). Le icone stanno in una regione di flash dedicata (32 slot, vedi §4; non in littlefs perché il core del display deve leggerle direttamente), condivise tra tasti e profili, e sono incluse nel backup e nell'export (8.1). Nuovi comandi seriali `icon_list`, `icon_put` e `icon_get` (a blocchi, riga ≤ 4608 byte), `icon_delete`. Un'icona non più presente ricade su un'icona di riserva. Il firmware non renderizza vettoriale: la vettorializzazione avviene sempre nel browser. | 4 |
| 8.6 | **Dati dal PC sul display** | **Senza programmi in background.** Comando `host` (`{time, tz_offset, mic_muted, volume, cpu, app}`, tutti opzionali) inviato **dalla web app finché la pagina è aperta e collegata**. L'**ora** viene sincronizzata una volta alla connessione e poi conteggiata dal pad con il suo timer (nessun RTC): l'orologio resta valido fino allo spegnimento, con una deriva piccola, e la web app la ricorregge a ogni connessione. Gli **indicatori sul tasto** (`status`: `mic`, `volume`, `cpu`…, colore diverso se attivo) si aggiornano solo mentre la web app è aperta; quando smette di inviare, tornano allo stato neutro dopo 15 s. Niente demone e niente `tools/hostbridge.py`; `tools/autoswitch.py` resta un'opzione a parte per chi vuole. Dati non persistenti. Il microfono e la CPU non sono leggibili da una pagina web: limiti della piattaforma (vedi sotto). | 5 |

Decisioni di fondo:
- Nessuna dipendenza nuova sul firmware; ogni funzione sta in moduli senza SDK con test sul PC.
- Le funzioni nuove sono **disattivate o invisibili** nei profili che non le usano: i profili esistenti restano validi.
- Il passo 8.6 non usa processi in background: il pad accetta `host` solo dalla seriale con DTR attivo e non lo salva. Un browser non vede lo stato del microfono di sistema né la CPU: in 8.6 i dati affidabili sono ora, data, e (se il browser lo permette) il livello della batteria; il resto resta nel formato per uso futuro o per chi sceglie di usare uno script.
