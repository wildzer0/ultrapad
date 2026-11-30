/** Profile list: pick, reorder by dragging, create, import, delete. */
import {
  closestCenter, DndContext, KeyboardSensor, PointerSensor, useSensor, useSensors, type DragEndEvent,
} from '@dnd-kit/core';
import { arrayMove, SortableContext, sortableKeyboardCoordinates, useSortable, verticalListSortingStrategy } from '@dnd-kit/sortable';
import { CSS } from '@dnd-kit/utilities';
import NumberFlow from '@number-flow/react';
import { FileUp, GripVertical, Library, MoreHorizontal, Play, Plus, Trash2 } from 'lucide-react';
import { useRef } from 'react';

import { Badge } from '@/components/ui/badge';
import { Button } from '@/components/ui/button';
import {
  DropdownMenu, DropdownMenuContent, DropdownMenuItem, DropdownMenuLabel, DropdownMenuSeparator, DropdownMenuTrigger,
} from '@/components/ui/dropdown-menu';
import { cn } from '@/lib/utils';
import type { ProfileMeta } from '@/model/types';
import { LIBRARY_PROFILES } from '@/model/library';
import { DEFAULT_PROFILES } from '@/protocol/mockPad';
import {
  activateProfile, askConfirm, createProfile, guard, importFile, openExternal, reorder, selectProfile, useStore,
} from '@/store';

function Row({ meta, open, active }: { meta: ProfileMeta; open: boolean; active: boolean }) {
  const { attributes, listeners, setNodeRef, transform, transition, isDragging } = useSortable({ id: meta.id });
  return (
    <li
      ref={setNodeRef}
      style={{ transform: CSS.Transform.toString(transform), transition }}
      className={cn(
        'group flex items-center gap-1 rounded-xl border border-transparent pr-1 transition-colors',
        open ? 'border-border bg-card shadow-sm' : 'hover:bg-accent/60',
        isDragging && 'z-10 bg-card shadow-lg',
      )}
    >
      <button
        type="button"
        className="flex h-10 w-6 shrink-0 cursor-grab touch-none items-center justify-center rounded-lg text-muted-foreground/50 outline-none hover:text-foreground focus-visible:ring-[3px] focus-visible:ring-ring active:cursor-grabbing"
        aria-label={`Riordina ${meta.name}`}
        {...attributes}
        {...listeners}
      >
        <GripVertical className="size-4" />
      </button>
      <button
        type="button"
        onClick={() => guard(() => void selectProfile(meta.id))}
        aria-current={open ? 'true' : undefined}
        className="flex min-w-0 flex-1 items-center gap-2 py-2 text-left outline-none focus-visible:underline"
      >
        <span className="size-2.5 shrink-0 rounded-full" style={{ backgroundColor: meta.color }} aria-hidden="true" />
        <span className={cn('truncate text-sm', open ? 'font-semibold' : 'font-medium')}>{meta.name}</span>
        {active && <Badge variant="success"><Play className="size-2.5 fill-current" />attivo</Badge>}
      </button>
      <DropdownMenu>
        <DropdownMenuTrigger asChild>
          <Button variant="ghost" size="icon-sm" aria-label={`Azioni per ${meta.name}`} className="opacity-60 group-hover:opacity-100 data-[state=open]:opacity-100">
            <MoreHorizontal />
          </Button>
        </DropdownMenuTrigger>
        <DropdownMenuContent align="end">
          <DropdownMenuItem disabled={active} onSelect={() => void activateProfile(meta.id)}><Play />Rendi attivo sul pad</DropdownMenuItem>
          <DropdownMenuSeparator />
          <DropdownMenuItem destructive onSelect={() => askConfirm({ kind: 'delete', id: meta.id, name: meta.name })}><Trash2 />Elimina…</DropdownMenuItem>
        </DropdownMenuContent>
      </DropdownMenu>
    </li>
  );
}

function NewProfileMenu({ onFile }: { onFile: () => void }) {
  return (
    <DropdownMenu>
      <DropdownMenuTrigger asChild>
        <Button size="sm"><Plus />Nuovo</Button>
      </DropdownMenuTrigger>
      <DropdownMenuContent align="end" className="w-60">
        <DropdownMenuItem onSelect={() => guard(() => createProfile())}><Plus />Profilo vuoto</DropdownMenuItem>
        <DropdownMenuItem onSelect={onFile}><FileUp />Da file…</DropdownMenuItem>
        <DropdownMenuSeparator />
        <DropdownMenuLabel><Library className="mr-1 inline size-3" />Profili di fabbrica</DropdownMenuLabel>
        {DEFAULT_PROFILES.map((p) => (
          <DropdownMenuItem key={p.id} onSelect={() => guard(() => openExternal(p))}>{p.name}</DropdownMenuItem>
        ))}
        <DropdownMenuSeparator />
        <DropdownMenuLabel>Altri profili pronti</DropdownMenuLabel>
        {LIBRARY_PROFILES.map((p) => (
          <DropdownMenuItem key={p.id} onSelect={() => guard(() => openExternal(p))}>{p.name}</DropdownMenuItem>
        ))}
      </DropdownMenuContent>
    </DropdownMenu>
  );
}

/** Small screens: profiles as a row of chips (reordering and delete live in the desktop layout / palette). */
export function ProfileChips() {
  const s = useStore();
  const fileInput = useRef<HTMLInputElement>(null);
  return (
    <nav aria-label="Profili" className="flex items-center gap-2">
      <ul className="-mx-4 flex min-w-0 flex-1 gap-1.5 overflow-x-auto px-4 pb-1 [scrollbar-width:none]">
        {s.metas.map((m) => {
          const open = s.draft?.id === m.id && s.draftOnPad;
          return (
            <li key={m.id} className="shrink-0">
              <button
                type="button"
                aria-current={open ? 'true' : undefined}
                onClick={() => guard(() => void selectProfile(m.id))}
                className={cn(
                  'press flex h-8 items-center gap-1.5 rounded-full border px-3 text-[13px] font-medium outline-none focus-visible:ring-[3px] focus-visible:ring-ring',
                  open ? 'border-primary/50 bg-primary/10 text-primary' : 'bg-card text-muted-foreground',
                )}
              >
                {s.active === m.id && <span className="size-1.5 rounded-full bg-success" aria-label="attivo" />}
                {m.name}
              </button>
            </li>
          );
        })}
      </ul>
      <NewProfileMenu onFile={() => fileInput.current?.click()} />
      <input
        ref={fileInput} type="file" accept="application/json,.json" hidden
        onChange={(e) => {
          const f = e.target.files?.[0];
          if (f) guard(() => void importFile(f));
          e.target.value = '';
        }}
      />
    </nav>
  );
}

export function Sidebar({ className }: { className?: string }) {
  const s = useStore();
  const fileInput = useRef<HTMLInputElement>(null);
  const sensors = useSensors(
    useSensor(PointerSensor, { activationConstraint: { distance: 6 } }),
    useSensor(KeyboardSensor, { coordinateGetter: sortableKeyboardCoordinates }),
  );

  const onDragEnd = (e: DragEndEvent) => {
    if (!e.over || e.active.id === e.over.id) return;
    const ids = s.metas.map((m) => m.id);
    const from = ids.indexOf(String(e.active.id));
    const to = ids.indexOf(String(e.over.id));
    void reorder(arrayMove(ids, from, to));
  };

  const max = s.info?.max_profiles ?? 16;
  const freeKb = Math.round((s.info?.free ?? 0) / 1024);

  return (
    <aside className={cn('flex flex-col gap-3', className)} aria-label="Profili">
      <div className="flex items-center justify-between">
        <h2 className="text-sm font-semibold">Profili</h2>
        <NewProfileMenu onFile={() => fileInput.current?.click()} />
        <input
          ref={fileInput} type="file" accept="application/json,.json" hidden
          onChange={(e) => {
            const f = e.target.files?.[0];
            if (f) guard(() => void importFile(f));
            e.target.value = '';
          }}
        />
      </div>

      <DndContext sensors={sensors} collisionDetection={closestCenter} onDragEnd={onDragEnd}>
        <SortableContext items={s.metas.map((m) => m.id)} strategy={verticalListSortingStrategy}>
          <ul className="flex flex-col gap-0.5">
            {s.metas.map((m) => (
              <Row key={m.id} meta={m} open={s.draft?.id === m.id && s.draftOnPad} active={s.active === m.id} />
            ))}
          </ul>
        </SortableContext>
      </DndContext>

      {s.draft && !s.draftOnPad && (
        <div className="rounded-xl border border-dashed bg-card/50 px-3 py-2.5 text-sm">
          <span className="font-medium">{s.draft.name}</span>
          <span className="block text-xs text-muted-foreground">Bozza: non è ancora sul pad. Premi “Salva sul pad”.</span>
        </div>
      )}

      <p className="tabular mt-1 flex items-baseline gap-1 px-1 text-xs text-muted-foreground">
        <NumberFlow value={s.metas.length} /><span>/ {max} profili ·</span><NumberFlow value={freeKb} /><span>KB liberi</span>
      </p>
    </aside>
  );
}
