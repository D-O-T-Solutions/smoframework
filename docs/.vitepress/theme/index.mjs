import DefaultTheme from 'vitepress/theme';
import { h } from 'vue';
import MeshHero from './MeshHero.vue';
import DocumentationLibrary from './DocumentationLibrary.vue';
import './style.css';

export default {
  extends: DefaultTheme,
  Layout: () => h(DefaultTheme.Layout, null, {
    'home-hero-image': () => h(MeshHero)
  }),
  enhanceApp({ app }) { app.component('DocumentationLibrary', DocumentationLibrary); }
};
