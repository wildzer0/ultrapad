# Web app di UltraPad

Pagina statica (Vite + React + TypeScript + Tailwind) che configura il pad via **WebSerial**: profili, tasti, manopola, impostazioni, backup e aggiornamento del firmware. Funziona su Chrome, Edge e Opera; Safari e Firefox non supportano WebSerial (la pagina lo dice e offre comunque la demo).

```bash
cd webapp
npm install
npm run dev        # sviluppo (http://localhost:5173)
npm run build      # controlla i tipi e produce dist/
npm test           # test (logica, protocollo con pad simulato, interfaccia in jsdom)
```

WebSerial richiede una pagina servita da `https://` o da `localhost`. Per pubblicare basta caricare `dist/` su un hosting statico: il workflow `.github/workflows/pages.yml` lo fa a ogni push su `main`.

## Come si usa

1. **Collega il pad** (o **Prova senza il pad**, una demo nel browser).
2. A sinistra i profili: clicca per aprirlo, trascina la maniglia per riordinarli, `⋯` per attivarlo o eliminarlo. **Nuovo** crea un profilo vuoto, ne importa uno da file o parte dai profili di fabbrica e dalla libreria (`profiles/library/`: Browser, Terminal, Git, Presentation, Reader).
3. Al centro il pad com'è fatto. Clicca un tasto o la manopola: a destra scegli il tipo di azione (scorciatoia, testo, sequenza, media, mouse, profilo) e le sue opzioni. I tasti hanno tre momenti: **Tocco**, **Lunga** e **Con manopola** (tieni premuta la manopola e premi il tasto); la manopola ha **Orario**, **Antiorario** e **Click**. Accanto al nome del profilo scegli **icona** e **colore**; sotto il pad c'è l'**anteprima del display**.
4. **Registra** una scorciatoia premendola sulla tastiera del PC. Con "Funziona su Windows, Mac e Linux" il profilo si adatta al sistema scelto nelle Impostazioni.
5. Una barra in basso compare quando ci sono modifiche: **Salva sul pad** (`⌘S` / `Ctrl+S`) o **Annulla**. Se provi a cambiare profilo con modifiche non salvate, la pagina chiede cosa fare.
6. `⌘K` / `Ctrl+K` apre la **ricerca comandi**: cambia profilo, crea, salva, esporta, impostazioni, tema.
7. **Test dal vivo**: il pad non scrive nulla sul PC e i tasti premuti si illuminano nella pagina.

Il **pulsante della manopola** ha i gesti completi (SPEC.md §3.1): click configurabile, tenuta per vedere la mappa dei tasti, premi e ruota per scegliere il profilo o aprire il menu (l'ingranaggio). Dal menu "Collegato": Impostazioni (sistema operativo, layout, rotazione e spegnimento del display, ritorno alla Home, verso della manopola; in "Avanzate" i tempi dei gesti), Backup e ripristino, Firmware (con scrittura diretta del `.uf2` via WebUSB, `src/firmware/`). La luminosità non compare: il modulo non ha il pin BL.

## Scelte di interfaccia

Librerie, dalla lista indicata: **shadcn/ui** (componenti copiati in `src/components/ui/`, costruiti su **Radix**), **Sonner** (notifiche), **cmdk** (ricerca comandi), **Vaul** (pannello a scorrimento da basso sui telefoni), **NumberFlow** (contatori animati). Escluse perché non servono: Base UI (doppione di Radix) e le raccolte di effetti (Magic UI, Aceternity, RareUI, Beautiful UI, 21st.dev), troppo scenografiche per uno strumento di lavoro. In più `@dnd-kit` per il riordino accessibile con mouse, tocco e tastiera.

## Com'è fatta

| Cartella / file | Contenuto |
|---|---|
| `src/model/` | tipi, nomi dei tasti e registratore di combinazioni (`keys.ts`), validazione con `schema/profile.schema.json` (`validate.ts`), funzioni sui profili (`profile.ts`) |
| `src/protocol/` | client del protocollo (`client.ts`), trasporto WebSerial (`transport.ts`), pad simulato (`mockPad.ts`) |
| `src/store.ts` | stato e azioni dell'applicazione (`useSyncExternalStore`) |
| `src/components/ui/` | componenti di base in stile shadcn |
| `src/components/app/` | schermate e pannelli dell'applicazione |
| `src/lib/` | utilità (classi CSS, tema, descrizione delle azioni) |
| `src/test/` | test dell'interfaccia (jsdom + Testing Library) |
| `public/sw.js` | cache per l'uso offline dopo la prima visita |

**Fonti di verità condivise**: lo schema `schema/profile.schema.json` e i profili in `profiles/` sono importati direttamente dal repository. Se cambi lo schema, `npm test` fallisce se i profili predefiniti non lo rispettano più. Il protocollo (`PROTO` in `src/model/types.ts`) deve avere lo stesso valore di `kProto` in `firmware/src/version.h`.

Il pad simulato (`MockPad`) valida con le stesse regole ma **non è il firmware**: il comportamento sul pad vero si verifica con `docs/test-hardware.md`.
