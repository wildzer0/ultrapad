/** A profile / key icon: a custom icon from the pad, the built-in bitmap (drawn like on the pad, in the current text colour) or a glyph. */
import { useEffect } from 'react';

import { iconDataUrl } from '@/lib/iconRender';
import { cn } from '@/lib/utils';
import { ICON_BITMAPS } from '@/model/iconBitmaps';
import { customIconId } from '@/model/padIcons';
import { ICON_GLYPHS } from '@/model/profile';
import { loadIcon, useStore } from '@/store';

const MASK_STYLE = (url: string) => ({
  WebkitMaskImage: `url(${url})`, maskImage: `url(${url})`,
  WebkitMaskSize: 'contain', maskSize: 'contain',
  WebkitMaskRepeat: 'no-repeat', maskRepeat: 'no-repeat',
  WebkitMaskPosition: 'center', maskPosition: 'center',
});

function CustomIcon({ id, className }: { id: string; className?: string }) {
  const s = useStore();
  const icon = s.iconData[id];
  useEffect(() => {
    void loadIcon(id);
  }, [id, s.icons]);
  const url = icon ? iconDataUrl(icon) : '';
  if (!icon || !url) return <span aria-hidden="true" className={cn('inline-block size-[1.1em] rounded-sm bg-muted align-[-0.15em]', className)} />;
  if (icon.format === 'color') {
    return <img alt="" src={url} className={cn('inline-block size-[1.1em] shrink-0 align-[-0.15em]', className)} />;
  }
  return <span aria-hidden="true" className={cn('inline-block size-[1.1em] shrink-0 bg-current align-[-0.15em]', className)} style={MASK_STYLE(url)} />;
}

export function ProfileIcon({ name, className }: { name: string; className?: string }) {
  const custom = customIconId(name);
  if (custom) return <CustomIcon id={custom} className={className} />;
  const bitmap = ICON_BITMAPS[name];
  if (bitmap) {
    return <span aria-hidden="true" className={cn('inline-block size-[1.1em] shrink-0 bg-current align-[-0.15em]', className)} style={MASK_STYLE(bitmap)} />;
  }
  return <span aria-hidden="true" className={className}>{ICON_GLYPHS[name] ?? '⌨'}</span>;
}
