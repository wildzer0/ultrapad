import { describe, expect, it } from 'vitest';

import { appHref, inlineText, type Inline, parseDoc, parseInline, parseMarkdown, searchSections, type Block } from './markdown';
import { CHEATSHEET, MANUAL } from './manualDocs';

describe('parseInline', () => {
  it('reads code, bold, italic and links', () => {
    expect(parseInline('a **b** `c d` *e* [f](#g)')).toEqual([
      { t: 'text', v: 'a ' },
      { t: 'strong', c: [{ t: 'text', v: 'b' }] },
      { t: 'text', v: ' ' },
      { t: 'code', v: 'c d' },
      { t: 'text', v: ' ' },
      { t: 'em', c: [{ t: 'text', v: 'e' }] },
      { t: 'text', v: ' ' },
      { t: 'link', href: '#g', c: [{ t: 'text', v: 'f' }] },
    ]);
  });
  it('code is verbatim and links may hold bold', () => {
    expect(parseInline('`**x**`')).toEqual([{ t: 'code', v: '**x**' }]);
    expect(inlineText(parseInline('[**Save** now](#x)'))).toBe('Save now');
  });
  it('autolinks and stray symbols', () => {
    expect(parseInline('<https://a.b/c>')).toEqual([{ t: 'link', href: 'https://a.b/c', c: [{ t: 'text', v: 'https://a.b/c' }] }]);
    expect(inlineText(parseInline('2 * 3 < 4'))).toBe('2 * 3 < 4');
  });
});

describe('parseMarkdown', () => {
  it('reads headings with unique ids, paragraphs joined over lines, lists, quotes and tables', () => {
    const blocks = parseMarkdown('# T\n\n## Same\n\nline one\nline two\n\n## Same\n\n- a\n- b\n  more\n\n1. x\n2. y\n\n> note\n> more\n\n| H1 | H2 |\n|---|---|\n| `a|b` | c |\n');
    const heads = blocks.filter((b) => b.t === 'h');
    expect(heads.map((h) => (h as { id: string }).id)).toEqual(['t', 'same', 'same-2']);
    expect(blocks.find((b) => b.t === 'p')).toMatchObject({ t: 'p' });
    const of = <K extends Block['t']>(kind: K) => blocks.find((b) => b.t === kind) as Extract<Block, { t: K }>;
    expect(inlineText(of('p').c)).toBe('line one line two');
    const ul = of('ul');
    expect(ul.items).toHaveLength(2);
    expect(inlineText(ul.items[1])).toBe('b more');
    expect(of('ol').items).toHaveLength(2);
    expect(inlineText(of('quote').c)).toBe('note more');
    const table = of('table');
    expect(table.head).toHaveLength(2);
    expect(table.rows).toHaveLength(1);
  });
});

describe('parseDoc and search', () => {
  const doc = parseDoc('# Title\n\nintro text\n\n## Alpha\n\nfoo bar\n\n### Sub one\n\nbaz\n\n## Beta\n\nfoo qux\n');
  it('splits an intro and sections with their sub-headings', () => {
    expect(doc.title).toBe('Title');
    expect(doc.intro).toHaveLength(1);
    expect(doc.sections.map((s) => s.title)).toEqual(['Alpha', 'Beta']);
    expect(doc.sections[0].subs).toEqual([{ id: 'sub-one', title: 'Sub one' }]);
  });
  it('finds the sections that contain every word, ignoring case', () => {
    expect(searchSections(doc, 'FOO').map((s) => s.id)).toEqual(['alpha', 'beta']);
    expect(searchSections(doc, 'foo baz').map((s) => s.id)).toEqual(['alpha']);
    expect(searchSections(doc, 'nothing')).toEqual([]);
    expect(searchSections(doc, '  ')).toHaveLength(2);
  });
});

describe('links', () => {
  it('maps the links of the Markdown files to the web app', () => {
    expect(appHref('#timer')).toEqual({ href: '#manual/timer', external: false });
    expect(appHref('cheatsheet.md')).toEqual({ href: '#manual/cheatsheet', external: false });
    expect(appHref('https://x.y')).toEqual({ href: 'https://x.y', external: true });
  });
});

describe('the shipped documents', () => {
  const ids = (doc: typeof MANUAL) => doc.sections.flatMap((s) => [s.id, ...s.subs.map((x) => x.id)]);

  it('the manual has the expected sections and no duplicate anchors', () => {
    expect(MANUAL.title).toMatch(/manual/i);
    for (const title of ['Quick start', 'Using the display', 'Profiles', 'Key behaviours', 'Actions', 'Timer and Pomodoro', 'Icons and colours', 'Settings reference', 'Firmware update', 'Troubleshooting', 'Limits']) {
      expect(MANUAL.sections.map((s) => s.title), title).toContain(title);
    }
    const all = ids(MANUAL);
    expect(new Set(all).size).toBe(all.length);
  });

  it('every internal link of the manual points to an existing section', () => {
    const anchors = new Set(ids(MANUAL));
    const bad: string[] = [];
    const visit = (inline: Inline[]) => {
      for (const i of inline) {
        if (i.t === 'link' && i.href.startsWith('#') && !anchors.has(i.href.slice(1))) bad.push(i.href);
        if ('c' in i) visit(i.c);
      }
    };
    for (const block of [...MANUAL.intro, ...MANUAL.sections.flatMap((s) => s.blocks)]) {
      if (block.t === 'p' || block.t === 'quote' || block.t === 'h') visit(block.c);
      if (block.t === 'ul' || block.t === 'ol') block.items.forEach(visit);
      if (block.t === 'table') [...block.head, ...block.rows.flat()].forEach(visit);
    }
    expect(bad).toEqual([]);
  });

  it('the cheatsheet is compact: a handful of short sections', () => {
    expect(CHEATSHEET.sections.length).toBeGreaterThanOrEqual(8);
    expect(CHEATSHEET.sections.map((s) => s.title)).toEqual(expect.arrayContaining(['Knob', 'Keys', 'Menu', 'Actions', 'Timer']));
    expect(CHEATSHEET.sections.reduce((n, s) => n + s.haystack.length, 0)).toBeLessThan(4500);
  });

  it('the manual mentions the limits that the app enforces', () => {
    const text = MANUAL.sections.map((s) => s.haystack).join(' ');
    for (const fact of ['16 profiles', '120 characters', '24 steps', '64', '32 icons', '6 combos', '48 × 48']) expect(text, fact).toContain(fact.toLowerCase());
  });
});
