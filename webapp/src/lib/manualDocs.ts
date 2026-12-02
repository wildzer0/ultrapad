/** The manual and the cheatsheet: the Markdown files in docs/ (one source for GitHub and for the web app). */
import cheatsheetSource from '../../../docs/cheatsheet.md?raw';
import manualSource from '../../../docs/manual.md?raw';

import { parseDoc } from './markdown';

export const MANUAL = parseDoc(manualSource);
export const CHEATSHEET = parseDoc(cheatsheetSource);
