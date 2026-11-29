import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const errors = [];
const sha = text => crypto.createHash('sha256').update(text.replaceAll('\r\n', '\n')).digest('hex');
const read = p => fs.readFile(path.join(root, p), 'utf8');
const exists = async p => { try { await fs.access(p); return true; } catch { return false; } };
const tracked = execFileSync('git', ['ls-files', '-z'], { cwd: root, encoding: 'utf8', maxBuffer: 20 * 1024 * 1024 }).split('\0').filter(Boolean);
for (const p of tracked) {
  if (/^(build[^/]*|out|_deps)\//.test(p) || /(^|\/)node_modules\//.test(p) || /^docs\/\.vitepress\/(dist|cache)\//.test(p) || /^docs\/library\/files\//.test(p)) {
    errors.push(`Generated artifact tracked: ${p}`);
  }
}

// These directories contain the freshly authored platform helpers and their
// tests. Inventory the filesystem so new, not-yet-tracked C++ files are covered.
// This is deliberately not a license classification of older or external code.
const cppExtensions = new Set(['.cpp', '.cc', '.cxx', '.c++', '.hpp', '.hh', '.hxx', '.h++', '.h', '.ipp', '.tpp', '.inl', '.ixx', '.cppm']);
const helperSources = async dir => {
  const result = [];
  for (const entry of await fs.readdir(path.join(root, dir), { withFileTypes: true })) {
    const p = `${dir}/${entry.name}`;
    if (entry.isDirectory()) result.push(...await helperSources(p));
    else if (cppExtensions.has(path.extname(entry.name).toLowerCase())) result.push(p);
  }
  return result;
};
const helperFiles = ['tooling/clipboard.hpp'];
for (const dir of ['tooling/platform', 'tests/unit/tooling']) {
  const sources = await helperSources(dir);
  if (!sources.length) errors.push(`Platform helper source inventory is empty: ${dir}`);
  helperFiles.push(...sources);
}
const helperHeaders = [
  ['Apache-2.0 SPDX license', /^\s*\/\/\s*SPDX-License-Identifier: Apache-2\.0\s*$/m],
  ['Nguyen Duc Canh SPDX copyright', /^\s*\/\/\s*SPDX-FileCopyrightText: \d{4}(?:-\d{4})? Nguyen Duc Canh\s*$/m],
  ['Distributed Offensive Technology Solutions SPDX copyright', /^\s*\/\/\s*SPDX-FileCopyrightText: \d{4}(?:-\d{4})? Distributed Offensive Technology Solutions\s*$/m]
];
for (const p of helperFiles) {
  const lines = (await read(p)).replace(/^\uFEFF/, '').split(/\r?\n/);
  const header = [];
  for (const line of lines) {
    if (line.trim() && !/^\s*\/\//.test(line)) break;
    header.push(line);
  }
  for (const [description, pattern] of helperHeaders) {
    if (!pattern.test(header.join('\n'))) errors.push(`${p}: missing ${description} in leading source header`);
  }
}

const walk = async dir => {
  const result = [];
  for (const entry of await fs.readdir(path.join(root, dir), { withFileTypes: true })) {
    if (['archive', 'node_modules', '.vitepress', '.generated', 'public'].includes(entry.name)) continue;
    if (dir === 'docs/library' && entry.name === 'files') continue;
    const p = `${dir}/${entry.name}`;
    if (entry.isDirectory()) result.push(...await walk(p));
    else if (entry.name.endsWith('.md')) result.push(p);
  }
  return result;
};
const docs = await walk('docs');
const pages = [...docs, 'README.md', 'CONTRIBUTING.md', 'CHANGELOG.md', 'SECURITY.md', 'THIRD_PARTY_NOTICES.md', 'third_party/DEPS.md'];
let links = 0;
for (const p of pages) {
  const text = (await read(p)).replace(/^```[^\n]*\n[\s\S]*?^```\s*$/gm, '');
  for (const match of text.matchAll(/!?\[[^\]]*\]\(([^\s)]+)(?:\s+"[^"]*")?\)/g)) {
    const url = match[1].replace(/^<|>$/g, '');
    if (/^(?:[a-z]+:|#|\/)/i.test(url)) continue;
    const target = decodeURIComponent(url.split(/[?#]/)[0]);
    if (!target) continue;
    const resolved = path.resolve(path.dirname(path.join(root, p)), target);
    if (!await exists(resolved)) errors.push(`${p}: missing link target ${target}`);
    links++;
  }
}

const archive = JSON.parse(await read('docs/archive/migrations.json'));
for (const item of archive.files) {
  const actual = item.sha256Raw
    ? crypto.createHash('sha256').update(await fs.readFile(path.join(root, item.newPath))).digest('hex')
    : sha(await read(item.newPath));
  if (actual !== (item.sha256Raw ?? item.sha256NormalizedLF)) errors.push(`Archived content changed: ${item.newPath}`);
}
const register = JSON.parse(await read('third_party/dependencies.json'));
for (const dependency of register.dependencies) {
  for (const item of dependency.files ?? []) {
    if (sha(await read(item.path)) !== item.sha256NormalizedLF) errors.push(`Vendored source drift: ${item.path}`);
  }
  if (dependency.licenseCopy) {
    const copy = dependency.licenseCopy;
    if (sha(await read(copy.path)) !== copy.sha256NormalizedLF) errors.push(`License copy drift: ${copy.path}`);
  }
  for (const declaration of dependency.declarations ?? []) {
    const source = await read(declaration.path);
    if (!source.includes(declaration.ref)) errors.push(`Dependency ref missing: ${dependency.name} ${declaration.ref} in ${declaration.path}`);
  }
}
const rfcs = JSON.parse(await read('docs/design/rfc-register.json'));
const rfcFiles = (await fs.readdir(path.join(root, 'RFC'))).filter(f => /^\d{4}-.+\.md$/.test(f));
if (rfcFiles.length !== rfcs.entries.length || rfcFiles.some(f => !rfcs.entries.some(e => e.filename === f))) errors.push('RFC register is stale; run node scripts/update-rfc-register.mjs');
const ids = new Map();
for (const filename of rfcFiles) {
  const id = filename.slice(0, 4);
  ids.set(id, (ids.get(id) ?? 0) + 1);
}
for (const [id, count] of ids) {
  if (count > 1 && !(id === '0032' && count === 2)) errors.push(`Duplicate RFC ID: ${id}`);
}

const apiPaths = [
  'cmd/smo/main.cpp', 'cmd/smo-node/main.cpp', 'core/runtime/runtime_kernel.hpp',
  'core/runtime/contract_interface.hpp', 'core/runtime/runtime_context.hpp',
  'core/runtime/runtime_bridge.hpp', 'sdk/client/client.h', 'sdk/plugin/plugin.h',
  'compiler/wasm/wasm_emitter.cpp'
];
for (const p of apiPaths) if (!await exists(path.join(root, p))) errors.push(`Documented source path missing: ${p}`);
if (errors.length) {
  console.error(errors.join('\n'));
  process.exitCode = 1;
} else {
  console.log(`Repository checks passed: ${pages.length} current pages, ${links} local links, ${archive.files.length} preserved archive files, ${register.dependencies.length} dependencies, ${rfcFiles.length} RFCs, ${helperFiles.length} platform helper source headers.`);
}
