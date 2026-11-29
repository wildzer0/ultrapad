# Web app del Macropad

Pagina statica (Vite + TypeScript + Preact) che configura il pad via **WebSerial**: profili, tasti, encoder, impostazioni e aggiornamento del firmware. Funziona su Chrome, Edge e Opera; Safari e Firefox non supportano WebSerial (la pagina lo spiega e offre comunque la modalità demo).

```bash
cd webapp
npm install
npm run dev        # sviluppo (http://localhost:5173)
npm run build      # controlla i tipi e produce dist/
npm test           # test (logica, protocollo con pad simulato, interfaccia in jsdom)
```

WebSerial richiede una pagina servita da `https://` o da `localhost`. Per pubblicare basta caricare `dist/` su un hosting statico (es. GitHub Pages: il percorso è relativo).

## Come si usa

1. **Collega pad**: scegli il pad nella finestra del browser. **Prova senza pad** apre un pad simulato nel browser (utile per vedere l'interfaccia).
2. Scegli un profilo a sinistra (trascinalo per cambiare l'ordine, **Attiva** per renderlo quello in uso sul pad).
3. Clicca un tasto o l'encoder e modifica etichetta e azioni: tocco, pressione lunga e Fn per i tasti; orario, antiorario e click per l'encoder.
4. **Registra** una combinazione premendola sulla tastiera del PC; con "Usa PRIMARY" il profilo vale per Windows, Mac e Linux.
5. **Salva sul pad**. Gli errori di validazione compaiono sotto il nome con il percorso del campo.
6. **Test dal vivo**: il pad non invia nulla al computer e i tasti premuti si illuminano nella pagina.

Altre funzioni: importa/esporta un profilo, **Libreria** dei profili predefiniti, **Backup completo** (profili + impostazioni), impostazioni (OS, layout, luminosità, tempi, rotazione, Home), informazioni sul firmware e **riavvio in modalità aggiornamento**.

## Com'è fatta

| Cartella / file | Contenuto |
|---|---|
| `src/model/` | tipi, nomi dei tasti e registratore di combinazioni (`keys.ts`), validazione con `schema/profile.schema.json` (`validate.ts`), funzioni sui profili (`profile.ts`) |
| `src/protocol/` | client del protocollo (`client.ts`), trasporto WebSerial (`transport.ts`), pad simulato (`mockPad.ts`) |
| `src/store.ts` | stato e azioni dell'applicazione |
| `src/ui/` | componenti dell'interfaccia |
| `public/sw.js` | cache per l'uso offline dopo la prima visita |

**Fonti di verità condivise**: lo schema `schema/profile.schema.json` e i profili in `profiles/` sono importati direttamente dal repository. Se cambi lo schema, `npm test` fallisce se i profili predefiniti non lo rispettano più. Il protocollo (`PROTO` in `src/model/types.ts`) deve avere lo stesso valore di `kProto` in `firmware/src/version.h`.

Il pad simulato (`MockPad`) valida con le stesse regole ma **non è il firmware**: il comportamento sul pad vero si verifica con `docs/test-hardware.md`.
