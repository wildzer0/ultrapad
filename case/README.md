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

Per ora contiene solo la sede del display GC9A01 (circa 45 × 53 mm), perché i fori per switch ed encoder sono già verificati con `tol` = 0,15 mm. Per riaggiungerli: `INCLUDE_SWITCH_AND_ENCODER = True` in cima a `TestPlate.py`.

Alloggio del display, in breve:
- il display si inserisce **da sotto**, con lo schermo verso la piastra e l'appendice dei pin verso il basso;
- il PCB sta in una tasca rettangolare larga, che non segue il suo contorno;
- a tenerlo fermo sono **due perni** nei suoi due fori (uno tondo, uno a lama); un punto di colla o un pezzetto di nastro li fissano;
- il pannello entra in una tasca coperta da una cornice sottile, con la finestra visibile da 33,4 mm;
- la tasca del vetro non segue la forma del connettore: dal cerchio le pareti laterali scendono **dritte** (tangenti) per 1 mm oltre il raggio; poi un incavo stretto per l'FPC e uno per le punte dei pin.

**Stampa**
- Materiale: PLA (o PETG, se userai quello per il case: le tolleranze cambiano).
- Orientamento: **faccia superiore sul piano**, tasca del display verso l'alto.
- Supporti: **nessuno**.
- Altezza strato 0,2 mm, 3 pareti, stesso profilo del case finale.

**Cosa verificare**
1. Il PCB scende fino in fondo alla tasca, senza forzare, e poggia piano?
2. I due perni entrano nei fori? Se il perno tondo non entra, tagliarlo con un taglierino non compromette la prova: il PCB resta comunque fermo con la colla.
3. Il pannello entra nella sua tasca, e la cornice lo copre? Si vede tutta l'area attiva dalla finestra?
4. Il connettore FPC e le punte dei pin trovano posto?
5. Se qualcosa non va: dove si ferma il display, e di quanti mm circa.
