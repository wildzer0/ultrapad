import { describe, expect, it } from 'vitest';

import { legendHtml } from '@/lib/legend';
import type { Profile } from '@/model/types';

const profile: Profile = {
  id: 'p', name: 'A<b>', icon: 'keyboard', color: '#112233',
  keys: Array.from({ length: 9 }, (_, i) => ({ label: i === 0 ? 'Run & go' : `K${i + 1}` })),
} as Profile;

describe('legend', () => {
  it('has nine cells, the profile colour and escapes text', () => {
    const html = legendHtml(profile);
    expect(html.match(/class="cell"/g)).toHaveLength(9);
    expect(html).toContain('#112233');
    expect(html).toContain('Run &amp; go');
    expect(html).toContain('A&lt;b&gt;');
    expect(html).not.toContain('A<b>');
  });
});
