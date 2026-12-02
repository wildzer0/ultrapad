/** The manual and the cheatsheet (docs/manual.md, docs/cheatsheet.md): contents, search, anchors and printing. */
import { ArrowLeft, Printer, Search } from 'lucide-react';
import { Fragment, useEffect, useMemo, useRef, useState } from 'react';

import { Button } from '@/components/ui/button';
import { Input } from '@/components/ui/input';
import { appHref, searchSections, type Block, type Inline, type Section } from '@/lib/markdown';
import { CHEATSHEET, MANUAL } from '@/lib/manualDocs';
import type { ManualRoute } from '@/lib/route';
import { cn } from '@/lib/utils';

/** Text with the searched words marked. */
function Highlight({ text, words }: { text: string; words: string[] }) {
  if (!words.length) return <>{text}</>;
  const pattern = new RegExp(`(${words.map((w) => w.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')).join('|')})`, 'gi');
  return (
    <>
      {text.split(pattern).map((part, i) =>
        i % 2 === 1 ? <mark key={i} className="rounded bg-primary/25 px-0.5 text-foreground">{part}</mark> : <Fragment key={i}>{part}</Fragment>,
      )}
    </>
  );
}

function Inlines({ items, words }: { items: Inline[]; words: string[] }) {
  return (
    <>
      {items.map((item, i) => {
        switch (item.t) {
          case 'text': return <Highlight key={i} text={item.v} words={words} />;
          case 'code': return <code key={i} className="rounded bg-muted px-1 py-0.5 font-mono text-[0.85em]"><Highlight text={item.v} words={words} /></code>;
          case 'strong': return <strong key={i} className="font-semibold"><Inlines items={item.c} words={words} /></strong>;
          case 'em': return <em key={i}><Inlines items={item.c} words={words} /></em>;
          case 'link': {
            const { href, external } = appHref(item.href);
            return (
              <a key={i} href={href} {...(external ? { target: '_blank', rel: 'noreferrer' } : {})} className="text-primary underline-offset-2 hover:underline">
                <Inlines items={item.c} words={words} />
              </a>
            );
          }
        }
      })}
    </>
  );
}

function Blocks({ blocks, words, compact }: { blocks: Block[]; words: string[]; compact?: boolean }) {
  return (
    <>
      {blocks.map((block, i) => {
        switch (block.t) {
          case 'h': {
            if (block.level === 1) return null;
            const Tag = block.level === 2 ? 'h2' : 'h3';
            return (
              <Tag key={i} id={block.id}
                className={cn('scroll-mt-36 font-semibold tracking-tight',
                  block.level === 2 ? (compact ? 'mb-1.5 text-sm uppercase tracking-wide text-primary' : 'mb-3 mt-10 border-b pb-2 text-2xl') : 'mb-2 mt-6 text-lg')}>
                <Inlines items={block.c} words={words} />
              </Tag>
            );
          }
          case 'p': return <p key={i} className={cn('leading-relaxed', compact ? 'my-1 text-xs' : 'my-3')}><Inlines items={block.c} words={words} /></p>;
          case 'quote': return (
            <blockquote key={i} className={cn('rounded-lg border-l-4 border-primary/60 bg-primary/5 px-4 py-2 leading-relaxed', compact ? 'my-1 text-xs' : 'my-4 text-sm')}>
              <Inlines items={block.c} words={words} />
            </blockquote>
          );
          case 'ul': return (
            <ul key={i} className={cn('list-disc space-y-1 pl-6', compact ? 'my-1 text-xs' : 'my-3')}>
              {block.items.map((item, n) => <li key={n}><Inlines items={item} words={words} /></li>)}
            </ul>
          );
          case 'ol': return (
            <ol key={i} className={cn('list-decimal space-y-1 pl-6', compact ? 'my-1 text-xs' : 'my-3')}>
              {block.items.map((item, n) => <li key={n}><Inlines items={item} words={words} /></li>)}
            </ol>
          );
          case 'table': return (
            <div key={i} className={cn('overflow-x-auto', compact ? 'my-1' : 'my-4')}>
              <table className={cn('w-full border-collapse text-left', compact ? 'text-[11px] leading-snug' : 'text-sm')}>
                <thead>
                  <tr className="border-b">
                    {block.head.map((cell, n) => <th key={n} className={cn('font-semibold text-muted-foreground', compact ? 'py-0.5 pr-2' : 'px-3 py-2')}><Inlines items={cell} words={words} /></th>)}
                  </tr>
                </thead>
                <tbody>
                  {block.rows.map((row, r) => (
                    <tr key={r} className="border-b last:border-0 align-top">
                      {row.map((cell, n) => <td key={n} className={compact ? 'py-0.5 pr-2' : 'px-3 py-2'}><Inlines items={cell} words={words} /></td>)}
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          );
        }
      })}
    </>
  );
}

function TabLink({ href, active, children }: { href: string; active: boolean; children: React.ReactNode }) {
  return (
    <a href={href} aria-current={active ? 'page' : undefined}
      className={cn('rounded-lg px-3 py-1.5 text-sm font-medium outline-none focus-visible:ring-[3px] focus-visible:ring-ring', active ? 'bg-primary/10 text-primary' : 'text-muted-foreground hover:bg-accent hover:text-foreground')}>
      {children}
    </a>
  );
}

export function Manual({ route }: { route: ManualRoute }) {
  const [query, setQuery] = useState('');
  const words = useMemo(() => query.toLowerCase().split(/\s+/).filter(Boolean), [query]);
  const shown: Section[] = useMemo(() => searchSections(MANUAL, query), [query]);
  const cheat = route.tab === 'cheatsheet';

  // Following a link to a section clears the search (it may hide that section) and scrolls to it once it is on the page.
  const pending = useRef<string | undefined>(route.anchor);
  useEffect(() => {
    pending.current = route.anchor;
    if (route.anchor) setQuery('');
    else window.scrollTo(0, 0);
  }, [route.tab, route.anchor]);
  useEffect(() => {
    const target = pending.current ? document.getElementById(pending.current) : null;
    if (target) {
      target.scrollIntoView();
      pending.current = undefined;
    }
  });

  return (
    <div className="manual-page mx-auto max-w-[1100px] px-4 pb-16">
      <div className="no-print sticky top-14 z-20 -mx-4 flex flex-wrap items-center gap-2 border-b bg-background/90 px-4 py-2.5 backdrop-blur-md">
        <Button asChild variant="ghost" size="sm"><a href="#"><ArrowLeft />Back to the app</a></Button>
        <nav aria-label="Manual sections" className="flex gap-1">
          <TabLink href="#manual" active={!cheat}>Manual</TabLink>
          <TabLink href="#manual/cheatsheet" active={cheat}>Cheatsheet</TabLink>
        </nav>
        {!cheat ? (
          <div className="relative ml-auto w-full sm:w-72">
            <Search className="pointer-events-none absolute left-2.5 top-1/2 size-4 -translate-y-1/2 text-muted-foreground" />
            <Input type="search" aria-label="Search the manual" placeholder="Search the manual…" value={query} onChange={(e) => setQuery(e.target.value)} className="pl-8" />
          </div>
        ) : (
          <Button variant="outline" size="sm" className="ml-auto" onClick={() => window.print()}><Printer />Print</Button>
        )}
      </div>

      {cheat ? (
        <main className="cheatsheet pt-6">
          <h1 className="mb-1 text-3xl font-semibold tracking-tight">{CHEATSHEET.title}</h1>
          <p className="mb-5 text-sm text-muted-foreground">Everything you need at a glance. Print it with the button above (A4 landscape fits it best).</p>
          <div className="columns-1 gap-4 sm:columns-2 lg:columns-3">
            {CHEATSHEET.sections.map((section) => (
              <section key={section.id} aria-label={section.title} className="mb-4 break-inside-avoid rounded-xl border bg-card p-3">
                <Blocks blocks={section.blocks} words={[]} compact />
              </section>
            ))}
          </div>
        </main>
      ) : (
        <div className="grid gap-8 pt-6 lg:grid-cols-[230px_minmax(0,1fr)]">
          <nav aria-label="Contents" className="no-print lg:sticky lg:top-32 lg:max-h-[calc(100dvh-9rem)] lg:self-start lg:overflow-y-auto">
            <p className="mb-2 text-xs font-medium uppercase tracking-wide text-muted-foreground">Contents</p>
            {shown.length === 0 && <p className="text-sm text-muted-foreground">Nothing found.</p>}
            <ul className="flex flex-col gap-0.5">
              {shown.map((section) => (
                <li key={section.id}>
                  <a href={`#manual/${section.id}`} className="block rounded-md px-2 py-1 text-sm hover:bg-accent">{section.title}</a>
                  {!query && section.subs.length > 0 && (
                    <ul className="ml-3 border-l pl-2">
                      {section.subs.map((sub) => <li key={sub.id}><a href={`#manual/${sub.id}`} className="block rounded-md px-2 py-0.5 text-[13px] text-muted-foreground hover:bg-accent hover:text-foreground">{sub.title}</a></li>)}
                    </ul>
                  )}
                </li>
              ))}
            </ul>
          </nav>
          <main className="min-w-0">
            {!query && (
              <>
                <h1 className="text-3xl font-semibold tracking-tight">{MANUAL.title}</h1>
                <Blocks blocks={MANUAL.intro} words={[]} />
              </>
            )}
            {query && (
              <p role="status" className="mb-2 text-sm text-muted-foreground">
                {shown.length === 0 ? `No section contains “${query}”.` : `${shown.length} ${shown.length === 1 ? 'section matches' : 'sections match'} “${query}”.`}
              </p>
            )}
            {shown.map((section) => <section key={section.id} aria-label={section.title}><Blocks blocks={section.blocks} words={words} /></section>)}
          </main>
        </div>
      )}
    </div>
  );
}
