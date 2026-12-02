/**
 * A small Markdown reader for the manual and the cheatsheet (docs/manual.md, docs/cheatsheet.md), so that the same
 * files are readable on GitHub and in the web app without a dependency. It understands exactly what those files use:
 * headings (# ## ###), paragraphs, block quotes, flat bullet and numbered lists, tables, and inline **bold**, *italic*,
 * `code` and [links](url) / <autolinks>. Pure logic, no DOM.
 */

export type Inline =
  | { t: 'text'; v: string }
  | { t: 'code'; v: string }
  | { t: 'strong'; c: Inline[] }
  | { t: 'em'; c: Inline[] }
  | { t: 'link'; href: string; c: Inline[] };

export type Block =
  | { t: 'h'; level: 1 | 2 | 3; id: string; c: Inline[] }
  | { t: 'p'; c: Inline[] }
  | { t: 'quote'; c: Inline[] }
  | { t: 'ul'; items: Inline[][] }
  | { t: 'ol'; items: Inline[][] }
  | { t: 'table'; head: Inline[][]; rows: Inline[][][] };

export function slugify(text: string): string {
  return text.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-+|-+$/g, '');
}

/** Inline formatting. Links may nest bold; code spans are taken verbatim. */
export function parseInline(text: string): Inline[] {
  const out: Inline[] = [];
  let rest = text;
  const push = (t: string) => {
    if (t) out.push({ t: 'text', v: t });
  };
  while (rest.length) {
    const code = /^`([^`]+)`/.exec(rest);
    if (code) {
      out.push({ t: 'code', v: code[1] });
      rest = rest.slice(code[0].length);
      continue;
    }
    const strong = /^\*\*(.+?)\*\*/.exec(rest);
    if (strong) {
      out.push({ t: 'strong', c: parseInline(strong[1]) });
      rest = rest.slice(strong[0].length);
      continue;
    }
    const em = /^\*([^*\s][^*]*?)\*/.exec(rest);
    if (em) {
      out.push({ t: 'em', c: parseInline(em[1]) });
      rest = rest.slice(em[0].length);
      continue;
    }
    const link = /^\[([^\]]+)\]\(([^)\s]+)\)/.exec(rest);
    if (link) {
      out.push({ t: 'link', href: link[2], c: parseInline(link[1]) });
      rest = rest.slice(link[0].length);
      continue;
    }
    const auto = /^<(https?:\/\/[^>\s]+)>/.exec(rest);
    if (auto) {
      out.push({ t: 'link', href: auto[1], c: [{ t: 'text', v: auto[1] }] });
      rest = rest.slice(auto[0].length);
      continue;
    }
    // plain text up to the next character that may start something
    const next = rest.slice(1).search(/[`*[<]/);
    const end = next < 0 ? rest.length : next + 1;
    push(rest.slice(0, end));
    rest = rest.slice(end);
  }
  return out;
}

/** Plain text of inline content (for search and for heading ids). */
export function inlineText(inline: Inline[]): string {
  return inline.map((i) => (i.t === 'text' || i.t === 'code' ? i.v : inlineText(i.c))).join('');
}

function splitRow(line: string): string[] {
  const body = line.trim().replace(/^\|/, '').replace(/\|$/, '');
  return body.split('|').map((cell) => cell.trim());
}

const isSeparator = (line: string) => /^\s*\|?\s*:?-{2,}:?\s*(\|\s*:?-{2,}:?\s*)*\|?\s*$/.test(line);

export function parseMarkdown(source: string): Block[] {
  const lines = source.replace(/\r\n/g, '\n').split('\n');
  const blocks: Block[] = [];
  const used = new Map<string, number>();
  const uniqueId = (text: string) => {
    const base = slugify(text) || 'section';
    const n = (used.get(base) ?? 0) + 1;
    used.set(base, n);
    return n === 1 ? base : `${base}-${n}`;
  };
  let index = 0;
  while (index < lines.length) {
    const line = lines[index];
    if (!line.trim()) {
      index++;
      continue;
    }
    const heading = /^(#{1,3})\s+(.+?)\s*#*$/.exec(line);
    if (heading) {
      const c = parseInline(heading[2]);
      blocks.push({ t: 'h', level: heading[1].length as 1 | 2 | 3, id: uniqueId(inlineText(c)), c });
      index++;
      continue;
    }
    if (line.trim().startsWith('|') && index + 1 < lines.length && isSeparator(lines[index + 1])) {
      const head = splitRow(line).map(parseInline);
      const rows: Inline[][][] = [];
      index += 2;
      while (index < lines.length && lines[index].trim().startsWith('|')) {
        rows.push(splitRow(lines[index]).map(parseInline));
        index++;
      }
      blocks.push({ t: 'table', head, rows });
      continue;
    }
    if (/^>\s?/.test(line)) {
      const parts: string[] = [];
      while (index < lines.length && /^>\s?/.test(lines[index])) parts.push(lines[index++].replace(/^>\s?/, ''));
      blocks.push({ t: 'quote', c: parseInline(parts.join(' ').trim()) });
      continue;
    }
    const listKind = /^\s*[-*]\s+/.test(line) ? 'ul' : /^\s*\d+\.\s+/.test(line) ? 'ol' : null;
    if (listKind) {
      const marker = listKind === 'ul' ? /^\s*[-*]\s+/ : /^\s*\d+\.\s+/;
      const items: Inline[][] = [];
      while (index < lines.length && marker.test(lines[index])) {
        let text = lines[index++].replace(marker, '');
        // a continuation line (indented, not a new item) belongs to the same item
        while (index < lines.length && /^\s{2,}\S/.test(lines[index]) && !marker.test(lines[index])) text += ' ' + lines[index++].trim();
        items.push(parseInline(text));
      }
      blocks.push({ t: listKind, items });
      continue;
    }
    const parts: string[] = [];
    while (index < lines.length && lines[index].trim() && !/^(#{1,3}\s|>|\s*[-*]\s+|\s*\d+\.\s+)/.test(lines[index]) && !lines[index].trim().startsWith('|')) {
      parts.push(lines[index++].trim());
    }
    if (parts.length === 0) {
      parts.push(line.trim());
      index++;
    }
    blocks.push({ t: 'p', c: parseInline(parts.join(' ')) });
  }
  return blocks;
}

// ---- Sections (for the table of contents and the search) ----------------------------------------------------------

export interface Section {
  id: string;
  title: string;
  /** The h3 headings inside. */
  subs: { id: string; title: string }[];
  blocks: Block[];
  /** Plain text, lower case, for searching. */
  haystack: string;
}

export interface Doc {
  title: string;
  /** Blocks before the first h2 (the introduction). */
  intro: Block[];
  sections: Section[];
}

function blockText(block: Block): string {
  switch (block.t) {
    case 'h':
    case 'p':
    case 'quote':
      return inlineText(block.c);
    case 'ul':
    case 'ol':
      return block.items.map(inlineText).join(' ');
    case 'table':
      return [...block.head, ...block.rows.flat()].map(inlineText).join(' ');
  }
}

export function parseDoc(source: string): Doc {
  const blocks = parseMarkdown(source);
  const title = blocks.find((b) => b.t === 'h' && b.level === 1);
  const doc: Doc = { title: title ? inlineText((title as Extract<Block, { t: 'h' }>).c) : '', intro: [], sections: [] };
  let current: Section | null = null;
  for (const block of blocks) {
    if (block.t === 'h' && block.level === 1) continue;
    if (block.t === 'h' && block.level === 2) {
      current = { id: block.id, title: inlineText(block.c), subs: [], blocks: [block], haystack: '' };
      doc.sections.push(current);
      continue;
    }
    if (!current) {
      doc.intro.push(block);
      continue;
    }
    if (block.t === 'h' && block.level === 3) current.subs.push({ id: block.id, title: inlineText(block.c) });
    current.blocks.push(block);
  }
  for (const section of doc.sections) section.haystack = section.blocks.map(blockText).join(' \n ').toLowerCase();
  return doc;
}

/** Sections that contain every word of the query (case-insensitive). */
export function searchSections(doc: Doc, query: string): Section[] {
  const words = query.toLowerCase().split(/\s+/).filter(Boolean);
  if (!words.length) return doc.sections;
  return doc.sections.filter((s) => words.every((w) => s.haystack.includes(w)));
}

/** Where a link of the Markdown files goes inside the web app. */
export function appHref(href: string): { href: string; external: boolean } {
  if (/^https?:/.test(href)) return { href, external: true };
  if (href === 'cheatsheet.md') return { href: '#manual/cheatsheet', external: false };
  if (href === 'manual.md') return { href: '#manual', external: false };
  if (href.startsWith('#') && !href.startsWith('#manual')) return { href: `#manual/${href.slice(1)}`, external: false };
  return { href, external: false };
}
