import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { execFileSync } from 'node:child_process';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const manifest = JSON.parse(await fs.readFile(path.join(root, 'docs/.generated/library-manifest.json'), 'utf8'));
const sources = new Set(manifest.entries.map(entry => entry.source));
const expected = [...new Set(execFileSync('git', ['ls-files', '-c', '-o', '--exclude-standard', '-z'], { cwd: root, encoding: 'utf8' }).split('\0'))]
  .filter(file => /\.md$/i.test(file) && !/^(?:docs\/library\/files\/|docs\/\.generated\/|docs\/\.vitepress\/|.*node_modules\/)/.test(file));
for (const file of expected) {
  if (!await fs.stat(path.join(root, file)).catch(() => null)) continue;
  if (!sources.has(file)) throw new Error(`Markdown source is missing from the library: ${file}`);
}
for (const entry of manifest.entries) {
  const file = path.join(root, 'docs', entry.page);
  await fs.access(file);
  if (!entry.native) {
    const html = await fs.readFile(file, 'utf8');
    if (!html.includes('v-pre') || /<script[\s>]/i.test(html)) throw new Error(`Unsafe or invalid imported reader: ${entry.source}`);
  }
}
console.log(`Documentation coverage passed: all ${manifest.total} repository Markdown files have a reader route.`);
