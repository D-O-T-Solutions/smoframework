import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const index = await fs.readFile(path.join(root, 'RFC/README.md'), 'utf8');
const files = (await fs.readdir(path.join(root, 'RFC'))).filter(f => /^\d{4}-.+\.md$/.test(f)).sort();
const maximumId = files.at(-1)?.slice(0, 4) ?? '0000';
const entries = [];
for (const filename of files) {
  const id = filename.slice(0, 4);
  const text = await fs.readFile(path.join(root, 'RFC', filename), 'utf8');
  const title = text.match(/^#\s+(.+)$/m)?.[1].trim() ?? filename;
  let rows = index.split(/\r?\n/).filter(line => new RegExp(`^\\| ${id} \\|`).test(line));
  if (id === '0032') rows = rows.filter(row => filename.includes('zero-touch') ? row.includes('Zero-Touch') : row.includes('Context CLI'));
  const reportedStatus = rows[0]?.split('|')[3]?.trim().replaceAll('**', '') ?? 'Not recorded';
  entries.push({ id, filename, title, reportedStatus, implementation: 'Not audited by this register' });
}
await fs.writeFile(path.join(root, 'docs/design/rfc-register.json'), JSON.stringify({
  statusSource: 'RFC/README.md index, including recorded amendments; labels are not implementation evidence',
  legacyDuplicateIds: ['0032'], entries
}, null, 2) + '\n');
let output = '# RFC register\n\nThe original RFC filenames remain stable. Labels summarize the decisions and\nrecorded amendments in `RFC/README.md`; this register does not review decisions\nor verify implementation. All implementation status needs separate source and\nCI evidence. Follow the [current RFC process](./process.md) for new proposals.\n\nTwo historical files share ID **0032**; cite their full filename. Do not renumber\nhistory silently. New RFCs need unique IDs above the current maximum (`' + maximumId + '`).\n\n| RFC file | Title | Reported index status |\n| --- | --- | --- |\n';
for (const entry of entries) {
  const title = entry.title.replaceAll('|', '\\|').replaceAll('<', '&lt;');
  output += `| [${entry.filename}](https://github.com/diofteso/smoframework/blob/main/RFC/${entry.filename}) | ${title} | ${entry.reportedStatus} |\n`;
}
output += '\nRegenerate this register with `node scripts/update-rfc-register.mjs` after adding\nan RFC or changing its index label. Acceptance and implementation remain separate.\n';
await fs.writeFile(path.join(root, 'docs/design/rfcs.md'), output);
console.log(`Updated register: ${entries.length} RFC documents.`);
