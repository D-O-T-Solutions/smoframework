import fs from 'node:fs/promises';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const require = createRequire(path.join(root, 'docs/package.json'));
const { parse } = require('yaml');
const failures = [];
let count = 0;
for (const kind of ['ISSUE_TEMPLATE', 'DISCUSSION_TEMPLATE']) {
  const dir = path.join(root, '.github', kind);
  for (const file of await fs.readdir(dir)) {
    if (!/\.ya?ml$/.test(file)) continue;
    const form = parse(await fs.readFile(path.join(dir, file), 'utf8'), { uniqueKeys: true });
    if (file === 'config.yml') {
      if (form.blank_issues_enabled !== false || !Array.isArray(form.contact_links)) failures.push(`${file}: expected form chooser and contact links`);
      continue;
    }
    const name = `${kind}/${file}`;
    if (kind === 'ISSUE_TEMPLATE' && (!form.name || !form.description)) failures.push(`${name}: missing name/description`);
    if (kind === 'DISCUSSION_TEMPLATE' && !['general.yml', 'ideas.yml', 'q-a.yml'].includes(file)) failures.push(`${name}: verify filename against its GitHub category slug`);
    if (!Array.isArray(form.body) || !form.body.some(field => field.type !== 'markdown')) failures.push(`${name}: body needs an input field`);
    const ids = new Set();
    for (const field of form.body ?? []) {
      if (!['markdown', 'input', 'textarea', 'dropdown', 'checkboxes'].includes(field.type)) failures.push(`${name}: unsupported field type ${field.type}`);
      if (field.type === 'markdown') {
        if (!field.attributes?.value) failures.push(`${name}: missing markdown content`);
        continue;
      }
      if (!field.id || ids.has(field.id)) failures.push(`${name}: missing/duplicate field ID ${field.id}`);
      ids.add(field.id);
      if (!field.attributes?.label) failures.push(`${name}: missing field label`);
      if (['dropdown', 'checkboxes'].includes(field.type) && !field.attributes?.options?.length) failures.push(`${name}: empty options`);
    }
    count++;
  }
}
if (failures.length) {
  console.error(failures.join('\n'));
  process.exitCode = 1;
} else console.log(`Community form checks passed: ${count} YAML forms and issue chooser.`);
