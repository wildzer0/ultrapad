# Case — script per Fusion 360

Il case è parametrico e si genera con script Python per l'API di Fusion 360. La specifica è in `SPEC.md` §9.

```
case/
  TestPlate/            piastra di prova (fase 6a)  ← disponibile
    TestPlate.py
    TestPlate.manifest
  FastenerTest/         mini-piastra: magneti, viti M3, dadi (fase 6a)
    FastenerTest.py
    FastenerTest.manifest
  Macropad/             case completo: TopPlate, Base, Lid, CableDoor (fase 6b)
    Macropad.py
    Macropad.manifest
  Plug/                 tappo bianco/nero in rilievo per la finestra del display (se il display manca)
    Plug.py
    Plug.manifest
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

## Mini-piastra viti e magneti (FastenerTest)

Piccola (circa 44 × 33 × 5 mm, ~9 g) e veloce da stampare. Si lancia come TestPlate: cartella `case/FastenerTest`.

**Stampa:** distesa, faccia superiore in alto, nessun supporto, stesso materiale e profilo del case.

**Come è fatta.** Guardando la piastra dall'alto, con lo **spigolo tagliato in alto a sinistra**, ogni riga cresce **da sinistra a destra**:

| Riga | Contenuto | Diametri / misure di progetto |
|---|---|---|
| Dietro | 4 fori guida per le viti M3 (la vite si fa il filetto nella plastica) | 2,5 · 2,6 · 2,7 · 2,8 mm |
| Centro | 2 sedi esagonali per dadi M3 (dal basso) + 2 fori passanti per la vite | dadi 5,7 e 5,9 mm tra i lati piani · fori 3,2 e 3,4 mm |
| Davanti | 4 sedi per magneti 4 × 2 mm (dall'alto) | 4,1 · 4,2 · 4,3 · 4,4 mm, profonde 2,2 mm |

**Cosa provare**
1. **Viti**: avvita una vite M3 in ciascun foro guida. Quale entra con fatica ma senza forzare troppo e tiene? Prova con le lunghezze che userai, e prova a toglierla e rimetterla 3–4 volte per vedere se tiene ancora.
2. **Dadi**: il dado entra nella sede esagonale e sta fermo senza girare? Con quale dei due (5,7 / 5,9 mm)? Poi avvita la vite dall'altro lato.
3. **Fori passanti**: la vite scorre libera in quello da 3,2? O serve 3,4?
4. **Magneti**: il magnete entra a mano (o con una leggera pressione) e resta in sede senza uscire da solo? Con quale diametro? Controlla anche la profondità: il magnete deve restare a filo o appena sotto.
5. Se sei in dubbio sulla polarità: segna i magneti in modo che si attraggano (base-coperchio), perché con i pochi pezzi che hai la polarità conta.

Scrivimi quali misure hai scelto: sono quelle che metto nel case.

## Case completo (Macropad)

Si lancia come gli altri script: cartella `case/Macropad`, script **Macropad**. Crea un nuovo documento con quattro componenti, ognuno con la sua timeline:

| Componente | Cosa è |
|---|---|
| **TopPlate** | piastra da 1,5 mm inclinata di 12°: 9 fori switch, foro encoder, sede del display (quella verificata con la piastra di prova), 4 fori per le viti M3 |
| **Base** | vaschetta con pareti verticali e cima a cuneo: colonnine per le viti, colonnine del Pico (viti M2), apertura USB, sedi per i piedini e per i magneti |
| **Lid** | coperchio che copre il pad (magneti nelle pareti laterali). Girato e messo sotto il pad fa da supporto (+7°, totale 19°). Nella parte alta c'è il vano portacavo |
| **CableDoor** | sportello del vano portacavo, sul retro del coperchio, tenuto da due magneti |

**Forme morbide.** Gli spigoli verticali esterni di piastra e base hanno un raccordo da 6 mm (`corner_r`), quelli del coperchio lo seguono in modo concentrico; lo spigolo inferiore della base è raccordato a 2 mm (`base_edge_r`) su tutto il perimetro, angoli compresi, quello superiore del coperchio a 3 mm (`lid_top_r`), gli angoli dello sportello a 1,5 mm (`door_r`). Se un raccordo non si applica, lo script lo segnala tra gli avvisi finali e il modello resta completo.

**Logo.** Sulla piastra, tra la griglia dei tasti e l'encoder, ci sono 3 × 3 puntini, come una piccola griglia di tasti: i 7 che formano una **U** (per *Ultrapad*) sono incisi a 0,8 mm, gli altri due, appena visibili, a 0,3 mm. Misure e profondità in `logo_*`. Con `MIRROR = True` il logo passa dall'altro lato dell'encoder.

**Dimensioni risultanti** (con i parametri attuali): base circa 118 × 74 mm, altezza davanti 16 mm, dietro circa 26 mm; coperchio alto circa 52 mm davanti e 62 mm dietro (lo spessore del vano portacavo pesa circa 13 mm: per abbassarlo riduci `bay_h`, o rinuncia al vano).

**Parametri.** Tutte le misure sono nella tabella `PARAMS` in cima a `Macropad.py` (e in Fusion: Modify → Change Parameters). Le posizioni sono calcolate dallo script, quindi dopo un cambio **rilancia lo script**. `MIRROR = True` sposta display e encoder a sinistra.

**Scelte da verificare** (valori di partenza, modificabili):
- Viti M3 dirette nella plastica: foro guida 2,7 mm nelle colonnine, foro passante 3,4 mm nella piastra. I dadi M3 non sono ancora previsti (si possono aggiungere).
- Magneti 4×2 mm: sedi 4,2 × 2,2 mm. Nelle pareti la parete residua è 0,8 mm. Per il coperchio: 2 magneti per lato lungo, sulle pareti. Per il supporto: 4 magneti sotto la base e 4 sulla cima inclinata del coperchio. **Rispetta la polarità**: in ogni coppia i due magneti devono attrarsi.
- Il Pico è montato **a faccia in su, sotto la griglia dei tasti** (colonna centrale), con l'estremità USB contro la parete posteriore; non sta più sotto display ed encoder. Si fissa con **4 viti M2 autofilettanti da 6 mm** (testa Ø ≤ 4 mm) in colonnine Ø5,5 mm alte 3,5 mm, foro guida 1,7 mm profondo 5 mm (`pico_screw_pilot_d`, `pico_screw_depth`). Se il foro guida risulta stretto o largo, cambia `pico_screw_pilot_d`. Lo script avvisa se tra il Pico e i pin degli switch restano meno di 1 mm. Nessuna apertura sul fondo: per il pulsante BOOTSEL si apre il case (la piastra con il display si toglie con le 4 viti).
- Il modulo encoder KY-040 è tenuto dal suo dado sulla piastra: non ci sono colonnine per i suoi fori.
- Apertura USB 11,5 × 8,5 mm, centrata sull'asse del connettore: spina del cavo 10,5 × 7,5 mm (`usb_plug_w`, `usb_plug_h`) più 1 mm di gioco (`usb_clear`).
- I pin del display vanno comunque tagliati corti (circa 3 mm sotto il PCB): sotto non c'è più il Pico, ma è meno ingombro.

**Stampa** (da confermare con la prima prova)
- Materiale PLA o PETG, stesso profilo della piastra di prova.
- **TopPlate**: faccia superiore sul piano, nessun supporto.
- **Base**: appoggiata sul fondo piatto, aperta verso l'alto. Le sedi dei magneti nelle pareti sono orizzontali: servono ponti molto corti (2 mm), normalmente senza supporti. Le sedi nel fondo si aprono sul piano di stampa.
- **Lid**: capovolto, con la faccia superiore inclinata sul piano. Se la slitta del piano lo permette, in alternativa appoggialo sul lato aperto (bordo) con supporti solo per il vano portacavo.
- **CableDoor**: piatto, sul lato esterno.

**Per la prima stampa** consiglio **TopPlate e Base** prima di tutto (si montano tasti, display, encoder e Pico). Il coperchio dopo, quando sai che la base è giusta.

## Tappo per la finestra del display (Plug)

Tappo bianco con disegno nero a intarsio, per stampante multicolore. Si **preme da fuori**, nella finestra rotonda del display, e resta **in rilievo** di 1,2 mm sul piano. Si lancia come gli altri script (cartella `case/Plug`).

**Disegno.** Calotta rotonda con il bordo superiore arrotondato, un anello nero sottile vicino al bordo e al centro una griglia 3×3 di tasti con angoli arrotondati (il macropad stesso), dove il tasto centrale è un punto tondo (la manopola). Sotto, il testo `LOGO_TEXT` ("ULTRAPAD", cambialo in cima allo script). Sotto il bordo c'è una piccola tacca per sollevare il tappo con un'unghia.

**Corpi.** Lo script crea **1 corpo bianco** (`Plug_White`) e più corpi **neri** (`Plug_Black_1…`) che riempiono esattamente gli incavi del bianco, a filo.

**Come tiene.** Il gambo riempie la finestra e ha 6 piccole nervature a pressione (0,12 mm di interferenza). La parete della finestra è però spessa solo 0,6 mm, quindi l'attrito è modesto: per un fissaggio sicuro metti un anello di biadesivo sottile sotto il bordo, oppure una goccia di colla. Non ho previsto ganci a scatto: servirebbero dita flessibili lunghe, e qui non c'è spazio.

**Stampa**
1. In Fusion seleziona tutti i corpi → **Save as Mesh** → formato **3MF**, così bianco e neri restano oggetti separati.
2. Nello slicer assegna il filamento bianco al corpo bianco e il nero ai corpi neri.
3. Stampa con la **faccia del disegno verso il basso** (nello slicer "appoggia su faccia" sulla faccia con il disegno): superficie liscia e nitida, nessun supporto, il gambo punta in alto.

**Misure.** I valori predefiniti vengono da `Macropad.py` (finestra 33,4 mm, pelle 0,6 mm). Hai ritoccato il case a mano? Misura la finestra e la pelle e correggi `plug_window_d` e `plug_frame_t`. Per stringere o allentare il gambo cambia `plug_tol` (0,15 mm per lato; prova 0,1 o 0,2). Il diametro della calotta (`plug_rim`) deve restare entro lo spazio libero attorno alla finestra: controllalo sul case.

> Lo script non è stato eseguito: in questo ambiente non c'è Fusion. Ogni elemento del disegno è in un blocco a sé: se uno fallisce lo script lo segnala e prosegue. Se compare un errore, mandami il messaggio completo con il nome del passo.
