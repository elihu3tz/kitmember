#!/usr/bin/env node
// Single orchestrator for the 8 checks. Runs with Node >= 22.18 (native .mts).
//
// Stack store = a BARE git repo, written with plumbing only:
//   git blob   -> every stack is a blob; an OPEN stack has refs/stacks/open/<id> -> blob
//   git note   -> an UNSOLVED stack (fail/blocked) gets a note on its blob (refs/notes/checks)
//   .gitkeep   -> a SOLVED stack gets stacks/<id>/.gitkeep in the tree, open ref deleted
//   .gitattributes -> rules for the regular stack (tracked, union-merged across branches)
//   .gitignore     -> the error stack (errors/) is never tracked
//   7 x .gitkeep   -> triggers check 8
import { spawn, execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';

// ---- identity: src = root, built from raw strings of the email and the repo ----
const EMAIL = String.raw`elihu3tz@gmail.com`;
const REPO = String.raw`${process.env.GITHUB_REPOSITORY ?? path.basename(process.cwd())}`;
const ROOT = String.raw`${EMAIL}/${REPO}`;

const MAX_PARALLEL = 3;
const MAX_ROUNDS = Number(process.env.MAX_ROUNDS ?? 12);
const OUT = '.checks';
const BARE = process.env.STACK_GIT ?? `${OUT}/stack.git`; // can also be a shared bare remote
const ERR = `${OUT}/errors`;                               // error stack (ignored)

type Status = 'ok' | 'fail' | 'blocked';
interface Check {
  id: string;
  needs: string[];
  needsClosed?: boolean; // run only when every dependency is CLOSED (.gitkeep), not just passed
  run: string | (() => void);
}
interface Stack {
  id: string; counter: number; closed: boolean; last: Status | null;
  entries: Record<string, unknown>[];
}

const sh = (cmd: string) => execFileSync('bash', ['-c', cmd], { encoding: 'utf8' }).trim();

// Check 7: root = owner = author, and src = root.
function identity(): void {
  const rootAuthor = sh('git log --max-parents=0 --format=%ae | tail -1');
  const headAuthor = sh('git log -1 --format=%ae');
  const src = String.raw`${rootAuthor}/${REPO}`;
  if (src !== ROOT) throw new Error(`src != root: ${src} vs ${ROOT}`);
  if (headAuthor !== EMAIL) throw new Error(`author != root: ${headAuthor}`);
  if (path.resolve(sh('git rev-parse --show-toplevel')) !== process.cwd())
    throw new Error('not running from the repo root');
  const { GITHUB_ACTOR: actor, GITHUB_REPOSITORY_OWNER: owner } = process.env;
  if (owner && actor !== owner) throw new Error(`actor != owner: ${actor} vs ${owner}`);
}

// Order = check number; feedback walks it in reverse (8 -> 1).
// NOTE: paths (src/, test/, R/, tests/) are assumptions - adjust to the repo.
const CHECKS: Check[] = [
  { id: '1-cpp20', needs: ['7-identity'],
    run: 'for f in src/*.cpp; do g++ -std=c++20 -Wall -fsyntax-only "$f" || exit 1; done' },
  { id: '2-julia-assert', needs: ['7-identity'],
    run: 'julia --project=. test/runtests.jl' },
  { id: '3-r-compile-runtime', needs: ['7-identity'],
    run: `Rscript -e 'for (f in list.files("R", full.names=TRUE)) compiler::cmpfile(f, tempfile())' && Rscript tests/run.R` },
  { id: '4-verify-pack', needs: ['7-identity'],            // py -> pycache -> py
    run: 'python3 -m compileall -q . && git repack -adq && git verify-pack -v .git/objects/pack/*.idx > /dev/null' },
  { id: '5-fsck', needs: ['4-verify-pack'],                // pycache -> yaml
    run: 'git fsck --full --strict' },
  { id: '6-bundle-verify', needs: ['5-fsck'],              // yaml -> yml
    run: `mkdir -p ${OUT}/tmp && git bundle create ${OUT}/tmp/repo.bundle HEAD && git bundle verify ${OUT}/tmp/repo.bundle` },
  { id: '7-identity', needs: [], run: identity },
  { id: '8-action-event', needsClosed: true,               // fires on 7 x .gitkeep
    needs: ['1-cpp20', '2-julia-assert', '3-r-compile-runtime', '4-verify-pack', '5-fsck', '6-bundle-verify', '7-identity'],
    run: 'case "${GITHUB_EVENT_NAME:-workflow_dispatch}" in push|pull_request|workflow_dispatch) exit 0;; *) exit 1;; esac' },
];

// Local testing: DRY_RUN=1 -> every check passes; DRY_FAIL=5 -> check 5 fails.
if (process.env.DRY_RUN)
  for (const c of CHECKS) c.run = c.id.startsWith(`${process.env.DRY_FAIL}-`) ? 'echo boom >&2; false' : 'true';

// ---- bare stack store (plumbing only) ----
fs.mkdirSync(ERR, { recursive: true });
if (!fs.existsSync(BARE)) execFileSync('git', ['init', '--bare', '-q', BARE]);
const GIT_ENV = { ...process.env, GIT_AUTHOR_NAME: 'checks', GIT_AUTHOR_EMAIL: EMAIL,
                  GIT_COMMITTER_NAME: 'checks', GIT_COMMITTER_EMAIL: EMAIL };
const git = (args: string[], input?: string): string =>
  execFileSync('git', ['--git-dir', BARE, ...args],
    { input: input ?? '', encoding: 'utf8', env: GIT_ENV, stdio: ['pipe', 'pipe', 'ignore'] }).trim();
const blob = (content: string) => git(['hash-object', '-w', '--stdin'], content);
const mktree = (lines: string[]) => git(['mktree'], lines.join('\n') + '\n');
const refExists = (ref: string) => { try { git(['rev-parse', '--verify', '-q', ref]); return true; } catch { return false; } };

const S: Record<string, Stack> = Object.fromEntries(
  CHECKS.map(c => [c.id, { id: c.id, counter: 0, closed: false, last: null, entries: [] }]));
const LOG: string[] = [];
const jsonl = (o: Record<string, unknown>) => LOG.push(JSON.stringify({ ts: new Date().toISOString(), ...o }));
const keeps = () => CHECKS.filter(c => S[c.id].closed).length;

// Write every stack into the bare repo and commit one tree per round on branch `stacks`.
function persist(round: number, extra: string[] = []): void {
  const EMPTY = blob('');
  const dirs: string[] = [];
  for (const c of CHECKS) {
    const st = S[c.id];
    const sha = blob(JSON.stringify(st, null, 2) + '\n');
    const openRef = `refs/stacks/open/${c.id}`;
    const entries = [`100644 blob ${sha}\tstack.json`];
    if (st.closed) {
      entries.push(`100644 blob ${EMPTY}\t.gitkeep`);                 // solved
      if (refExists(openRef)) git(['update-ref', '-d', openRef]);
    } else {
      git(['update-ref', openRef, sha]);                              // open stack = blob
      if (st.last && st.last !== 'ok')                                // unsolved = note
        git(['notes', '--ref=checks', 'add', '-f', '-m', `round ${round}: ${c.id} ${st.last}`, sha]);
    }
    dirs.push(`040000 tree ${mktree(entries)}\t${c.id}`);
  }
  const tree = mktree([
    `100644 blob ${blob('runs.jsonl merge=union\n*.json text eol=lf\n')}\t.gitattributes`,
    `100644 blob ${blob('errors/\ntmp/\n')}\t.gitignore`,
    `100644 blob ${blob(LOG.join('\n') + '\n')}\truns.jsonl`,
    `040000 tree ${mktree(dirs)}\tstacks`,
    ...extra,
  ]);
  const parent = refExists('refs/heads/stacks') ? ['-p', git(['rev-parse', 'refs/heads/stacks'])] : [];
  const commit = git(['commit-tree', tree, ...parent, '-m', `round ${round}: ${keeps()}/8 .gitkeep`]);
  git(['update-ref', 'refs/heads/stacks', commit]);
}

function record(id: string, round: number, status: Status, extra: Record<string, unknown> = {}): number {
  const st = S[id];
  const changed = st.last !== status;
  st.counter += 1;
  st.last = status;
  st.entries.push({ round, ts: new Date().toISOString(), status, ...extra });
  jsonl({ round, phase: 'run', stack: id, status, ...extra });
  console.log(`[round ${round}] ${id} #${st.counter} -> ${status}`);
  return changed ? 1 : 0;
}

function exec(c: Check): Promise<{ code: number; ms: number }> {
  const t0 = Date.now();
  const done = (code: number, err: string) => {
    if (code !== 0) fs.appendFileSync(`${ERR}/${c.id}.log`, `--- ${new Date().toISOString()}\n${err}\n`);
    return { code, ms: Date.now() - t0 };
  };
  if (typeof c.run === 'function') {
    try { c.run(); return Promise.resolve(done(0, '')); }
    catch (e) { console.error(String(e)); return Promise.resolve(done(1, String(e))); }
  }
  return new Promise(resolve => {
    let err = '';
    const p = spawn('bash', ['-c', c.run as string], { stdio: ['ignore', 'inherit', 'pipe'] });
    p.stderr.on('data', d => { err += d; process.stderr.write(d); });
    p.on('error', e => resolve(done(-1, String(e))));
    p.on('close', code => resolve(done(code ?? -1, err)));
  });
}

// Run phase: only open stacks that have not passed, max 3 at once, in dependency order.
async function runPhase(round: number): Promise<number> {
  const todo = CHECKS.filter(c => !S[c.id].closed && S[c.id].last !== 'ok'
    && (!c.needsClosed || c.needs.every(d => S[d].closed)));
  const pending = new Set(todo.map(c => c.id));
  const running = new Map<string, Promise<void>>();
  let changes = 0;
  const depOk = (d: string) => S[d].closed || S[d].last === 'ok';
  while (pending.size || running.size) {
    for (const c of todo) {
      if (!pending.has(c.id) || running.size >= MAX_PARALLEL) continue;
      if (c.needs.some(d => pending.has(d) || running.has(d))) continue;
      pending.delete(c.id);
      if (!c.needs.every(depOk)) { changes += record(c.id, round, 'blocked'); continue; }
      running.set(c.id, exec(c).then(r => {
        running.delete(c.id);
        changes += record(c.id, round, r.code === 0 ? 'ok' : 'fail', r);
      }));
    }
    if (running.size) await Promise.race(running.values());
  }
  return changes;
}

// Feedback: walks ALL stacks in reverse; closes one only if it passed and its deps are closed.
function feedback(round: number): number {
  let changes = 0;
  for (const c of [...CHECKS].reverse()) {
    const st = S[c.id];
    let action = 'none';
    if (!st.closed && st.last === 'ok' && c.needs.every(d => S[d].closed)) {
      st.closed = true; action = 'gitkeep'; changes += 1;
    }
    jsonl({ round, phase: 'feedback', stack: c.id, closed: st.closed, action });
  }
  console.log(`[round ${round}] feedback changes: ${changes}, .gitkeep: ${keeps()}/8`);
  return changes;
}

let round = 0, emptyPass = false;
while (round < MAX_ROUNDS) {
  round += 1;
  const total = (await runPhase(round)) + feedback(round);
  persist(round);
  if (total === 0) { emptyPass = true; break; } // trigger: one full empty pass
}

const open = CHECKS.filter(c => !S[c.id].closed).map(c => `${c.id}(${S[c.id].last ?? 'not triggered'})`);
const success = emptyPass && open.length === 0;
const final = { ts: new Date().toISOString(), phase: 'final', root: ROOT, success, rounds: round, emptyPass, open };
jsonl(final);
persist(round, [`100644 blob ${blob(JSON.stringify(final, null, 2) + '\n')}\tfinal.log`]);
if (process.env.GITHUB_OUTPUT)
  fs.appendFileSync(process.env.GITHUB_OUTPUT, `keeps=${keeps()}\nsuccess=${success}\n`);
console.log(success ? `DONE: all stacks closed after ${round} rounds`
                    : `FAILED after ${round} rounds; open: ${open.join(', ')}`);
process.exit(success ? 0 : 1);
