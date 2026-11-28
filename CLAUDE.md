# CLAUDE.md — Macropad

Macropad USB: 9 tasti MX, encoder EC11 con pulsante, display rotondo GC9A01, Raspberry Pi Pico (RP2040).
Profili configurabili dal pad e da una web app (WebSerial). La specifica completa è in **SPEC.md**: leggila prima di ogni lavoro.

## Struttura del repository
```
firmware/   Pico SDK 2.x + TinyUSB + LVGL 9 + littlefs (C/C++17, CMake)
webapp/     Vite + TypeScript (pagina statica, WebSerial)
schema/     profile.schema.json, unica fonte di verità per il formato dei profili
profiles/   profili predefiniti (JSON), inclusi nel firmware al build
case/       script Python per l'API di Fusion 360 (case parametrico)
hardware/   schema dei collegamenti, piedinatura, distinta componenti
tools/      script di supporto (es. client Python per testare il protocollo)
docs/       guide di montaggio e d'uso
```

## Comandi
```bash
# Firmware (richiede PICO_SDK_PATH)
cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j
# Test unitari della logica pura, eseguiti sul PC
cmake -S firmware/test -B build-test && cmake --build build-test && ctest --test-dir build-test
# Web app
cd webapp && npm install && npm run dev      # sviluppo
cd webapp && npm run build && npm test       # build e test
```

## Regole
- **SPEC.md è il riferimento.** Se un'implementazione richiede di deviare da formato, protocollo, piedinatura o gesti, aggiorna prima SPEC.md e segnala la modifica.
- **Pin e costanti solo in `firmware/src/config.h`**: nessun numero di GPIO sparso nel codice.
- **Schema condiviso**: firmware e web app validano con `schema/profile.schema.json`. Una modifica allo schema richiede di aggiornare entrambi e i profili in `profiles/`.
- **Protocollo versionato**: ogni modifica al protocollo seriale aumenta `proto` e va fatta insieme su firmware, web app e `tools/`.
- **Logica testabile senza hardware**: macchina a stati dei gesti, parser, conversione `PRIMARY`, tabelle dei layout vanno in moduli senza dipendenze dall'SDK, con test unitari.
- **Niente allocazioni dinamiche** nel percorso degli input (scansione → azione → report HID).
- Non posso verificare l'hardware: quando una fase richiede una prova fisica, fermati e scrivi all'utente i passi precisi del test e cosa deve osservare.
- Lo script di Fusion non è eseguibile qui: scrivilo in modo difensivo, con parametri utente nominati e commenti per ogni funzione, e chiedi all'utente l'eventuale messaggio d'errore.

## Convenzioni
- Codice, identificatori e commenti nel codice: **inglese**.
- Documentazione per l'utente (README, docs/), messaggi di commit e comunicazioni: **italiano**.
- Commit piccoli, uno per argomento.
- Si procede per fasi (SPEC.md §10): non iniziare una fase prima che l'utente abbia confermato i criteri di accettazione di quella precedente.

## Stato
Ordine cambiato dall'utente (2026-11-28): si parte dalla Fase 6 (case), prima del firmware.
- [ ] Fase 6 — Case  ← in corso
  - [ ] 6a Piastra di prova (`case/TestPlate`): script scritto, in attesa di stampa e misure dell'utente
  - [ ] 6b Case completo (TopPlate, Base, Lid, CableDoor): script scritto (`case/Macropad`), non ancora eseguito in Fusion; avviato su richiesta dell'utente senza ulteriori piastre di prova
    - decisioni raccolte: viti M3 dirette nella plastica (niente inserti), magneti 4×2 (più di 8), apertura USB generosa, modulo KY-040 fissato con i suoi 2 fori, davanti 14 mm
- [ ] Fase 0 — Prototipo su breadboard
- [ ] Fase 1 — HID di base
- [ ] Fase 2 — Profili e memoria
- [ ] Fase 3 — Interfaccia del display
- [ ] Fase 4 — Protocollo seriale
- [ ] Fase 5 — Web app
- [ ] Fase 7 — Rifinitura
