'use strict';
// Each lesson owns its transient cursor. Without JS, every step remains visible.
(() => {
  for (const lesson of document.querySelectorAll('.lesson')) {
    const stages = Array.from(lesson.querySelectorAll('[data-stage]'));
    const controls = lesson.querySelector('.lesson-controls');
    const prev = lesson.querySelector('[data-prev]');
    const next = lesson.querySelector('[data-next]');
    const reset = lesson.querySelector('[data-reset]');
    const progress = lesson.querySelector('[data-progress]');
    if (!stages.length || !controls || !prev || !next || !reset || !progress) continue;
    let index = 0;
    function show(value) {
      index = Math.max(0, Math.min(stages.length - 1, value));
      stages.forEach((stage, i) => { stage.hidden = i !== index; });
      prev.disabled = index === 0;
      next.disabled = index === stages.length - 1;
      progress.textContent = `Step ${index + 1} of ${stages.length}`;
    }
    prev.addEventListener('click', () => show(index - 1));
    next.addEventListener('click', () => show(index + 1));
    reset.addEventListener('click', () => {
      show(0);
      for (const detail of lesson.querySelectorAll('.lesson-quiz details')) detail.open = false;
    });
    show(0);
    controls.hidden = false;
  }
})();
