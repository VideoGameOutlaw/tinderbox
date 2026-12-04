// Build web/dist: copy the static page and record every example script.
// Each example runs under the real shell (build/tinderbox) in a fresh
// temporary folder with LC_ALL=C and a minimal PATH. The page replays the
// captured stdout, stderr, exit status and --trace-json event stream.
import { cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { execFileSync, spawnSync } from 'node:child_process';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import os from 'node:os';

const web = join(dirname(fileURLToPath(import.meta.url)), '..');
const root = join(web, '..');
const shell = join(root, 'build', 'tinderbox');
const dist = join(web, 'dist');

if (!existsSync(shell)) {
  console.log('build/tinderbox is missing, running make');
  execFileSync('make', ['-C', root], { stdio: 'inherit' });
}

const titles = {
  '1-ifs-splitting.sh': 'IFS splitting',
  '2-at-vs-star.sh': '"$@" vs "$*"',
  '3-pipeline-redirs.sh': 'Pipeline and 2>&1',
  '4-here-document.sh': 'Here-documents',
  '5-substitution-arith.sh': 'Nested $( ) and $(( ))',
  '6-case-for-function.sh': 'case, for, function',
  '7-glob-bracket.sh': 'Bracket globs',
  '8-subshell-background.sh': 'Subshell and job',
};

// Process ids differ on every run, so they are relabelled "shell",
// "child 1", ... in order of first appearance. The raw ids are kept in
// `pids` because they also appear inside argv (for example `wait $!`).
function relabel(events) {
  const labels = new Map();
  const label = (pid) => {
    if (!labels.has(pid)) labels.set(pid, labels.size === 0 ? 'shell' : `child ${labels.size}`);
    return labels.get(pid);
  };
  const out = events.map((e) => {
    const r = { ...e, pid: label(e.pid) };
    if (e.ev === 'fork') r.parent = label(e.parent);
    if (e.ev === 'wait' && typeof e.child === 'number') r.child = label(e.child);
    return r;
  });
  const pids = {};
  for (const [raw, name] of labels) pids[name] = raw;
  return { events: out, pids };
}

function record(file) {
  const source = readFileSync(join(web, 'examples', file), 'utf8');
  const box = mkdtempSync(join(os.tmpdir(), 'tinderbox-example-'));
  const work = join(box, 'work');
  mkdirSync(work);
  writeFileSync(join(box, file), source);
  try {
    const run = spawnSync(shell, ['--trace-json', join(box, 'trace.jsonl'), join(box, file)], {
      cwd: work,
      env: { PATH: '/usr/bin:/bin', LC_ALL: 'C', HOME: work },
      encoding: 'utf8',
      timeout: 20000,
    });
    if (run.error) throw run.error;
    const lines = readFileSync(join(box, 'trace.jsonl'), 'utf8').split('\n').filter(Boolean);
    // Child processes append their own lines, so sort by timestamp
    // (stable, keeping file order for equal times).
    const raw = lines.map((l) => JSON.parse(l)).sort((a, b) => a.t - b.t);
    const { events, pids } = relabel(raw);
    const blurb = (source.match(/^#\s*(.*)$/m) || [, ''])[1];
    return {
      id: file.replace(/\.sh$/, ''),
      file,
      title: titles[file] || file,
      blurb,
      source,
      stdout: run.stdout,
      stderr: run.stderr,
      status: run.status,
      pids,
      events,
    };
  } finally {
    rmSync(box, { recursive: true, force: true });
  }
}

rmSync(dist, { recursive: true, force: true });
mkdirSync(dist, { recursive: true });
cpSync(join(web, 'src'), dist, { recursive: true });

const files = readdirSync(join(web, 'examples')).filter((f) => f.endsWith('.sh')).sort();
const examples = files.map(record);
const data = {
  recordedOn: `${os.type()} ${os.release()} ${os.arch()}`,
  command: 'tinderbox --trace-json trace.jsonl script.sh',
  examples,
};
writeFileSync(join(dist, 'trace-data.json'), JSON.stringify(data));
for (const ex of examples) {
  console.log(`${ex.file}: exit ${ex.status}, ${ex.events.length} trace events, ${Object.keys(ex.pids).length} processes`);
}
console.log(`wrote ${dist}`);
