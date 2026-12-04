import { BookOpen, Command as CommandIcon, Download, HardDriveDownload, Moon, Plug, Settings2, Sun, Unplug } from 'lucide-react';

import { Button } from '@/components/ui/button';
import {
  DropdownMenu, DropdownMenuContent, DropdownMenuItem, DropdownMenuLabel, DropdownMenuSeparator, DropdownMenuTrigger,
} from '@/components/ui/dropdown-menu';
import { Kbd } from '@/components/ui/kbd';
import { detectHostOs, osMismatch, OS_NAMES } from '@/lib/hostOs';
import { useTheme } from '@/lib/theme';
import { cn } from '@/lib/utils';
import { connectSerial, disconnect, setDialog, useStore } from '@/store';

/** Little brand mark: a 3x3 grid of dots, with the centre one lit. */
export function Logo({ className }: { className?: string }) {
  return (
    <span className={cn('grid size-8 grid-cols-3 gap-[3px] rounded-lg bg-foreground p-[5px]', className)} aria-hidden="true">
      {Array.from({ length: 9 }, (_, i) => (
        <span key={i} className={cn('rounded-[2px]', i === 4 ? 'bg-primary' : 'bg-background/80')} />
      ))}
    </span>
  );
}

export function Header() {
  const s = useStore();
  const { dark, toggle } = useTheme();
  const on = s.link === 'on';
  const padOs = s.settings?.os;
  const wrongOs = !s.demo && osMismatch(detectHostOs(), padOs);

  return (
    <header className="sticky top-0 z-30 border-b bg-background/80 backdrop-blur-md">
      <div className="mx-auto flex h-14 max-w-[1400px] items-center gap-3 px-4">
        <div className="flex items-center gap-2.5">
          <Logo />
          <span className="text-[15px] font-semibold tracking-tight">UltraPad</span>
        </div>

        <div className="ml-auto flex items-center gap-1.5">
          {on && (
            <Button variant="outline" size="sm" className="hidden text-muted-foreground sm:inline-flex" onClick={() => setDialog('palette')}>
              <CommandIcon />Cerca o esegui<Kbd className="ml-2 h-5 min-w-5 text-[10px]">⌘K</Kbd>
            </Button>
          )}
          <Button asChild variant="ghost" size="sm" className="text-muted-foreground">
            <a href="#manual" aria-label="Manual"><BookOpen /><span className="hidden sm:inline">Manual</span></a>
          </Button>
          <Button variant="ghost" size="icon" onClick={toggle} aria-label={dark ? 'Tema chiaro' : 'Tema scuro'}>
            {dark ? <Sun /> : <Moon />}
          </Button>

          {on ? (
            <DropdownMenu>
              <DropdownMenuTrigger asChild>
                <Button variant="outline" size="sm" className="gap-2">
                  <span className="size-2 rounded-full bg-success shadow-[0_0_0_3px] shadow-success/20" />
                  {s.demo ? 'Demo' : 'Collegato'}
                  {padOs && (
                    <span
                      className={cn('rounded bg-muted px-1.5 py-px text-[11px] font-medium', wrongOs ? 'bg-amber-500/20 text-amber-700 dark:text-amber-400' : 'text-muted-foreground')}
                      title={wrongOs
                        ? `Il pad è impostato per ${OS_NAMES[padOs]} ma questo computer sembra ${OS_NAMES[detectHostOs()!]}: Impostazioni → Sistema operativo`
                        : `Il pad invia le scorciatoie Ctrl/⌘ per ${OS_NAMES[padOs]}`}
                    >
                      {wrongOs && '⚠ '}{OS_NAMES[padOs]}
                    </span>
                  )}
                </Button>
              </DropdownMenuTrigger>
              <DropdownMenuContent align="end" className="w-56">
                <DropdownMenuLabel>{s.info?.name ?? 'UltraPad'} · firmware {s.info?.fw}</DropdownMenuLabel>
                <DropdownMenuItem onSelect={() => setDialog('settings')}><Settings2 />Impostazioni</DropdownMenuItem>
                <DropdownMenuItem onSelect={() => setDialog('backup')}><Download />Backup e ripristino</DropdownMenuItem>
                <DropdownMenuItem onSelect={() => setDialog('firmware')}><HardDriveDownload />Firmware</DropdownMenuItem>
                <DropdownMenuSeparator />
                <DropdownMenuItem onSelect={() => void disconnect()}><Unplug />{s.demo ? 'Esci dalla demo' : 'Scollega'}</DropdownMenuItem>
              </DropdownMenuContent>
            </DropdownMenu>
          ) : (
            <Button size="sm" disabled={s.link === 'connecting'} onClick={() => void connectSerial()}>
              <Plug />{s.link === 'connecting' ? 'Collego…' : 'Collega il pad'}
            </Button>
          )}
        </div>
      </div>
    </header>
  );
}
