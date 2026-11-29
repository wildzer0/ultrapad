/** Top bar: connect / disconnect, demo mode, live test toggle, browser support notice. */
import { webSerialSupported } from '../protocol/transport';
import { connectDemo, connectSerial, disconnect, setTestMode, useStore } from '../store';

export function ConnectBar() {
  const s = useStore();
  const supported = webSerialSupported();
  const on = s.link === 'on';

  return (
    <header class="bar">
      <h1>Macropad</h1>
      <span class={`pill ${on ? 'on' : 'off'}`}>
        {s.link === 'connecting' ? 'collegamento…' : on ? (s.demo ? 'demo' : `collegato · fw ${s.info?.fw ?? ''}`) : 'non collegato'}
      </span>
      <span class="spacer" />
      {on && !s.demo && (
        <label class="check" title="Mentre è attivo il pad non invia nulla al computer: i tasti premuti si illuminano qui">
          <input type="checkbox" checked={s.testMode} onChange={(e) => void setTestMode((e.currentTarget as HTMLInputElement).checked)} />
          Test dal vivo
        </label>
      )}
      {!on && (
        <>
          <button type="button" class="btn primary" disabled={!supported || s.link === 'connecting'} onClick={() => void connectSerial()}>
            Collega pad
          </button>
          <button type="button" class="btn" disabled={s.link === 'connecting'} onClick={() => void connectDemo()}>
            Prova senza pad
          </button>
        </>
      )}
      {on && <button type="button" class="btn" onClick={() => void disconnect()}>Scollega</button>}
      {!supported && (
        <p class="banner">
          Questo browser non supporta WebSerial. Usa <b>Chrome</b>, <b>Edge</b> o <b>Opera</b> (Safari e Firefox non lo supportano).
          Puoi comunque provare l’interfaccia con “Prova senza pad”.
        </p>
      )}
    </header>
  );
}
