/**
 * Profile validation: the shared JSON schema (single source of truth, SPEC.md 5.1) plus the
 * rules the schema cannot express (key names, firmware limits). Run before every send, so
 * errors show up in the editor and not as a rejected request.
 */
import Ajv, { type ErrorObject } from 'ajv';

import schema from '../../../schema/profile.schema.json';
import { isValidCombo } from './keys';
import type { Action, Profile, SimpleAction } from './types';

const ajv = new Ajv({ allErrors: true, strict: false });
const validateSchema = ajv.compile(schema);

// Firmware limits (firmware/src/storage/profile.h, namespace limits).
export const LIMITS = {
  maxProfileBytes: 4096,
  maxSteps: 64,
  maxPoolBytes: 512,
  maxSeqLen: 24,
  maxTextLen: 120,
} as const;

export interface Issue {
  path: string;
  message: string;
}

function schemaIssues(errors: ErrorObject[] | null | undefined): Issue[] {
  if (!errors) return [];
  const seen = new Set<string>();
  const out: Issue[] = [];
  for (const e of errors) {
    // oneOf failures produce one error per branch: keep only the specific ones.
    if (e.keyword === 'oneOf' || e.keyword === 'const' || e.keyword === 'enum' && e.schemaPath.includes('oneOf')) continue;
    const path = e.instancePath.replace(/^\//, '').replace(/\//g, '.') || '(profile)';
    const message = e.keyword === 'required'
      ? `manca il campo “${(e.params as { missingProperty: string }).missingProperty}”`
      : e.message ?? 'non valido';
    const key = `${path}:${message}`;
    if (!seen.has(key)) {
      seen.add(key);
      out.push({ path, message });
    }
  }
  if (out.length === 0) out.push({ path: '(profile)', message: 'struttura non valida' });
  return out;
}

function utf8Length(s: string): number {
  return new TextEncoder().encode(s).length;
}

/** Walk every action of a profile with its JSON path. */
function* actions(p: Profile): Generator<[string, Action]> {
  for (let i = 0; i < p.keys.length; i++) {
    const k = p.keys[i];
    for (const slot of ['tap', 'tap2', 'tap3', 'hold', 'fn'] as const) {
      const a = k[slot];
      if (a) yield [`keys[${i}].${slot}`, a];
    }
  }
  for (const slot of ['cw', 'ccw', 'click'] as const) {
    const a = p.encoder?.[slot];
    if (a) yield [`encoder.${slot}`, a];
  }
  for (let i = 0; i < (p.combos?.length ?? 0); i++) yield [`combos[${i}].action`, p.combos![i].action];
}

function checkAction(path: string, a: Action | SimpleAction | { type: 'delay'; ms: number }, issues: Issue[]): void {
  if (a.type === 'keys' && !isValidCombo(a.keys)) {
    issues.push({ path: `${path}.keys`, message: `combinazione non valida: “${a.keys}”` });
  }
  if (a.type === 'text' && a.text.length > LIMITS.maxTextLen) {
    issues.push({ path: `${path}.text`, message: `massimo ${LIMITS.maxTextLen} caratteri` });
  }
}

/** All problems of a profile; empty means it will be accepted by the pad. */
export function validateProfile(p: Profile): Issue[] {
  if (!validateSchema(p)) return schemaIssues(validateSchema.errors);

  const issues: Issue[] = [];
  // The schema cannot say "two different keys" or "each pair once".
  const pairs = new Set<string>();
  (p.combos ?? []).forEach((c, i) => {
    const [a, b] = c.keys;
    if (a === b) issues.push({ path: `combos[${i}].keys`, message: 'servono due tasti diversi' });
    const pair = a < b ? `${a}-${b}` : `${b}-${a}`;
    if (pairs.has(pair)) issues.push({ path: `combos[${i}].keys`, message: 'questa coppia di tasti è già usata' });
    pairs.add(pair);
  });
  let steps = 0;
  let pool = 0;
  for (const [path, a] of actions(p)) {
    checkAction(path, a, issues);
    if (a.type === 'text') pool += utf8Length(a.text);
    if (a.type === 'profile' && a.target !== 'next' && a.target !== 'prev') pool += a.target.length;
    if (a.type === 'seq') {
      steps += a.steps.length;
      a.steps.forEach((s, i) => {
        checkAction(`${path}.steps[${i}]`, s, issues);
        if (s.type === 'text') pool += utf8Length(s.text);
        if (s.type === 'profile' && s.target !== 'next' && s.target !== 'prev') pool += s.target.length;
      });
    }
  }
  if (steps > LIMITS.maxSteps) issues.push({ path: '(profile)', message: `troppi passi di sequenza (${steps}, massimo ${LIMITS.maxSteps})` });
  if (pool > LIMITS.maxPoolBytes) issues.push({ path: '(profile)', message: `troppo testo (${pool} byte, massimo ${LIMITS.maxPoolBytes})` });
  const size = utf8Length(JSON.stringify(p));
  if (size > LIMITS.maxProfileBytes) issues.push({ path: '(profile)', message: `profilo troppo grande (${size} byte, massimo ${LIMITS.maxProfileBytes})` });
  return issues;
}

export function formatIssues(issues: Issue[]): string {
  return issues.map((i) => `${i.path}: ${i.message}`).join('\n');
}
