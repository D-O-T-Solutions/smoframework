import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const docs = path.join(root, 'docs');
const lock = JSON.parse(await fs.readFile(path.join(docs, 'package-lock.json'), 'utf8'));
const sections = ['SMO documentation toolchain attribution\n\nThis bundle lists installed packages from the pinned documentation lockfile.\nIt includes build-only packages as well as browser dependencies. Optional packages\nfor other operating systems may be absent. It is not an SMO runtime SBOM.\n'];
sections.push('\nLucide 0.468.0 — vendored navigation icons\n' + await fs.readFile(path.join(root, 'third_party/licenses/lucide.txt'), 'utf8'));
let count = 0;
for (const [location, entry] of Object.entries(lock.packages)) {
  if (!location) continue;
  const directory = path.join(docs, location);
  let files;
  try { files = await fs.readdir(directory); } catch (error) {
    if (entry.optional && error.code === 'ENOENT') continue;
    throw error;
  }
  const name = entry.name ?? location.split('node_modules/').at(-1);
  sections.push(`\n${'='.repeat(72)}\n${name}@${entry.version}\nDeclared license: ${entry.license ?? 'See package metadata'}\nRegistry source: ${entry.resolved ?? 'lockfile'}\n`);
  const notices = files.filter(file => /^(license|licence|copying|notice)(?:$|[.\-_])/i.test(file)).sort();
  let found = false;
  for (const file of notices) {
    const p = path.join(directory, file);
    if (!(await fs.stat(p)).isFile()) continue;
    sections.push(`\n--- ${file} ---\n${await fs.readFile(p, 'utf8')}\n`);
    found = true;
  }
  if (!found) {
    // Some upstream packages distribute the grant in their README instead.
    const readme = files.find(file => /^readme(?:\.|$)/i.test(file));
    if (readme) sections.push(`\n--- ${readme} (license context) ---\n${await fs.readFile(path.join(directory, readme), 'utf8')}\n`);
    else sections.push('\nNo standalone license file found in this package; see its upstream metadata.\n');
  }
  count++;
}
await fs.writeFile(path.join(docs, '.vitepress/dist/THIRD_PARTY_NOTICES.txt'), sections.join('\n'));
console.log(`Documentation attribution bundle: ${count} installed packages.`);
