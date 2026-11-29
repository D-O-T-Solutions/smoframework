// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
import { onMounted, onUnmounted, watch, nextTick } from 'vue';
import { useRoute } from 'vitepress';

// Keep wide content inside its own viewport; mouse dragging supplements native
// touch/trackpad/keyboard scrolling. Shift-drag retains normal text selection.
export function useHorizontalScroll() {
  const route = useRoute();
  let cleanup = () => {};
  let refresh = () => {};
  watch(() => route.path, async () => { await nextTick(); refresh(); });
  onMounted(() => {
    const selector = '.VPNavBarMenu, .vp-doc table, .vp-doc pre';
    const elements = new Map();
    let active;
    let suppress;
    let frame;

    const positionMenus = () => {
      document.querySelectorAll('.VPNavBarMenu .VPFlyout').forEach(flyout => {
        const button = flyout.querySelector(':scope > button');
        const menu = flyout.querySelector(':scope > .menu');
        if (!button || !menu) return;
        const rect = button.getBoundingClientRect();
        const width = menu.getBoundingClientRect().width;
        flyout.style.setProperty('--smo-menu-left', `${Math.max(8, Math.min(rect.right - width, innerWidth - width - 8))}px`);
        flyout.style.setProperty('--smo-menu-top', `${Math.max(8, rect.bottom - 8)}px`);
      });
    };
    const resize = new ResizeObserver(() => schedule());
    const update = () => {
      frame = undefined;
      for (const [element, addedTabIndex] of elements) {
        if (!element.isConnected) { resize.unobserve(element); elements.delete(element); continue; }
        const overflow = element.scrollWidth > element.clientWidth + 1;
        element.classList.toggle('smo-can-pan', overflow);
        if (overflow && !element.hasAttribute('tabindex')) {
          element.tabIndex = 0;
          elements.set(element, true);
        } else if (!overflow && addedTabIndex) {
          element.removeAttribute('tabindex');
          elements.set(element, false);
        }
      }
      positionMenus();
    };
    const schedule = () => { if (frame === undefined) frame = requestAnimationFrame(update); };
    refresh = () => {
      document.querySelectorAll(selector).forEach(element => {
        if (elements.has(element)) return;
        elements.set(element, false);
        element.classList.add('smo-horizontal-scroll');
        resize.observe(element);
      });
      schedule();
    };
    const down = event => {
      if (event.pointerType !== 'mouse' || event.button !== 0 || event.shiftKey || event.ctrlKey || event.metaKey || event.altKey) return;
      if (event.target.closest('input, textarea, select, [contenteditable], .VPFlyout .menu')) return;
      const element = event.target.closest('.smo-can-pan');
      if (element) active = { element, id: event.pointerId, x: event.clientX, y: event.clientY, left: element.scrollLeft, dragging: false };
    };
    const move = event => {
      if (!active || event.pointerId !== active.id) return;
      if (!(event.buttons & 1)) { finish(event); return; }
      const dx = event.clientX - active.x;
      if (!active.dragging) {
        if (Math.abs(dx) < 6) return;
        if (Math.abs(event.clientY - active.y) > Math.abs(dx)) { active = undefined; return; }
        active.dragging = true;
        active.element.classList.add('smo-dragging');
        active.element.setPointerCapture(event.pointerId);
        window.getSelection()?.removeAllRanges();
      }
      event.preventDefault();
      active.element.scrollLeft = active.left - dx;
      positionMenus();
    };
    const finish = event => {
      if (!active || (event.pointerId !== undefined && event.pointerId !== active.id)) return;
      const previous = active;
      active = undefined;
      previous.element.classList.remove('smo-dragging');
      if (previous.element.hasPointerCapture(previous.id)) previous.element.releasePointerCapture(previous.id);
      if (previous.dragging) suppress = { element: previous.element, until: performance.now() + 250 };
    };
    const click = event => {
      if (event.detail && suppress && performance.now() < suppress.until && suppress.element.contains(event.target)) {
        event.preventDefault();
        event.stopImmediatePropagation();
      }
      suppress = undefined;
    };
    const drag = event => { if (active) event.preventDefault(); };
    const wheel = event => {
      // Leave pinch/zoom, horizontal trackpads and dropdown scrolling native.
      if (event.ctrlKey || Math.abs(event.deltaX) > Math.abs(event.deltaY) || event.target.closest('.VPFlyout .menu')) return;
      const element = event.target.closest('.smo-can-pan');
      if (!element || !event.deltaY) return;
      const unit = event.deltaMode === 1 ? 20 : event.deltaMode === 2 ? element.clientWidth : 1;
      const next = Math.max(0, Math.min(element.scrollWidth - element.clientWidth, element.scrollLeft + event.deltaY * unit));
      // At either edge, let the page continue scrolling vertically.
      if (Math.abs(next - element.scrollLeft) < 0.5) return;
      event.preventDefault();
      element.scrollLeft = next;
      positionMenus();
    };
    const position = event => { if (event.target.closest('.VPNavBarMenu')) positionMenus(); };
    document.addEventListener('pointerdown', down);
    document.addEventListener('pointermove', move, { passive: false });
    document.addEventListener('pointerup', finish);
    document.addEventListener('pointercancel', finish);
    document.addEventListener('lostpointercapture', finish);
    document.addEventListener('click', click, true);
    document.addEventListener('dragstart', drag);
    document.addEventListener('wheel', wheel, { passive: false });
    document.addEventListener('pointerover', position);
    document.addEventListener('focusin', position);
    document.addEventListener('scroll', positionMenus, true);
    window.addEventListener('resize', schedule);
    window.addEventListener('blur', finish);
    refresh();

    cleanup = () => {
      if (active) finish({});
      if (frame !== undefined) cancelAnimationFrame(frame);
      resize.disconnect();
      for (const [element, addedTabIndex] of elements) {
        element.classList.remove('smo-horizontal-scroll', 'smo-can-pan', 'smo-dragging');
        if (addedTabIndex) element.removeAttribute('tabindex');
      }
      document.removeEventListener('pointerdown', down);
      document.removeEventListener('pointermove', move);
      document.removeEventListener('pointerup', finish);
      document.removeEventListener('pointercancel', finish);
      document.removeEventListener('lostpointercapture', finish);
      document.removeEventListener('click', click, true);
      document.removeEventListener('dragstart', drag);
      document.removeEventListener('wheel', wheel);
      document.removeEventListener('pointerover', position);
      document.removeEventListener('focusin', position);
      document.removeEventListener('scroll', positionMenus, true);
      window.removeEventListener('resize', schedule);
      window.removeEventListener('blur', finish);
      refresh = () => {};
    };
  });
  onUnmounted(() => cleanup());
}
