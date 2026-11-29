<script setup>
import { withBase } from 'vitepress';
import { onMounted, onBeforeUnmount, ref, watch } from 'vue';

const concepts = ['layers', 'circuit', 'mosaic'];
const heroConcept = ref(concepts[0]);
const isPlaying = ref(true);
const rotationInterval = 8000;

const hovering = ref(false);
let timer;
let ready = false;
let reducedMotion;
const respectMotion = () => { if (reducedMotion.matches) isPlaying.value = false; };
function scheduleRotation() {
  clearTimeout(timer);
  if (!ready || !isPlaying.value || hovering.value) return;
  timer = setTimeout(() => {
    if (document.hidden) { scheduleRotation(); return; }
    const next = (concepts.indexOf(heroConcept.value) + 1) % concepts.length;
    heroConcept.value = concepts[next];
  }, rotationInterval);
}
watch([heroConcept, isPlaying, hovering], scheduleRotation);
onMounted(() => {
  ready = true;
  reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');
  respectMotion();
  reducedMotion.addEventListener('change', respectMotion);
  scheduleRotation();
});
onBeforeUnmount(() => {
  ready = false;
  clearTimeout(timer);
  reducedMotion?.removeEventListener('change', respectMotion);
});

const plate = 'M 62 202 L 228 113 Q 240 107 252 113 L 418 202 Q 430 209 418 216 L 252 305 Q 240 311 228 305 L 62 216 Q 50 209 62 202 Z';
const tracks = [
  'M 109 209 L 159 236 L 197 216',
  'M 371 209 L 321 236 L 283 216',
  'M 185 143 L 145 165 L 182 185',
  'M 295 143 L 335 165 L 298 185'
];
const routes = [
  'M 122 159 V 211 H 178',
  'M 358 177 V 211 H 302',
  'M 122 327 V 275 H 178',
  'M 358 327 V 275 H 302'
];
const tiles = Array.from({ length: 9 }, (_, index) => {
  const row = Math.floor(index / 3);
  const column = index % 3;
  return { x: 240 + (column - row) * 64, y: 193 + (column + row) * 35, accent: index === 4 || index === 6, delay: `${index * -.6}s` };
});
const diamond = (x, y) => `M ${x} ${y - 29} L ${x + 53} ${y} L ${x} ${y + 29} L ${x - 53} ${y} Z`;
</script>

<template>
  <div class="mesh-hero" :data-concept="heroConcept" @mouseenter="hovering = true" @mouseleave="hovering = false">
    <svg viewBox="0 0 480 480" fill="none" aria-hidden="true">
      <defs>
        <linearGradient id="smo-layer-fill" x1="90" y1="160" x2="330" y2="330" gradientUnits="userSpaceOnUse">
          <stop stop-color="#b3a0fa"/><stop offset="1" stop-color="#7152de"/>
        </linearGradient>
        <linearGradient id="smo-layer-edge" x1="60" y1="210" x2="420" y2="210" gradientUnits="userSpaceOnUse">
          <stop stop-color="#d6c8fc"/><stop offset=".5" stop-color="#a18ae9"/><stop offset="1" stop-color="#d6c8fc"/>
        </linearGradient>
        <filter id="smo-layer-shadow" x="-40%" y="-50%" width="180%" height="220%">
          <feDropShadow dx="0" dy="14" stdDeviation="12" flood-color="#6341c7" flood-opacity=".13"/>
        </filter>
        <filter id="smo-floor-blur" x="-50%" y="-100%" width="200%" height="300%">
          <feGaussianBlur stdDeviation="18"/>
        </filter>
      </defs>

      <Transition name="concept">
      <g v-if="heroConcept === 'layers'" key="layers">
        <path :d="plate" transform="translate(0 109)" fill="#8c72df" opacity=".12" filter="url(#smo-floor-blur)"/>
        <g transform="translate(0 92)">
          <path :d="plate" fill="url(#smo-layer-fill)" fill-opacity=".16" stroke="url(#smo-layer-edge)" stroke-opacity=".5"/>
          <path d="M 77 220 L 229 302 Q 240 308 251 302 L 403 220" stroke="#a18ce9" stroke-width="5" stroke-opacity=".15"/>
          <path d="M 148 209 L 240 258 L 332 209 M 194 184 L 240 209 L 286 184" stroke="#9d86e5" stroke-opacity=".35"/>
        </g>
        <g class="stack-middle">
          <g transform="translate(0 46)">
            <path :d="plate" class="layer-middle" stroke="url(#smo-layer-edge)" stroke-opacity=".65"/>
            <path d="M 77 220 L 229 302 Q 240 308 251 302 L 403 220" stroke="#b19bea" stroke-width="5" stroke-opacity=".2"/>
            <path d="M 109 209 L 240 279 L 371 209 M 150 187 L 240 235 L 330 187" stroke="#aa96e8" stroke-opacity=".3"/>
          </g>
        </g>
        <g class="stack-top">
          <g filter="url(#smo-layer-shadow)">
            <path :d="plate" class="layer-top" stroke="url(#smo-layer-edge)"/>
            <path d="M 77 220 L 229 302 Q 240 308 251 302 L 403 220" stroke="#cabcf5" stroke-width="5" stroke-opacity=".45"/>
          </g>
          <g stroke="#8e76df" stroke-width="1.5" stroke-linecap="round">
            <path v-for="track in tracks" :key="track" :d="track" stroke-opacity=".3"/>
            <path v-for="(track, i) in tracks" :key="`signal-${i}`" class="signal" :d="track" :style="{ animationDelay: `${i * -.8}s` }"/>
          </g>
          <g class="module-face" stroke="#b29cec" stroke-width="1.3">
            <path d="M 83 198 L 108 185 L 133 198 L 108 212 Z M 83 198 V 207 L 108 221 L 133 207 V 198 M 108 212 V 221"/>
            <path d="M 347 198 L 372 185 L 397 198 L 372 212 Z M 347 198 V 207 L 372 221 L 397 207 V 198 M 372 212 V 221"/>
          </g>
          <g fill="#8b72dd">
            <path d="M 99 197 L 108 192 L 117 197 L 108 202 Z"/>
            <path d="M 363 197 L 372 192 L 381 197 L 372 202 Z"/>
          </g>
          <image class="free-logo" :href="withBase('/logo.svg')" x="191" y="98" width="98" height="116"/>
        </g>
      </g>

      <g v-else-if="heroConcept === 'circuit'" key="circuit">
        <g stroke="#ad93e7" stroke-width="1.5" stroke-linecap="round" stroke-linejoin="round">
          <path v-for="route in routes" :key="route" :d="route" stroke-opacity=".45"/>
          <path v-for="(route, i) in routes" :key="`route-${i}`" class="signal" :d="route" stroke="#8360d8" stroke-width="2.5" :style="{ animationDelay: `${i * -.9}s` }"/>
        </g>
        <g class="circuit-module" filter="url(#smo-layer-shadow)">
          <rect class="module-face" x="65" y="91" width="114" height="68" rx="12"/>
          <rect class="module-face" x="301" y="109" width="114" height="68" rx="12"/>
          <rect class="module-face" x="65" y="327" width="114" height="68" rx="12"/>
          <rect class="module-face" x="301" y="327" width="114" height="68" rx="12"/>
        </g>
        <g stroke="#9777da" stroke-linecap="round" stroke-linejoin="round" stroke-width="2">
          <path d="M 83 108 L 89 114 L 83 120 M 95 120 H 104"/>
          <path d="M 320 124 V 139 M 326 126 V 137 M 332 124 V 139"/>
          <path d="M 84 344 H 104 M 84 349 H 104 M 84 354 H 98"/>
          <path d="M 320 343 H 338 V 355 H 320 Z M 326 343 V 355 M 332 343 V 355"/>
        </g>
        <g class="module-label">
          <text x="83" y="144">CLI</text><text x="319" y="162">Runtime</text>
          <text x="83" y="380">Protocol</text><text x="319" y="380">Storage</text>
        </g>
        <image class="free-logo circuit-logo" :href="withBase('/logo.svg')" x="191" y="181" width="98" height="116"/>
        <g fill="#b19ae8">
          <rect x="174" y="207" width="7" height="7" rx="1"/><rect x="299" y="207" width="7" height="7" rx="1"/>
          <rect x="174" y="272" width="7" height="7" rx="1"/><rect x="299" y="272" width="7" height="7" rx="1"/>
        </g>
      </g>

      <g v-else key="mosaic">
        <path d="M 87 331 L 240 247 L 393 331 L 240 415 Z" fill="#9673df" opacity=".12" filter="url(#smo-floor-blur)"/>
        <g v-for="tile in tiles" :key="`${tile.x}-${tile.y}`" class="mosaic-tile" :style="{ animationDelay: tile.delay }">
          <path :d="diamond(tile.x, tile.y + 8)" class="tile-side"/>
          <path :d="diamond(tile.x, tile.y)" :class="tile.accent ? 'tile-accent' : 'module-face'" filter="url(#smo-layer-shadow)"/>
          <path :d="`M ${tile.x - 22} ${tile.y} L ${tile.x} ${tile.y + 12} L ${tile.x + 22} ${tile.y}`" :stroke="tile.accent ? '#ded3ff' : '#cbb9ed'" stroke-width="1.5"/>
        </g>
        <path d="M 240 164 V 187" stroke="#a68ada" stroke-dasharray="3 6" stroke-linecap="round"/>
        <image class="free-logo mosaic-logo" :href="withBase('/logo.svg')" x="198" y="65" width="84" height="100"/>
        <g stroke="#b8a0e5" stroke-linecap="round" stroke-opacity=".6">
          <path d="M 107 168 H 119 M 113 162 V 174"/>
          <path d="M 362 160 H 372 M 367 155 V 165"/>
        </g>
      </g>
      </Transition>
    </svg>
    <span class="sr-only">The original Secure Mesh Operation logo, unframed, above interconnected system modules.</span>
    <button class="concept-playback" type="button" :aria-pressed="!isPlaying" @click="isPlaying = !isPlaying">
      <svg viewBox="0 0 16 16" aria-hidden="true">
        <path v-if="isPlaying" d="M 5 3 V 13 M 11 3 V 13" fill="none" stroke="currentColor" stroke-width="2"/>
        <path v-else d="M 5 3 L 13 8 L 5 13 Z" fill="currentColor"/>
      </svg>
      {{ isPlaying ? 'Pause illustrations' : 'Play illustrations' }}
    </button>
  </div>
</template>

<style scoped>
.mesh-hero { position: relative; width: min(480px, 100%); aspect-ratio: 1; isolation: isolate; }
svg { display: block; width: 100%; height: auto; overflow: visible; }
.layer-middle { fill: #f3effd; fill-opacity: .94; }
.layer-top, .module-face { fill: #fff; }
.module-face { stroke: #ded1f3; }
.tile-side { fill: #e9dff9; stroke: #dfd0f1; }
.tile-accent { fill: #9070da; stroke: #8a68d3; }
.module-label { fill: #77628f; font: 500 14px 'Segoe UI', system-ui, sans-serif; }
.stack-top, .circuit-logo, .mosaic-logo { animation: float 7s ease-in-out infinite; }
.stack-middle { animation: float 7s -2s ease-in-out infinite; }
.mosaic-tile { animation: float 7s ease-in-out infinite; }
.signal { stroke-dasharray: 9 180; animation: signal-flow 3.6s linear infinite; }
.free-logo { filter: drop-shadow(0 9px 14px #7453bd24); }
.concept-enter-active, .concept-leave-active { transition: opacity .8s ease; }
.concept-enter-from, .concept-leave-to { opacity: 0; }
.concept-playback { position: absolute; left: 50%; bottom: 0; transform: translateX(-50%); display: inline-flex; align-items: center; gap: 8px; padding: 6px 10px; color: var(--vp-c-text-2); font: inherit; font-size: .875rem; white-space: nowrap; cursor: pointer; border-radius: 6px; }
.concept-playback:hover { color: var(--vp-c-brand-1); background: var(--vp-c-brand-soft); }
.concept-playback svg { width: 14px; height: 14px; flex: none; }
.sr-only { position: absolute; width: 1px; height: 1px; overflow: hidden; clip-path: inset(50%); white-space: nowrap; }
:global(.dark) .layer-middle { fill: #27203c; }
:global(.dark) .layer-top, :global(.dark) .module-face { fill: #29223e; }
:global(.dark) .module-face { stroke: #6e5597; }
:global(.dark) .tile-side { fill: #36264f; stroke: #705293; }
:global(.dark) .module-label { fill: #c6b3e8; }
@keyframes float { 0%, 100% { transform: translateY(0); } 50% { transform: translateY(-7px); } }
@keyframes signal-flow { from { stroke-dashoffset: 189; } to { stroke-dashoffset: 0; } }
@media (prefers-reduced-motion: reduce) {
  .stack-top, .stack-middle, .circuit-logo, .mosaic-logo, .mosaic-tile, .signal { animation: none; }
  .signal { opacity: .4; }
  .concept-enter-active, .concept-leave-active { transition: none; }
}
</style>
