import { defineConfig } from 'vitepress';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { buildDocLibrary } from '../../scripts/build-doc-library.mjs';

const library = await buildDocLibrary();

const pagerIcon = name => readFileSync(new URL(`../public/icons/${name}.svg`, import.meta.url), 'utf8')
  .replace('<svg', '<svg class="smo-pager-icon" aria-hidden="true" focusable="false"');

export default defineConfig({
  title: 'SMO',
  titleTemplate: ':title · SMO Framework',
  description: 'Linux CLI tooling and an experimental capability-scoped mesh runtime. Developer guides, APIs and project status.',
  base: '/smoframework/',
  lang: 'en-US',
  cleanUrls: false,
  appearance: true,
  lastUpdated: true,
  srcExclude: ['archive/**', 'node_modules/**', 'README.md'],
  markdown: {
    config(md) {
      md.core.ruler.after('inline', 'repository-document-links', state => {
        const source = library.bySource.get(`docs/${state.env.relativePath}`);
        if (!source) return;
        for (const block of state.tokens) for (const token of block.children ?? []) {
          if (token.type !== 'link_open') continue;
          const href = token.attrGet('href');
          if (href) token.attrSet('href', library.rewriteHref(href, source));
        }
      });
    }
  },
  transformPageData(page) {
    const entry = library.byPage.get(page.relativePath);
    if (!entry || entry.native) return;
    const headers = [];
    for (const heading of entry.headings.filter(h => h.level === 2 || h.level === 3)) {
      const item = { ...heading, children: [] };
      if (item.level === 3 && headers.length) headers.at(-1).children.push(item);
      else headers.push(item);
    }
    page.headers = headers;
  },
  head: [
    // Seed only a first visit. VitePress then preserves the user's explicit toggle.
    ['script', { id: 'smo-default-light' }, `try {
      const key = 'vitepress-theme-appearance';
      if (localStorage.getItem(key) === null) localStorage.setItem(key, 'light');
    } catch {}`],
    ['link', { rel: 'icon', type: 'image/svg+xml', href: '/smoframework/logo.svg' }],
    ['meta', { name: 'theme-color', content: '#101726' }]
  ],
  themeConfig: {
    logo: '/logo.svg',
    siteTitle: 'Secure Mesh Operation',
    nav: [
      { text: 'Library', link: '/library/' },
      { text: 'Guide', link: '/development/setup' },
      { text: 'API', link: '/api/' },
      { text: 'Project', items: [
        { text: 'Status', link: '/project/status' },
        { text: 'Roadmap', link: '/project/roadmap' },
        { text: 'Consistency audit', link: '/project/quality-audit' },
        { text: 'History & milestones', link: '/project/timeline' },
        { text: 'Versioning', link: '/project/versioning' },
        { text: 'Community & reporting', link: '/project/community' },
        { text: 'Third-party & licenses', link: '/project/third-party' }
      ] },
      { text: 'Design', link: '/design/process' },
      { text: 'Support', link: '/project/support' }
    ],
    sidebar: [
      { text: 'DOCUMENT LIBRARY', items: [{ text: `All documents (${library.entries.length})`, link: '/library/' }] },
      { text: 'START HERE', items: [
        { text: 'Project status', link: '/project/status' },
        { text: 'CI findings', link: '/project/ci-status' },
        { text: 'Architecture', link: '/guide/architecture' },
        { text: 'Developer setup', link: '/development/setup' }
      ] },
      { text: 'DEVELOP', items: [
        { text: 'Repository layout', link: '/development/repository-layout' },
        { text: 'Windows + Linux workflow', link: '/development/workflow' },
        { text: 'Platform helpers', link: '/development/platform-helpers' },
        { text: 'Test scopes & evidence', link: '/development/testing' },
        { text: 'Benchmark evidence', link: '/development/benchmarks' },
        { text: 'API & extension points', link: '/api/' },
        { text: 'Maintaining the docs', link: '/development/documentation' }
      ] },
      { text: 'PLAN & REVIEW', items: [
        { text: 'Delivery roadmap', link: '/project/roadmap' },
        { text: 'Consistency audit & gaps', link: '/project/quality-audit' },
        { text: 'History & milestones', link: '/project/timeline' },
        { text: 'Versioning & releases', link: '/project/versioning' },
        { text: 'Third-party & licenses', link: '/project/third-party' },
        { text: 'RFC process', link: '/design/process' },
        { text: 'Specification status', link: '/design/specification' },
        { text: 'RFC register', link: '/design/rfcs' },
        { text: 'Repository decision', link: '/decisions/0001-repository-organization' },
        { text: 'Control, safety & verification', link: '/decisions/0002-consistency-safety-and-verification' },
        { text: 'Historical archive', link: '/history/' },
        { text: 'Community & reporting', link: '/project/community' },
        { text: 'Support development', link: '/project/support' }
      ] },
      ...library.sidebar
    ],
    socialLinks: [{ icon: 'github', link: 'https://github.com/diofteso/smoframework' }],
    search: {
      provider: 'local',
      options: {
        detailedView: true,
        miniSearch: {
          _splitIntoSections(file) {
            const page = path.relative(fileURLToPath(new URL('../', import.meta.url)), file).replaceAll('\\', '/');
            return library.searchSections.get(page);
          }
        },
        translations: { button: { buttonText: 'Search all docs', buttonAriaLabel: 'Search all repository documentation' } }
      }
    },
    docFooter: {
      prev: `<span class="smo-pager-label">${pagerIcon('arrow-left')}<span>Previous page</span></span>`,
      next: `<span class="smo-pager-label"><span>Next page</span>${pagerIcon('arrow-right')}</span>`
    },
    editLink: {
      pattern: 'https://github.com/diofteso/smoframework/edit/main/docs/:path',
      text: 'Improve this page on GitHub'
    },
    footer: {
      message: '<a href="https://github.com/diofteso">DiOfTeSo · Distributed Offensive Technology Solutions</a><br><a href="https://github.com/dotlinux26">dotlinux26</a> · canhnguyen26',
      copyright: 'Copyright © 2026 Nguyễn Đức Cảnh. SMO: Apache-2.0. Third-party components retain their own terms.'
    },
    outline: [2, 3]
  }
});
