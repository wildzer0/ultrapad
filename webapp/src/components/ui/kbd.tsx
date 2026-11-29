import * as React from 'react';

import { cn } from '@/lib/utils';

/** A keyboard key shown as a keycap (used for combinations and shortcuts). */
function Kbd({ className, ...props }: React.ComponentProps<'kbd'>) {
  return (
    <kbd
      className={cn(
        'inline-flex h-6 min-w-6 items-center justify-center rounded-md border border-b-2 border-border bg-card px-1.5 font-mono text-[11px] font-medium text-foreground shadow-xs',
        className,
      )}
      {...props}
    />
  );
}

export { Kbd };
