<script setup>
import { withBase } from 'vitepress';

const paths = [
  'M 90 112 C 168 108 166 202 240 240',
  'M 324 68 C 326 142 266 160 240 240',
  'M 424 170 C 350 164 316 222 240 240',
  'M 378 354 C 318 350 304 266 240 240',
  'M 178 412 C 174 332 224 324 240 240',
  'M 58 304 C 132 318 164 254 240 240'
];
const nodes = [
  { x: 90, y: 112, r: 10, delay: '0s' },
  { x: 324, y: 68, r: 8, delay: '-1s' },
  { x: 424, y: 170, r: 11, delay: '-2s' },
  { x: 378, y: 354, r: 10, delay: '-.5s' },
  { x: 178, y: 412, r: 8, delay: '-1.5s' },
  { x: 58, y: 304, r: 8, delay: '-2.5s' }
];
</script>

<template>
  <div class="mesh-hero" role="img" aria-label="The original Secure Mesh Operation anchor logo at the heart of an animated mesh network">
    <svg viewBox="0 0 480 480" fill="none" aria-hidden="true">
      <defs>
        <linearGradient id="smo-link" x1="52" y1="64" x2="426" y2="414" gradientUnits="userSpaceOnUse">
          <stop stop-color="#6366f1"/><stop offset="1" stop-color="#06b6d4"/>
        </linearGradient>
        <radialGradient id="smo-ambient">
          <stop stop-color="#818cf8" stop-opacity=".14"/>
          <stop offset="1" stop-color="#818cf8" stop-opacity="0"/>
        </radialGradient>
        <filter id="smo-card-shadow" x="-50%" y="-50%" width="200%" height="220%">
          <feDropShadow dx="0" dy="16" stdDeviation="20" flood-color="#4f46e5" flood-opacity=".12"/>
        </filter>
      </defs>
      <circle cx="240" cy="240" r="228" fill="url(#smo-ambient)"/>
      <g class="mesh-orbit" stroke="url(#smo-link)" stroke-width="1">
        <circle cx="240" cy="240" r="154" stroke-opacity=".15"/>
        <circle cx="240" cy="240" r="205" stroke-opacity=".1" stroke-dasharray="2 10"/>
        <circle cx="240" cy="240" r="154" stroke-opacity=".45" stroke-dasharray="58 910"/>
      </g>
      <g stroke="url(#smo-link)" stroke-width="1.5">
        <path v-for="p in paths" :key="p" :d="p" stroke-opacity=".24"/>
      </g>
      <g stroke="url(#smo-link)" stroke-width="2.5" stroke-linecap="round">
        <path v-for="(p, i) in paths" :key="p" class="mesh-signal" :d="p" :style="{ animationDelay: `${i * -.65}s` }"/>
      </g>
      <g v-for="n in nodes" :key="n.x">
        <circle class="mesh-halo" :cx="n.x" :cy="n.y" :r="n.r + 8" fill="url(#smo-link)" :style="{ animationDelay: n.delay }"/>
        <circle class="mesh-node" :cx="n.x" :cy="n.y" :r="n.r + 4" stroke="url(#smo-link)" stroke-opacity=".3"/>
        <circle :cx="n.x" :cy="n.y" :r="n.r - 2" fill="url(#smo-link)"/>
        <circle :cx="n.x - 1.5" :cy="n.y - 1.5" r="2" fill="white" fill-opacity=".8"/>
      </g>
      <g filter="url(#smo-card-shadow)">
        <rect class="mesh-card" x="170" y="170" width="140" height="140" rx="36"/>
        <rect x="176" y="176" width="128" height="128" rx="30" stroke="url(#smo-link)" stroke-opacity=".09"/>
      </g>
      <image :href="withBase('/logo.svg')" x="196" y="190" width="88" height="100"/>
    </svg>
  </div>
</template>

<style scoped>
.mesh-hero { width: min(480px, 100%); aspect-ratio: 1; isolation: isolate; }
svg { display: block; width: 100%; height: auto; overflow: visible; }
.mesh-card { fill: #fff; stroke: #e4e7f5; }
.mesh-node { fill: #fff; }
.mesh-signal { stroke-dasharray: 12 260; animation: mesh-flow 4.2s linear infinite; }
.mesh-halo { opacity: .08; animation: mesh-glow 4s ease-in-out infinite; }
.mesh-orbit { transform-origin: 240px 240px; animation: mesh-orbit 50s linear infinite; }
:global(.dark) .mesh-card { fill: #192135; stroke: #303c59; }
:global(.dark) .mesh-node { fill: #182239; }
@keyframes mesh-flow { from { stroke-dashoffset: 272; } to { stroke-dashoffset: 0; } }
@keyframes mesh-glow { 0%, 100% { opacity: .05; } 50% { opacity: .2; } }
@keyframes mesh-orbit { to { transform: rotate(360deg); } }
@media (prefers-reduced-motion: reduce) {
  .mesh-signal, .mesh-halo, .mesh-orbit { animation: none; }
  .mesh-signal { opacity: .35; }
}
</style>
