/** Device information, guided firmware update (UF2) and factory reset. */
import { factoryReset, rebootToBootloader, useStore } from '../store';

export function FirmwarePanel() {
  const s = useStore();
  const info = s.info;
  const on = s.link === 'on';

  return (
    <div class="panel">
      <h3>Firmware</h3>
      {info ? (
        <dl class="info">
          <dt>Dispositivo</dt><dd>{info.name}</dd>
          <dt>Versione firmware</dt><dd>{info.fw}</dd>
          <dt>Protocollo</dt><dd>{info.proto}</dd>
          <dt>Profili</dt><dd>{info.profiles} / {info.max_profiles}</dd>
          <dt>Spazio libero</dt><dd>{(info.free / 1024).toFixed(0)} KB</dd>
        </dl>
      ) : (
        <p class="hint">Collega il pad per vedere le informazioni.</p>
      )}

      <h4>Aggiornare il firmware</h4>
      <ol class="steps">
        <li>Scarica il file <code>macropad.uf2</code> della versione che vuoi installare (dalla pagina delle release del repository, oppure compilalo da <code>firmware/</code>).</li>
        <li>Premi “Riavvia in modalità aggiornamento”: il pad si scollega e sul computer compare l’unità <b>RPI-RP2</b>.</li>
        <li>Trascina <code>macropad.uf2</code> sull’unità. Il pad si riavvia da solo e i tuoi profili e le impostazioni restano.</li>
        <li>Torna qui e premi “Collega pad”.</li>
      </ol>
      <div class="row wrap">
        <button type="button" class="btn primary" disabled={!on || s.demo}
          onClick={() => window.confirm('Il pad si riavvia in modalità aggiornamento e si scollega. Continuare?') && void rebootToBootloader()}>
          Riavvia in modalità aggiornamento
        </button>
        {s.demo && <span class="hint">Non disponibile nella demo.</span>}
      </div>
      <details>
        <summary>Il pad non risponde?</summary>
        <ul class="steps">
          <li>Tieni <b>premuta la manopola</b> mentre colleghi il cavo USB: il pad entra comunque in modalità aggiornamento.</li>
          <li>Sul pad: pressione lunga sulla manopola → <i>Settings</i> → <i>Update FW</i> (due click).</li>
          <li>Ultima risorsa: apri il case e tieni premuto BOOTSEL mentre colleghi l’USB.</li>
        </ul>
      </details>

      <h4>Ripristino</h4>
      <button type="button" class="btn danger" disabled={!on}
        onClick={() => window.confirm('Verranno eliminati TUTTI i tuoi profili e ripristinati quelli predefiniti. Continuare?') && void factoryReset()}>
        Ripristina i profili predefiniti
      </button>
    </div>
  );
}
