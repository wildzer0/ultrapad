# Case — script per Fusion 360

Il case è parametrico e si genera con script Python per l'API di Fusion 360. La specifica è in `SPEC.md` §9.

```
case/
  TestPlate/            piastra di prova (fase 6a)  ← disponibile
    TestPlate.py
    TestPlate.manifest
  (Macropad/)           case completo (fase 6b)     ← dopo l'esito della piastra di prova
```

Fusion richiede che la cartella, il file `.py` e il file `.manifest` abbiano lo **stesso nome**.

## Come lanciare uno script in Fusion

1. Apri Fusion 360.
2. Menu **Utilities** (barra in alto) → **Add-Ins** → **Scripts and Add-Ins** (scorciatoia `Shift+S`).
3. Scheda **Scripts**, premi il **+** accanto a "My Scripts" → **Script or add-in from device**.
4. Scegli la cartella `case/TestPlate` (la cartella, non il file `.py`).
5. Seleziona **TestPlate** nell'elenco e premi **Run**.

Ogni esecuzione crea un **nuovo documento**: non tocca quello aperto. Se qualcosa va storto compare una finestra con il passo che è fallito e il messaggio d'errore: copialo e mandamelo.

Per modificare una misura cambia la tabella `PARAMS` in cima a `TestPlate.py` e rilancia. I parametri sono visibili anche in Fusion (**Modify → Change Parameters**), con nomi e commenti. Gli schizzi hanno le quote collegate ai parametri, ma la posizione dei fori è calcolata dallo script: dopo un cambio di misure rilancia sempre lo script invece di modificare i parametri a mano.

> Se Fusion usa l'orientamento "Y verso l'alto", la piastra appare in piedi. La geometria è corretta; per averla distesa: Preferences → General → Default modeling orientation → Z up.

## Piastra di prova (TestPlate)

Contiene: 1 foro per switch MX, 1 foro per l'encoder, la sede del display GC9A01 (finestra per il vetro, tasca per il PCB, scasso per l'appendice dei pin rivolta verso il basso come nel case finale, due perni per i fori del PCB). Circa 68 × 52 mm, pochi grammi.

**Stampa**
- Materiale: PLA (o PETG, se userai quello per il case: le tolleranze cambiano).
- Orientamento: **faccia superiore sul piano** (la faccia liscia con i fori in basso, la tasca del display verso l'alto).
- Supporti: **nessuno**.
- Altezza strato 0,2 mm, 3 pareti, riempimento 15–20 % (la piastra è quasi tutta parete).
- Stampa con la **stessa macchina, stesso materiale e stessi profili** del case finale.

**Cosa verificare** (ti serve un calibro)
1. **Switch**: il Mako entra a scatto e non gioca? Misura il lato del foro (previsto 14,15 mm di progetto).
2. **Encoder**: il filetto M7 passa, il dado avvita, l'albero gira libero? Foro di progetto 7,35 mm.
3. **Display**: il PCB entra nella tasca senza forzare? Il vetro entra nella finestra e sta 0,2 mm sotto la faccia superiore? La linguetta con i pin entra nello scasso?
4. Scrivimi le misure reali dei fori (switch, encoder, finestra, tasca) e come sono stati: stretto, giusto, lasco. Correggo `tol` o i singoli parametri.

5. **Fori del display**: i due perni stampati (Ø 1,85 mm) entrano nei fori del PCB? Se non combaciano, misura di quanto sono fuori posto (verso il centro, verso il bordo, a sinistra o a destra).
I perni escono 0,8 mm sotto il PCB: per la prova basta una goccia di colla o toccarli con il saldatore. Valuteremo le viti M2 nel case completo.
