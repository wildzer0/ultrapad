import { describe, expect, it } from 'vitest';

import { clashingProfiles, colorDistance, freeColor } from '@/lib/colorClash';
import type { ProfileMeta } from '@/model/types';

const meta = (id: string, color: string): ProfileMeta => ({ id, name: id, icon: 'keyboard', color });

describe('colour clashes', () => {
  it('measures distance', () => {
    expect(colorDistance('#000000', '#000000')).toBe(0);
    expect(colorDistance('#FF0000', '#00FF00')).toBeGreaterThan(300);
  });
  it('finds profiles with the same or a near colour, never the profile itself', () => {
    const metas = [meta('a', '#2EB67D'), meta('b', '#2FB77E'), meta('c', '#E5534B')];
    expect(clashingProfiles('#2EB67D', 'a', metas).map((m) => m.id)).toEqual(['b']);
    expect(clashingProfiles('#36A2EB', 'a', metas)).toEqual([]);
  });
  it('suggests a colour nobody else uses', () => {
    const metas = [meta('a', '#E5534B'), meta('b', '#7B61C9')];
    const free = freeColor('a', metas);
    expect(clashingProfiles(free, 'a', metas)).toEqual([]);
  });
});
