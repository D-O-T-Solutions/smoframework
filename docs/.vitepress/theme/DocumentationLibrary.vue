<script setup>
import { computed, onMounted, ref } from 'vue';
import { withBase } from 'vitepress';
import manifest from '../../.generated/library-manifest.json';

const query = ref('');
onMounted(() => { query.value = new URLSearchParams(window.location.search).get('q') ?? ''; });
const filtered = computed(() => {
  const term = query.value.trim().toLowerCase();
  return manifest.entries.filter(entry => !term || `${entry.title} ${entry.source} ${entry.group}`.toLowerCase().includes(term));
});
const groups = computed(() => manifest.groups.map(group => ({ ...group, entries: filtered.value.filter(entry => entry.group === group.id) })).filter(group => group.entries.length));
</script>

<template>
  <section class="documentation-library" aria-label="All repository documents">
    <div class="library-toolbar">
      <label for="library-filter">Filter document titles and paths</label>
      <input id="library-filter" v-model="query" type="search" placeholder="RFC number, topic, filename or folder…" autocomplete="off">
      <p class="library-count" aria-live="polite">{{ filtered.length }} of {{ manifest.total }} Markdown documents</p>
    </div>
    <details v-for="group in groups" :key="group.id" class="library-group" :open="Boolean(query) || group.id === 'current'">
      <summary>{{ group.label }} <span>{{ group.entries.length }}</span></summary>
      <ul>
        <li v-for="entry in group.entries" :key="entry.source">
          <a :href="withBase(entry.url)">{{ entry.title }}</a>
          <span class="library-source">{{ entry.source }}</span>
          <span v-if="entry.group === 'archive'" class="library-historical">Historical</span>
        </li>
      </ul>
    </details>
    <p v-if="!filtered.length">No matching title or path. Use the header search to search document contents.</p>
    <p class="library-build-note">This catalogue is generated from repository Markdown on every documentation build. New, edited and removed files are picked up automatically by CI.</p>
  </section>
</template>
