import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = fileURLToPath(new URL('../docs/.vitepress/dist/', import.meta.url));
const base = '/smoframework/';
const pages = [];
async function walk(directory) {
  for (const item of await fs.readdir(directory, { withFileTypes: true })) {
    const file = path.join(directory, item.name);
    if (item.isDirectory()) await walk(file);
    else if (file.endsWith('.html')) pages.push(file);
  }
}
await walk(root);
const errors = [];
const cache = new Map();
const read = async file => {
  if (!cache.has(file)) cache.set(file, await fs.readFile(file, 'utf8'));
  return cache.get(file);
};
let checked = 0;
for (const file of pages) {
  for (const [, raw] of (await read(file)).matchAll(/(?:href|src)="([^"]+)"/g)) {
    if (/^(?:[a-z][a-z\d+.-]*:|\/\/)/i.test(raw)) continue;
    const [url, fragment] = raw.split('#');
    let relative = url.split('?')[0];
    if (relative.startsWith(base)) relative = relative.slice(base.length);
    else if (relative.startsWith('/')) { errors.push(`Wrong project base: ${raw}`); continue; }
    else relative = relative ? path.join(path.relative(root, path.dirname(file)), relative) : path.relative(root, file);
    let target = path.resolve(root, decodeURIComponent(relative));
    if (!target.startsWith(path.resolve(root) + path.sep) && target !== path.resolve(root)) throw new Error('Link escaped site output');
    try {
      if ((await fs.stat(target)).isDirectory()) target = path.join(target, 'index.html');
      await fs.access(target);
    } catch { errors.push(`${path.relative(root, file)} -> ${raw}`); continue; }
    if (fragment && target.endsWith('.html') && !(await read(target)).includes(`id="${decodeURIComponent(fragment)}"`)) {
      errors.push(`Missing anchor: ${path.relative(root, file)} -> ${raw}`);
    }
    checked++;
  }
}
if (errors.length) {
  console.error(`${errors.length} broken local references:\n${errors.slice(0, 20).join('\n')}`);
  process.exitCode = 1;
} else console.log(`Built-site checks passed: ${pages.length} HTML pages, ${checked} local links/assets/anchors.`);
