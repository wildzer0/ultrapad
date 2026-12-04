# Test da fare sulla scheda

Tutto il firmware è stato scritto e provato **solo sul PC** (test unitari, simulatore del protocollo e compilazione). Nessuna riga è stata eseguita sul Pico. Questa lista contiene tutto ciò che va verificato con l'hardware, nell'ordine in cui conviene farlo. Segna le caselle e annota cosa osservi: se qualcosa non torna, mandami la riga della prova e il comportamento visto.

Convenzioni: **K1…K9** sono i tasti da sinistra a destra, dall'alto in basso; **ENC** è la manopola; "premi e tieni" = più di 600 ms.

---

## 0. Preparazione

- [ ] Hai `cmake`, `arm-none-eabi-gcc`, Python 3 e il Pico SDK (`PICO_SDK_PATH=~/pico-sdk`).
- [ ] Sottomoduli scaricati: `git submodule update --init` (littlefs e LVGL).
- [ ] Build: `cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j`. Il file è `build/macropad.uf2`. La build stampa anche `firmware image: … bytes` (deve restare sotto il limite).
- [ ] Test sul PC: `cmake -S firmware/test -B build-test && cmake --build build-test && ctest --test-dir build-test` → tutti passati.
- [ ] **Primo flash (unica volta con BOOTSEL)**: tieni premuto BOOTSEL, collega l'USB, copia `macropad.uf2` sull'unità `RPI-RP2`. Il Pico si riavvia da solo.

## 1. Avvio

- [ ] Il LED del Pico lampeggia ogni 0,5 s (il firmware gira).
- [ ] Il display si accende entro 2 s e mostra la **Home** (anello colorato, icona, nome del profilo). Se resta nero, vai alla sezione 5.
- [ ] Il computer vede un dispositivo "Macropad" (macOS: *Informazioni su questo Mac → Rapporto di sistema → USB*; Windows: Gestione dispositivi → tastiera HID + porta COM).
- [ ] Al primo avvio il profilo attivo è uno dei predefiniti (ordine per id: Eclipse Debug, Editing, Media, VS Debug, Windows; il primo è quello attivo). Il profilo scelto dopo il primo avvio viene ricordato.

## 2. Tasti

Apri un editor di testo con la tastiera a vista o un "key tester" (es. https://keyboard-test.space). Attiva il profilo **VS Debug** (vedi sezione 4 per cambiarlo).

| Tasto | Atteso nel PC | OK |
|---|---|---|
| K1 | F5 | [ ] |
| K2 | F10 | [ ] |
| K3 | F11 | [ ] |
| K4 | Shift+F11 | [ ] |
| K5 (tap) | Shift+F5 | [ ] |
| K5 (tieni > 0,4 s) | Ctrl+Shift+F5 (Win/Linux) o Cmd+Shift+F5 (Mac, vedi sezione 6) | [ ] |
| K6 | F9 | [ ] |
| K7 | Ctrl/Cmd+Shift+P | [ ] |
| K8 | Ctrl/Cmd+Shift+D | [ ] |
| K9 | Ctrl+` | [ ] |

- [ ] Ogni tasto corrisponde alla posizione fisica giusta (riga per riga). **Se due tasti sono scambiati**: segnalamelo, non risaldare (si corregge in `config.h`).
- [ ] Il tasto resta premuto sul PC finché lo tieni (tieni K1 e osserva l'auto-ripetizione di F5).
- [ ] Due tasti insieme (K1 + K2) vengono visti entrambi.
- [ ] Nessun doppio rimbalzo: un tocco = un solo evento, anche sui tasti più usurati.
- [ ] Sul display compare per ~0,7 s l'etichetta del tasto (es. "Continue") sotto l'icona.

## 3. Encoder (manopola)

- [ ] Ruota in senso **orario**: nel profilo VS Debug deve produrre **F10**. Se produce Shift+F11 il verso è invertito → `kEncoderInvert = true` in `firmware/src/config.h`.
- [ ] **Uno scatto = un evento.** Se ne arriva uno ogni due scatti o due per scatto → cambia `kEncoderStepsPerDetent` (4 ↔ 2).
- [ ] Ruotando velocemente non si perdono scatti evidenti (conta 20 scatti: devono arrivare 20 eventi, ±1).
- [ ] Click della manopola (rilascio rapido): F11, e solo al rilascio.

## 4. Gesti dell'encoder

- [ ] **Premi + ruota**: si apre il selettore profili (anello di icone, quella scelta ingrandita al centro con il nome). Ruotando cambia la selezione; **al rilascio** il profilo diventa attivo e si torna alla Home.
- [ ] Il selettore **non** invia tasti al PC.
- [ ] **Tenuta** (> 0,5 s, senza ruotare): compare la mappa dei tasti; il **Menu** si apre da premi + ruota fino all'ingranaggio.
- [ ] **ENC premuto + un tasto con azione Fn** (i profili predefiniti non ne hanno più: aggiungine una dalla web app, es. un tasto con "Con manopola" = Testo): esegue l'azione Fn e non il tocco. È il livello Fn.
- [ ] ENC premuto + un altro tasto con `fn` vuoto: non succede niente, e rilasciando la manopola non parte un click.
- [ ] Tenere un tasto premuto e poi premere la manopola: il click non parte.

### Senza display: scegliere il profilo con il pulsante dell'encoder (modalità predefinita)
- [ ] **Click**: profilo successivo, il LED lampeggia N volte (N = numero del profilo). **Pressione lunga** (0,6 s): profilo precedente. Dall'ultimo si torna al primo e viceversa.
- [ ] **Ruota senza premere**: esegue l'azione del profilo (volume, ecc.).
- [ ] Premi e ruota: non succede nulla di strano (niente cambio profilo, niente tasti).
- [ ] Se il click non cambia profilo, controlla con `python3 tools/macropad.py watch --no-hid` che premendo la manopola compaiano gli eventi `enc_btn`: se non compaiono, è il filo SW (GP22) o il pulsante.

### (Gesti completi, solo con `kEncoderButtonSelectsProfile = false`) scegliere il profilo con l'encoder
- [ ] **Premi e tieni l'encoder, poi ruota**: a ogni scatto il LED verde lampeggia N volte (N = numero del profilo evidenziato). Rilascia sul numero voluto: il profilo diventa attivo e non parte nessun click.
- [ ] Dopo un cambio di profilo, un tasto con azione diversa tra i due profili esegue la nuova azione.

### Gesti e Home (piano UX, 2026-12-04, firmware 1.9.0)
- [ ] **Home**: icona, nome, riga della manopola e **pallini** (uno per profilo, l'attivo più grande e nel colore del profilo) sono leggibili e dentro il cerchio. Con un timer in corso l'anello resta nel colore del profilo e l'arco gira sopra.
- [ ] **Tenere premuta la manopola** (senza ruotare): dopo circa 0,5 s compare la mappa dei tasti con il **nome del profilo** in alto; al rilascio torna la Home **senza menu e senza click**. Un click veloce resta un click (es. muto), senza lampi della mappa. Se il peek parte per sbaglio durante un click normale, dimmelo: si alza `kFnShowMs` in `config.h`.
- [ ] La mappa del peek mostra i tasti **normali** (non arancioni) con la riga "+ key = Fn"; premendo un tasto con la manopola tenuta diventa arancione ("Fn layer") e parte l'azione Fn (con i profili predefiniti non ce n'è: aggiungine una dalla web app per provare).
- [ ] **Premi + ruota**: si apre il selettore; l'**ultima posizione è l'ingranaggio**. Rilasciando su un profilo diventa attivo; rilasciando sull'ingranaggio si apre il menu su *Map*. Il menu ha 5 voci (Map, Test, Timer, Settings, Exit): nessuna voce *Profiles*.
- [ ] **Pagina Timer** con un timer in corso: ruotare la manopola non fa niente; premi + ruota e rilascia porta alla Home e il timer continua.
- [ ] Web app → menu del profilo → **Stampa la legenda dei tasti**: pagina A4 con 9 quadrati da 19 mm col nome e l'azione di ogni tasto.
- [ ] Nel menu e nelle sue schermate la **pressione lunga** (0,6 s) torna indietro come prima; sulla Home non apre più il menu.
- [ ] **Toast**: scrivendo con un tasto compare l'etichetta per circa 1 s al posto della riga della manopola, senza sovrapporsi.
- [ ] Con due profili dello stesso colore, nome e pallini bastano per capire quale è attivo.

## 5. Display

Prima di provare il display nel pad, controllalo da solo con il firmware di prova **`lcd_test`** (`firmware/lcd_test/README.md`): pattern, velocità SPI, orientamento e colori, senza tasti né LVGL.

Se il display resta nero o mostra rumore, prova in quest'ordine e dimmi cosa vedi:

0. [ ] **Primo avvio con il modulo nuovo** (`kLcdEnabled = true`, `kLcdSpiHz` = 10 MHz): compare la Home, dritta e senza righe? Se compaiono righe verticali colorate o pixel sporchi, riporta `kLcdSpiHz` a 4 MHz in `config.h`. Se invece vuoi controllare il modulo, metti `kLcdSelfTest = true` (quattro bande di colore, bordo bianco, quadrato nell'angolo): deve essere pulito su tutto il cerchio, senza la fascia morta del modulo vecchio.
1. [ ] Retroilluminazione accesa? Il tuo modulo non ha il pin BL: la retroilluminazione è sempre accesa da VCC. Se resta tutto nero, controlla VCC/GND. La luminosità non è regolabile e "schermo spento" cancella solo l'immagine.
2. [ ] Immagine presente ma **colori invertiti** (nero ↔ bianco): togli o aggiungi il comando `cmd(0x21)` in `firmware/src/ui/gc9a01.cpp`.
3. [ ] **Rosso e blu scambiati**: cambia `kMadctl0` da `0x08` a `0x00` (e `kMadctl180` da `0xC8` a `0xC0`).
4. [ ] Immagine **specchiata o ruotata**: Impostazioni → Rotate (0/180) o i valori MADCTL.
5. [ ] Schermo bianco con righe: abbassa `kSpiHz` (es. 20 MHz).

Poi verifica:

- [ ] La Home è centrata nel cerchio, nulla è tagliato dal bordo.
- [ ] Il nome lungo (> 10 caratteri, es. "Eclipse Debug") si legge intero.
- [ ] Le icone sono leggibili. "bug", "star" e "terminal" sono bitmap (non glifi): si vedono nitide e **nel colore del profilo**, sia nella Home (anche con la Home "icona grande") sia nel selettore dei profili. Se compaiono quadrati pieni o nulla, il formato A8 non viene disegnato: dimmelo.
- [ ] Menu → **Map**: griglia 3×3 con numero ed etichetta in ogni cella (etichette lunghe: font più piccolo o due righe, mai a metà parola). **Click veloce** della manopola: torna al menu. **Pressione lunga** (tieni premuto): compare il livello Fn (celle arancioni, badge "FN") e sparisce al rilascio, restando sulla Mappa.
- [ ] Menu → **Test**: premendo un tasto o ruotando compare es. "K3 Into" / "F11" e **non** arriva niente al PC (verifica nell'editor). Con un'azione lunga (es. un testo o una scorciatoia con tanti tasti) il testo si rimpicciolisce/va a capo e resta dentro il cerchio. Pressione lunga: torna al menu.
- [ ] **Auto home**: da Menu/Map/Test/Settings lascia il pad fermo: dopo il tempo impostato (30 s) torna alla Home. Settings → *Auto home* cambia il valore (10 s … 2 min, off); con *off* non torna mai.
- [ ] **Trigger al rilascio** (Settings → *Trigger* = release, o dalla web app): premi un tasto e tienilo: il display mostra etichetta e azione ("RELEASE TO SEND") e **nulla arriva al PC**; al rilascio l'azione parte. Premi un tasto, **ruota la manopola**: "NOT SENT", al rilascio non succede niente. Con un tasto che ha l'azione *Lunga*: l'anteprima passa a "(hold)" dopo il tempo di pressione lunga. Con il livello Fn (manopola premuta + tasto) funziona uguale.
- [ ] **Standby**: dopo il tempo di spegnimento (120 s) il display mostra il logo scuro (i 9 tasti, la manopola al centro, "MACROPAD") e non la Home; un tasto o la manopola riportano la Home (l'azione del tasto parte comunque). Il logo ti sembra troppo luminoso o troppo spento? Dimmelo.
- [ ] **Statistics** (Settings → Statistics): 3 pagine con la manopola (Time, Usage, Keys); click o pressione lunga tornano alle impostazioni. Dopo qualche minuto e qualche pressione i numeri crescono; scollega e ricollega l'USB dopo >10 minuti: *Total on* e le pressioni sono ricordati, *Power-ups* aumenta.
- [ ] **Timer** (menu → Timer): all'ingresso la manopola sceglie *Pomodoro* (25:00) e poi i conti alla rovescia; click avvia, l'anello si svuota; click mette in pausa (cifre grigie); con il timer in pausa girare la manopola lo azzera; pressione lunga, da fermo, torna al menu e il timer continua (sulla Home compaiono l'arco sul bordo e il tempo in basso).
- [ ] **Fine timer**: un conto alla rovescia da 1 minuto, torna alla Home e aspetta: a fine tempo compare "Time!" con l'anello rosso, anche se lo schermo era in standby. Premi un tasto: l'avviso sparisce e il tasto agisce normalmente. Premi il click della manopola: l'avviso sparisce e **non** parte un altro timer.
- [ ] **Pomodoro**: dopo la fase di lavoro passa da solo alla pausa (arco verde, toast "Break"), poi di nuovo a "Focus 2/4"... Per provarlo senza aspettare 25 minuti puoi mettere temporaneamente `kPomodoroWorkS = 20` in `config.h`.
- [ ] **Azione `timer` da un tasto**: dalla web app, libreria → *Focus* (9 tasti: pomodoro, pausa, azzera, 5/15/25/45 min, 1 h, 2 h); il tasto non invia nulla al PC.
- [ ] **Doppio e triplo tocco**: dalla web app imposta su un tasto *Tocco* = una scorciatoia, *Doppio* = un'altra, *Triplo* = una terza. Un tocco singolo parte dopo ~0,2 s, due tocchi veloci fanno solo il doppio (non anche il singolo), tre il triplo. Gli altri tasti restano immediati. Nella pagina Test il doppio compare come "K1 x2".
- [ ] **Combinazioni**: aggiungi una combinazione K2 + K3 con un'azione Media (muto). Premi i due tasti insieme: parte solo il muto e non le azioni dei singoli tasti; premi K2 da solo: la sua azione parte dopo ~50 ms. Con *Esegui al rilascio* attivo compare "K2 + K3" e la manopola annulla. Prova a regolare i tempi nelle Impostazioni (*Tempo per le combinazioni*, *Tempo tra i tocchi*).
- [ ] **Icone personalizzate** (web app → icona del profilo → *Nuova icona*): crea un'icona da un'emoji (*A colori*), da un SVG e da una PNG (*A tinta*) e assegnale a un profilo e a un tasto; salva. Sul pad: la Home mostra l'icona (anche nello stile *Icona grande*), il selettore dei profili (premi + ruota) la mostra, la Mappa mostra l'icona sopra l'etichetta e la cella nel colore scelto. **Spegni e riaccendi il pad (USB scollegata): le icone devono esserci ancora**, e anche dopo aver aggiornato il firmware. Elimina un'icona usata: il profilo ricade sulla tastiera, senza blocchi.
- [ ] **Profili**: solo con premi e ruota (il menu non ha più la voce *Profiles*).
- [ ] **Timer**: *pressione lunga* nella pagina Timer con un timer in corso lo azzera (una seconda, da fermo, torna al menu). Con il timer in corso girare la manopola non fa niente (si esce con premi + ruota). Lascia il pad fermo: **lo screensaver non entra** e dopo `Ritorno alla Home` secondi torna da solo alla pagina Timer. I tasti funzionano anche lì. Con il timer in pausa lo screensaver entra normalmente.
- [ ] **Screensaver** (web app → Impostazioni): prova *Logo* con un testo tuo, *Icona* (anche una tua), *Testo*, *Nero*; cambia colore e intensità. Controlla che sia leggibile ma non abbagli al buio (l'intensità 5–60%).
- [ ] **Timer personalizzati** (web app → Impostazioni → *Timer personalizzati*): aggiungi 4:00 e 1:30. Sul pad, pagina Timer, ruota: Pomodoro, 1:00, **1:30**, 2:00, 3:00, **4:00**, 5:00... Avvia il 4:00 e controlla che conti da 4:00. Cancella il 4:00 dalla lista: sparisce anche dal pad.
- [ ] **Colori del timer** (Impostazioni): cambia lavoro, pausa e tempo scaduto; si vedono sulla pagina Timer e sull'arco della Home.
- [ ] **Backup con icone**: *Scarica il backup* e poi *Ripristina*: le icone tornano (prima dei profili che le usano). Il link di condivisione non le include (lo dice la finestra).
- [ ] **Macro ripetute** (libreria → *Repeat*, o una sequenza con *Ripetizione*): *Autoclick* (avvia e ferma) clicca finché non premi di nuovo il tasto; *Scroll dn* scorre finché tieni premuto; *Click x5* fa 5 click. Prova anche a fermare un'azione che gira premendo **la manopola** e cambiando profilo: devono fermarla sempre e non lasciare tasti premuti.
- [ ] **Registratore di macro** (web app → azione *Sequenza* → *Registra una macro*): scrivi una frase con una pausa a metà e premi Invio: diventa un passo *Testo*, una *Pausa* e un passo *Scorciatoia*. Salva e premi il tasto: il pad scrive la stessa cosa (controlla il layout della tastiera nelle Impostazioni).
- [ ] Menu → **Settings**: si scorrono le righe, il click entra in modifica (compaiono `< >`), si ruota per cambiare, click per uscire.
- [ ] **Luminosità**: 5% → 100% cambia visibilmente.
- [ ] **Attenuazione**: dopo 30 s (valore predefinito) lo schermo si abbassa, dopo 120 s si spegne. Qualsiasi tasto lo riaccende **e l'azione parte comunque**.
- [ ] **Rotazione 180°** nelle impostazioni: l'immagine si ribalta.
- [ ] Il display si spegne quando il PC va in sospensione (e si riaccende al risveglio).
- [ ] Durante l'uso normale non c'è sfarfallio né righe a metà (prova a premere tasti mentre il display ridisegna).

## 6. Impostazioni, sistema operativo e layout

- [ ] Settings → **OS = mac**: K7 (PRIMARY+Shift+P) invia **Cmd**+Shift+P invece di Ctrl. Con **win**/**linux** invia Ctrl.
- [ ] Spegni e riaccendi il pad (scollega USB): il sistema operativo, il layout e il profilo attivo sono **ricordati** (il salvataggio avviene 2 s dopo l'ultima modifica).
- [ ] Settings sul pad: **non** compaiono le righe Bright e Dim (il modulo non ha il pin BL).
- [ ] Web app → Impostazioni → **Pressione lunga della manopola** a 300 ms: nei menu "indietro" scatta prima (la mappa sulla Home resta a 0,5 s). **Pressione lunga dei tasti** a 200 ms: un tasto con azione "Lunga" la esegue dopo 0,2 s.
- [ ] **Inverti il verso della manopola**: attivando l'interruttore il verso di rotazione si inverte subito, senza ricompilare (il predefinito è quello verificato sul tuo cablaggio).
- [ ] Con il profilo **Windows**: Alt+Tab, Win+D, Win+Shift+S ecc. funzionano su Windows (su Mac hanno altri effetti: è previsto).
- [ ] macOS: F5/F10/F11 possono essere intercettati dal sistema → Impostazioni di Sistema → Tastiera → Abbreviazioni.

## 7. Testo (azioni `text`) e layout

Crea un profilo di prova con il client (sezione 9) con un tasto che scrive questo testo, per ciascun layout:

```
Hello, World! 0123456789 @ # [ ] { } \ | ~ ` " ' ? / - _ = + * % & $ ( ) < > ; : ^ è é à ò ù ì
```

- [ ] `layout = us` su un PC con tastiera **US**: tutti i caratteri ASCII escono giusti.
- [ ] `layout = it-win` su un PC Windows con tastiera **italiana**: tutto corretto, compresi `@ # [ ] { } \ | ~ è é à ò ù ì €`.
- [ ] `it-mac` su un Mac con tastiera italiana: con un'azione testo `@ # [ ] { }` devono comparire esattamente quei caratteri (Option sui tasti ò à è +; le graffe con Maiusc). I simboli `~ \ | ` €` sono volutamente **non implementati** (saltati): annotami le combinazioni Option che servono sul tuo Mac e li aggiungo.
- [ ] Il testo lungo (120 caratteri) arriva intero, senza caratteri persi o doppi.
- [ ] Mentre il testo si scrive il pad risponde ancora (non si blocca) e un secondo tocco sullo stesso tasto viene ignorato fino alla fine.

## 8. Mouse, media e azioni speciali

- [ ] Profilo **Media**: Play/Pausa, Prev, Next, Mute, Vol+/Vol− funzionano; l'encoder regola il volume, il click fa mute.
- [ ] Luminosità schermo del PC (Bright ±): funziona su Windows; su macOS può non reagire (limite del sistema).
- [ ] Profilo **Editing**: ruotare l'encoder scorre la pagina (rotella del mouse). Verifica il verso: orario = giù.
- [ ] **Remote wake-up**: metti il PC in sospensione, premi un tasto: il PC si risveglia (se il BIOS/OS lo consente).

## 9. Seriale e client Python

Sul PC: `pip install pyserial`, poi dalla radice del repository.

- [ ] `python3 tools/macropad.py info` → mostra `fw`, `proto: 2`, spazio libero.
- [ ] `python3 tools/macropad.py list` → 5 profili, quello attivo con `*`.
- [ ] `python3 tools/macropad.py get media` → JSON del profilo.
- [ ] `python3 tools/macropad.py put profiles/media.json` → `ok`; un file errato (es. con 3 tasti) dà un errore con il **percorso del campo** (`keys`).
- [ ] `python3 tools/macropad.py settings os=mac rotation=180` → il display si gira subito (la luminosità non cambia: il modulo non ha il pin BL).
- [ ] `python3 tools/macropad.py activate editing` → il profilo cambia sul display.
- [ ] `python3 tools/macropad.py watch --no-hid` → premendo tasti e ruotando compaiono gli eventi e **nulla** arriva al PC.
- [ ] **Cambio automatico** (facoltativo): `pip install pyserial`, poi `python3 tools/autoswitch.py --print-active` (porta davanti VS Code: stampa il suo nome); con `~/.config/macropad/autoswitch.json` copiato dall'esempio, `python3 tools/autoswitch.py` cambia profilo sul pad quando cambi app in primo piano. Su macOS la prima volta chiede il permesso Automazione per `osascript`.
- [ ] `python3 tools/macropad.py export backup/` poi `factory-reset` poi `import backup/` ripristina i profili e l'ordine.
- [ ] Un profilo grande (≈ 4 KB, con molti `text`) viene accettato; uno più grande viene rifiutato con un messaggio chiaro.
- [ ] Salvare 16 profili: il 17° viene rifiutato. Cancellare l'ultimo profilo rimasto viene rifiutato.

## 10. Aggiornamento del firmware senza BOOTSEL

Per ognuno, il Pico deve ricomparire come unità **RPI-RP2** senza toccare il tasto BOOTSEL:

- [ ] `python3 tools/macropad.py bootloader`
- [ ] **ENC tenuto premuto** mentre colleghi l'USB (tienilo finché compare l'unità).
- [ ] Menu → Settings → **Update FW** (due click: il primo chiede "Sure? click").
- [ ] Apertura a 1200 baud. Su macOS: `stty -f /dev/cu.usbmodemXXXX 1200` (trova il nome con `ls /dev/cu.usbmodem*`).
- [ ] Dopo ognuno, riscrivi `macropad.uf2` e verifica che profili e impostazioni siano **ancora presenti** (la flash dei dati non viene toccata).
- [ ] **Aggiornamento dal browser (WebUSB)**: dalla web app, menu Collegato → Firmware → *Riavvia per aggiornare*; poi, nella stessa finestra, *Scegli il file .uf2* (deve dire "valido per il Pico"), *Scrivi sul pad* e scegli "RP2 Boot" nell'elenco USB. La barra avanza, poi il pad si riavvia da solo e riparte con **profili e impostazioni intatti**. Prova anche con il pad già in BOOTSEL e la pagina appena aperta (link "Il pad è in modalità aggiornamento?" nella schermata iniziale). Su Windows il driver WinUSB dovrebbe installarsi da solo; se l'elenco USB non mostra il pad, dimmi il messaggio.

## 11. Robustezza

- [ ] Scollega l'USB **subito dopo** aver cambiato impostazione (entro 2 s): al riavvio il pad parte comunque (al massimo perde l'ultima modifica).
- [ ] Salva un profilo mentre scrivi testo con un tasto: nessun blocco, nessun carattere strano.
- [ ] Il display non si congela per più di ~0,3 s durante un salvataggio.
- [ ] Tieni premuta la manopola all'accensione **dopo** aver caricato un firmware difettoso (se ti capita): entra comunque in modalità UF2.
- [ ] Lascia il pad collegato 1 ora con il display acceso: nessun riavvio spontaneo, il LED continua a lampeggiare.
- [ ] (Facoltativo) Latenza: tasto → carattere sul PC deve sembrare istantanea (< 10 ms nominali).

## 12. Web app

Apri https://wildzer0.github.io/ultrapad/ (oppure `cd webapp && npm install && npm run dev` e `http://localhost:5173`) con **Chrome, Edge o Opera**.

- [ ] **Collega il pad** mostra il pad nell'elenco della finestra del browser (filtro VID 1209 / PID 0001); dopo averlo scelto l'intestazione dice "Collegato".
- [ ] La lista a sinistra mostra i profili del pad, con quello attivo segnato.
- [ ] Il profilo mostra 9 tasti con le etichette e le azioni giuste.
- [ ] **Test dal vivo** acceso: premendo un tasto sul pad, nella pagina si illumina quello giusto (e si seleziona), la manopola si anima girandola, e **nulla arriva al PC**. Spegnendo il test, il pad torna a inviare tasti.
- [ ] **Registra** una scorciatoia (es. Ctrl+Shift+P): compare come tasti "Ctrl/⌘ + Shift + P".
- [ ] Modifica un nome e un'azione, **Salva sul pad** (o `⌘S`): il comportamento cambia subito e, scollegando e ricollegando il pad, la modifica c'è ancora.
- [ ] **Nuovo → Profilo vuoto** → salva → compare nell'elenco e, con il click sulla manopola, si raggiunge ruotando tra i profili.
- [ ] Trascina un profilo per riordinarlo: l'ordine dei profili sul pad cambia (click sulla manopola).
- [ ] **Rendi attivo** cambia il profilo in uso.
- [ ] Impostazioni (sistema operativo e layout) si applicano subito.
- [ ] Una scorciatoia non valida non si salva e il messaggio dice dove.
- [ ] Cambia profilo con modifiche non salvate: la pagina chiede se salvare, scartare o restare.
- [ ] Importa `profiles/media.json` modificato e salvalo; poi **Backup e ripristino**: scarica il backup, ripristina i profili di fabbrica e rimetti il backup: profili e ordine tornano come prima.
- [ ] `⌘K` / `Ctrl+K` apre la ricerca comandi e cambia profilo.
- [ ] Tira fuori il cavo USB con la pagina aperta: compare "Pad scollegato" e si torna alla schermata iniziale senza errori.
- [ ] Firmware → **Riavvia per aggiornare**: compare l'unità RPI-RP2 (poi riscrivi `macropad.uf2`).
- [ ] Su telefono o finestra stretta (< 1024 px): profili come chip, il pannello delle azioni sale dal basso toccando un tasto.

## 13. Esito

| Sezione | Esito | Note |
|---|---|---|
| 1 Avvio | | |
| 2 Tasti | | |
| 3 Encoder | | |
| 4 Gesti | | |
| 5 Display | | |
| 6 Impostazioni | | |
| 7 Testo e layout | | |
| 8 Mouse e media | | |
| 9 Seriale e client | | |
| 10 Bootloader | | |
| 11 Robustezza | | |
| 12 Web app | | |

## Punti noti non verificati (dove è più probabile trovare problemi)

1. **Sequenza di inizializzazione del GC9A01**: è quella comune dei moduli da 1,28", ma non provata su questo esemplare (sezione 5).
2. **Layout `it-mac`**: `@ # [ ] { }` sono mappati ma mai provati su un Mac; `~ \ | ` €` non implementati; il backtick (`` ` ``) e la tilde su `it-win` (AltGr+`'` e AltGr+`ì`) vanno verificati.
3. **Icone bitmap**: "bug", "star", "terminal" sono immagini A8 colorate da LVGL, mai viste sul display vero.
4. **Aggiornamento WebUSB (PICOBOOT)**: il protocollo è quello della ROM del Pico ma non l'ho provato su un Pico vero (nei test c'è un bootrom simulato); in caso di errore il pad resta in BOOTSEL e si può trascinare il file.
5. **Scritture in flash con il core LCD attivo** (`flash_safe_execute`): possibile un breve congelamento del display; da osservare.
6. **Campionamento dell'encoder** a ogni giro del ciclo principale, senza condensatori: se perde scatti o ne aggiunge, aggiungi i due condensatori da 10 nF (CLK e DT verso GND).
7. **Spazio in RAM**: la build occupa circa 160 KB di 264 KB; nessun problema atteso.
