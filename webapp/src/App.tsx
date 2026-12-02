import { useEffect, useState } from 'react';
import { Toaster } from 'sonner';

import { Dialogs } from '@/components/app/Dialogs';
import { Editor } from '@/components/app/Editor';
import { Header } from '@/components/app/Header';
import { PadBoard } from '@/components/app/PadBoard';
import { ProfileBar, SaveBar } from '@/components/app/ProfileBar';
import { ProfileChips, Sidebar } from '@/components/app/Sidebar';
import { Manual } from '@/components/app/Manual';
import { Welcome } from '@/components/app/Welcome';
import { Drawer, DrawerContent, DrawerDescription, DrawerTitle } from '@/components/ui/drawer';
import { TooltipProvider } from '@/components/ui/tooltip';
import { useManualRoute } from '@/lib/route';
import { useMediaQuery } from '@/lib/useMediaQuery';
import { useTheme } from '@/lib/theme';
import { getState, isDirty, openShareFromLocation, saveDraft, setDialog, useStore } from '@/store';

/** Global shortcuts: ⌘/Ctrl+K opens the palette, ⌘/Ctrl+S saves. */
function useShortcuts(): void {
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (!(e.metaKey || e.ctrlKey) || e.altKey) return;
      const s = getState();
      if (s.link !== 'on') return;
      if (e.key.toLowerCase() === 'k') {
        e.preventDefault();
        setDialog(s.dialog === 'palette' ? null : 'palette');
      } else if (e.key.toLowerCase() === 's') {
        e.preventDefault();
        if (s.draft && (isDirty(s) || !s.draftOnPad)) void saveDraft();
      }
    };
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, []);
}

export function App() {
  const s = useStore();
  const { dark } = useTheme();
  const wide = useMediaQuery('(min-width: 1024px)');
  const [sheet, setSheet] = useState(false);
  useShortcuts();
  const route = useManualRoute();
  useEffect(() => { void openShareFromLocation(); }, []);

  // On small screens the editor opens as a bottom sheet when a key is picked.
  useEffect(() => {
    if (!wide && s.pickTick > 0) setSheet(true);
  }, [s.pickTick, wide]);

  return (
    <TooltipProvider>
      <Header />
      {route ? (
        <Manual route={route} />
      ) : s.link !== 'on' || !s.draft ? (
        <Welcome />
      ) : (
        <div className="mx-auto grid max-w-[1400px] gap-6 px-4 py-6 pb-28 lg:grid-cols-[260px_minmax(0,1fr)_380px]">
          {wide ? <Sidebar className="sticky top-20 self-start" /> : <ProfileChips />}
          <main className="flex min-w-0 flex-col gap-6">
            <ProfileBar />
            <PadBoard />
          </main>
          {wide ? (
            <div className="rounded-2xl border bg-card p-5 shadow-sm lg:sticky lg:top-20 lg:max-h-[calc(100dvh-6.5rem)] lg:self-start lg:overflow-y-auto">
              <Editor />
            </div>
          ) : (
            <Drawer open={sheet} onOpenChange={setSheet}>
              <DrawerContent>
                <DrawerTitle className="sr-only">Modifica</DrawerTitle>
                <DrawerDescription className="sr-only">Scegli cosa fa il tasto selezionato</DrawerDescription>
                <div className="overflow-y-auto p-5 pb-8"><Editor /></div>
              </DrawerContent>
            </Drawer>
          )}
        </div>
      )}
      {!route && <SaveBar />}
      <Dialogs />
      <Toaster theme={dark ? 'dark' : 'light'} position="bottom-right" offset={{ bottom: 88 }} />
    </TooltipProvider>
  );
}
