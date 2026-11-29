import DefaultTheme from 'vitepress/theme';
import { h } from 'vue';
import MeshHero from './MeshHero.vue';
import DocumentationLibrary from './DocumentationLibrary.vue';
import { useHorizontalScroll } from './useHorizontalScroll.mjs';
import './style.css';

export default {
  extends: DefaultTheme,
  Layout: {
    setup() {
      useHorizontalScroll();
      return () => h(DefaultTheme.Layout, null, {
        'home-hero-image': () => h(MeshHero)
      });
    }
  },
  enhanceApp({ app }) { app.component('DocumentationLibrary', DocumentationLibrary); }
};
