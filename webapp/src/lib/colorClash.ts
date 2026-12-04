/** Profiles that share (or nearly share) a colour are hard to tell apart on the pad's ring: find them, suggest a free one. */
import type { ProfileMeta } from '@/model/types';

/** Distinct, bright colours that read well on the black display; tried in this order when one is needed. */
export const FREE_COLORS = [
  '#E5534B', '#7B61C9', '#2EB67D', '#36A2EB', '#F2A93B', '#E86FB0', '#3DD6D0', '#C6D43A', '#F27F3D', '#9AA5B1',
];

function rgb(hex: string): [number, number, number] {
  const n = parseInt(hex.replace('#', '').padEnd(6, '0').slice(0, 6), 16);
  return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
}

/** Euclidean distance in RGB (0..441). Below ~60 two colours look the same on a small round display. */
export function colorDistance(a: string, b: string): number {
  const [ar, ag, ab] = rgb(a);
  const [br, bg, bb] = rgb(b);
  return Math.hypot(ar - br, ag - bg, ab - bb);
}

export const SIMILAR_BELOW = 60;

/** The other profiles whose colour is too close to `color`. */
export function clashingProfiles(color: string, selfId: string, metas: ProfileMeta[]): ProfileMeta[] {
  return metas.filter((m) => m.id !== selfId && colorDistance(color, m.color) < SIMILAR_BELOW);
}

/** The first colour of FREE_COLORS that no other profile is close to (or the first one if all are taken). */
export function freeColor(selfId: string, metas: ProfileMeta[]): string {
  return FREE_COLORS.find((c) => clashingProfiles(c, selfId, metas).length === 0) ?? FREE_COLORS[0];
}
