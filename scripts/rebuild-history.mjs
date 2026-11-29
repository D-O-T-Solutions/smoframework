import fs from 'node:fs/promises';
import { execFileSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const baseline = 'ac67a0bcb782e149e130c3b26dcec5165fd233ae';
const git = (...args) => execFileSync('git', args, { cwd: root, encoding: 'utf8', maxBuffer: 20 * 1024 * 1024 }).trim();
const commits = git('log', baseline, '--reverse', '--format=%H%x09%cI%x09%s').split('\n').map(line => {
  const [sha, committedAt, ...subject] = line.split('\t');
  return { sha, committedAt, subject: subject.join('\t') };
});
const tags = ['v0.0.1-rc', 'v0.0.2'].map(name => ({
  name, commit: git('rev-parse', `${name}^{}`),
  committedAt: git('show', '-s', '--format=%cI', `${name}^{}`)
}));
const afterRelease = Number(git('rev-list', '--count', `v0.0.2..${baseline}`));
await fs.writeFile(path.join(root, 'docs/project/history-evidence.json'), JSON.stringify({
  baseline, method: 'Git commit timestamps/subjects and peeled tag targets. Subjects are historical author claims, not fresh test results.',
  commitCount: commits.length, commitsAfterLastPublishedTag: afterRelease, tags, commits
}, null, 2) + '\n');
console.log(`History evidence: ${commits.length} baseline commits; ${afterRelease} after v0.0.2.`);
