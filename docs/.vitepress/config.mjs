import { defineConfig } from 'vitepress';
import { readFileSync } from 'node:fs';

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
      { text: 'Guide', link: '/development/setup' },
      { text: 'API', link: '/api/' },
      { text: 'Project', items: [
        { text: 'Status', link: '/project/status' },
        { text: 'Roadmap', link: '/project/roadmap' },
        { text: 'History & milestones', link: '/project/timeline' },
        { text: 'Versioning', link: '/project/versioning' },
        { text: 'Third-party & licenses', link: '/project/third-party' }
      ] },
      { text: 'Design', link: '/design/process' },
      { text: 'Support', link: '/project/support' }
    ],
    sidebar: [
      { text: 'START HERE', items: [
        { text: 'Project status', link: '/project/status' },
        { text: 'CI findings', link: '/project/ci-status' },
        { text: 'Architecture', link: '/guide/architecture' },
        { text: 'Developer setup', link: '/development/setup' }
      ] },
      { text: 'DEVELOP', items: [
        { text: 'Repository layout', link: '/development/repository-layout' },
        { text: 'Windows + Linux workflow', link: '/development/workflow' },
        { text: 'API & extension points', link: '/api/' },
        { text: 'Maintaining the docs', link: '/development/documentation' }
      ] },
      { text: 'PLAN & REVIEW', items: [
        { text: 'Delivery roadmap', link: '/project/roadmap' },
        { text: 'History & milestones', link: '/project/timeline' },
        { text: 'Versioning & releases', link: '/project/versioning' },
        { text: 'Third-party & licenses', link: '/project/third-party' },
        { text: 'RFC process', link: '/design/process' },
        { text: 'Specification status', link: '/design/specification' },
        { text: 'RFC register', link: '/design/rfcs' },
        { text: 'Repository decision', link: '/decisions/0001-repository-organization' },
        { text: 'Historical archive', link: '/history/' },
        { text: 'Support development', link: '/project/support' }
      ] }
    ],
    socialLinks: [{ icon: 'github', link: 'https://github.com/D-O-T-Solutions/smoframework' }],
    search: { provider: 'local' },
    docFooter: {
      prev: `<span class="smo-pager-label">${pagerIcon('arrow-left')}<span>Previous page</span></span>`,
      next: `<span class="smo-pager-label"><span>Next page</span>${pagerIcon('arrow-right')}</span>`
    },
    editLink: {
      pattern: 'https://github.com/D-O-T-Solutions/smoframework/edit/main/docs/:path',
      text: 'Improve this page on GitHub'
    },
    footer: {
      message: 'SMO source: Apache-2.0. Third-party components retain their own terms.',
      copyright: 'Copyright © 2026 SMO contributors'
    },
    outline: [2, 3]
  }
});
