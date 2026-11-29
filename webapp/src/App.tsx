import { useState } from 'preact/hooks';

import { ActionEditor } from './ui/ActionEditor';
import { ConnectBar } from './ui/ConnectBar';
import { DisplayPreview } from './ui/DisplayPreview';
import { FirmwarePanel } from './ui/FirmwarePanel';
import { PadView } from './ui/PadView';
import { ProfileHeader } from './ui/ProfileHeader';
import { ProfileList } from './ui/ProfileList';
import { SettingsPanel } from './ui/SettingsPanel';
import { Toasts } from './ui/Toasts';
import { useStore } from './store';

type Tab = 'editor' | 'settings' | 'firmware';

export function App() {
  const s = useStore();
  const [tab, setTab] = useState<Tab>('editor');

  return (
    <div class="app">
      <ConnectBar />
      <nav class="tabs">
        <button type="button" class={tab === 'editor' ? 'tab active' : 'tab'} onClick={() => setTab('editor')}>Profili e tasti</button>
        <button type="button" class={tab === 'settings' ? 'tab active' : 'tab'} onClick={() => setTab('settings')}>Impostazioni</button>
        <button type="button" class={tab === 'firmware' ? 'tab active' : 'tab'} onClick={() => setTab('firmware')}>Firmware</button>
      </nav>

      {tab === 'editor' && (
        <main class="editor">
          <ProfileList />
          <section class="center">
            {s.draft ? (
              <>
                <ProfileHeader />
                <PadView />
                <DisplayPreview />
              </>
            ) : (
              <div class="panel welcome">
                <h2>Configura il tuo Macropad</h2>
                <p>Collega il pad con un cavo USB e premi <b>Collega pad</b>, oppure prova l’interfaccia con <b>Prova senza pad</b>.</p>
                <p>Puoi anche aprire un profilo salvato (<b>Importa file…</b>) o partire da uno predefinito (<b>Libreria</b>).</p>
              </div>
            )}
          </section>
          <section class="right">
            <ActionEditor />
          </section>
        </main>
      )}
      {tab === 'settings' && <main class="single"><SettingsPanel /></main>}
      {tab === 'firmware' && <main class="single"><FirmwarePanel /></main>}
      <Toasts />
    </div>
  );
}
