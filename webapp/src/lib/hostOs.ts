/** Which operating system this computer runs, as far as the browser tells, and how the pad's setting compares. */
import type { HostOs } from '@/model/types';

export const OS_NAMES: Record<HostOs, string> = { win: 'Windows', mac: 'macOS', linux: 'Linux' };

interface NavigatorLike {
  platform?: string;
  userAgent?: string;
  userAgentData?: { platform?: string };
}

/** @returns the OS of this computer, or null when it cannot be told (phones, unknown systems). */
export function detectHostOs(nav: NavigatorLike = typeof navigator === 'undefined' ? {} : (navigator as NavigatorLike)): HostOs | null {
  const text = `${nav.userAgentData?.platform ?? ''} ${nav.platform ?? ''} ${nav.userAgent ?? ''}`.toLowerCase();
  if (/android|iphone|ipad|ipod|cros/.test(text)) return null; // not a computer the pad can be plugged into as a keyboard host
  if (/mac/.test(text)) return 'mac';
  if (/win/.test(text)) return 'win';
  if (/linux|x11/.test(text)) return 'linux';
  return null;
}

/** True when the pad is set for a different OS than the computer it is plugged into. */
export function osMismatch(detected: HostOs | null, padOs: HostOs | undefined): boolean {
  return !!detected && !!padOs && detected !== padOs;
}
