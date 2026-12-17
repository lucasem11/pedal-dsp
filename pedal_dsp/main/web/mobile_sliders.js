/* Touch: arraste horizontal altera; gesto vertical pertence a rolagem da pagina.
 * Mouse, teclado e leitores de tela continuam usando o controle nativo. */
(function(root) {
  'use strict';
  function attach(range, changed) {
    let gesture = null, suppressUntil = 0, held = range.value;
    range.addEventListener('input', event => {
      if (gesture || Date.now() < suppressUntil) {
        range.value = held;
        event.stopImmediatePropagation();
      }
    });
    range.addEventListener('keydown', () => { suppressUntil = 0; });
    range.addEventListener('pointerdown', event => {
      if (event.pointerType !== 'touch') { suppressUntil = 0; return; }
      if (range.matches(':disabled') || gesture) return;
      event.preventDefault();
      held = range.value;
      gesture = {id: event.pointerId, x: event.clientX, y: event.clientY,
        value: Number(held), axis: '', width: Math.max(1, range.getBoundingClientRect().width-24)};
      range.setPointerCapture(event.pointerId);
    });
    range.addEventListener('pointermove', event => {
      if (!gesture || gesture.id !== event.pointerId) return;
      const dx = event.clientX-gesture.x, dy = event.clientY-gesture.y;
      if (!gesture.axis) {
        if (Math.abs(dy) > 8 && Math.abs(dy) > Math.abs(dx)) gesture.axis = 'vertical';
        else if (Math.abs(dx) > 12 && Math.abs(dx) > 1.35*Math.abs(dy)) gesture.axis = 'horizontal';
      }
      if (gesture.axis !== 'horizontal') return;
      const min = Number(range.min), max = Number(range.max), step = Number(range.step)||1;
      const value = Math.min(max,Math.max(min, min+Math.round((gesture.value+dx/gesture.width*(max-min)-min)/step)*step));
      range.value = String(value);
      if (range.value !== held) { held = range.value; changed(); }
    });
    function end(event) {
      if (!gesture || gesture.id !== event.pointerId) return;
      held = range.value;
      gesture = null;
      suppressUntil = Date.now()+350;
      if (range.hasPointerCapture(event.pointerId)) range.releasePointerCapture(event.pointerId);
    }
    range.addEventListener('pointerup', end);
    range.addEventListener('pointercancel', end);
  }
  root.PedalSliders = {attach};
})(globalThis);
