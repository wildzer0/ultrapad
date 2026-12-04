import { describe, expect, it } from 'vitest';

import { detectHostOs, osMismatch } from '@/lib/hostOs';

describe('host OS detection', () => {
  it('recognises the three systems', () => {
    expect(detectHostOs({ platform: 'MacIntel', userAgent: 'Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7)' })).toBe('mac');
    expect(detectHostOs({ userAgentData: { platform: 'Windows' }, userAgent: 'x' })).toBe('win');
    expect(detectHostOs({ platform: 'Win32', userAgent: 'Mozilla/5.0 (Windows NT 10.0)' })).toBe('win');
    expect(detectHostOs({ platform: 'Linux x86_64', userAgent: 'Mozilla/5.0 (X11; Linux x86_64)' })).toBe('linux');
  });
  it('does not guess for phones, Chromebooks or nothing', () => {
    expect(detectHostOs({ platform: 'Linux armv8l', userAgent: 'Mozilla/5.0 (Linux; Android 14)' })).toBeNull();
    expect(detectHostOs({ platform: 'iPhone', userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 17_0)' })).toBeNull();
    expect(detectHostOs({})).toBeNull();
  });
  it('flags a mismatch only when both are known and different', () => {
    expect(osMismatch('mac', 'win')).toBe(true);
    expect(osMismatch('mac', 'mac')).toBe(false);
    expect(osMismatch(null, 'win')).toBe(false);
    expect(osMismatch('mac', undefined)).toBe(false);
  });
});
