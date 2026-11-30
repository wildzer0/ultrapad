/** A profile icon: the custom bitmap (drawn like on the pad, in the current text colour) or a glyph. */
import { cn } from '@/lib/utils';
import { ICON_BITMAPS } from '@/model/iconBitmaps';
import { ICON_GLYPHS } from '@/model/profile';

export function ProfileIcon({ name, className }: { name: string; className?: string }) {
  const bitmap = ICON_BITMAPS[name];
  if (bitmap) {
    return (
      <span
        aria-hidden="true"
        className={cn('inline-block size-[1.1em] shrink-0 bg-current align-[-0.15em]', className)}
        style={{
          WebkitMaskImage: `url(${bitmap})`, maskImage: `url(${bitmap})`,
          WebkitMaskSize: 'contain', maskSize: 'contain',
          WebkitMaskRepeat: 'no-repeat', maskRepeat: 'no-repeat',
          WebkitMaskPosition: 'center', maskPosition: 'center',
        }}
      />
    );
  }
  return <span aria-hidden="true" className={className}>{ICON_GLYPHS[name] ?? '⌨'}</span>;
}
