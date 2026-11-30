/** Extra ready-made profiles (profiles/library/*.json): not installed at first boot, offered by "Nuovo > Dalla libreria". */
import type { Profile } from './types';

const files = import.meta.glob('../../../profiles/library/*.json', { eager: true, import: 'default' }) as Record<string, Profile>;

export const LIBRARY_PROFILES: Profile[] = Object.values(files).sort((a, b) => a.name.localeCompare(b.name));
