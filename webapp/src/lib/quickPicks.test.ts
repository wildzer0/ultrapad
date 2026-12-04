import { describe, expect, it } from 'vitest';

import { QUICK_GROUPS } from '@/lib/quickPicks';
import { newProfile } from '@/model/profile';
import { validateProfile } from '@/model/validate';

describe('quick picks', () => {
  it('are all valid actions with unique labels', () => {
    const labels = QUICK_GROUPS.flatMap((g) => g.picks.map((p) => p.label));
    expect(new Set(labels).size).toBe(labels.length);
    for (const group of QUICK_GROUPS) {
      for (const pick of group.picks) {
        const profile = newProfile('t', 'T');
        profile.keys[0].tap = pick.action;
        expect(validateProfile(profile), pick.label).toEqual([]);
      }
    }
  });
});
