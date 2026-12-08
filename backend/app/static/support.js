'use strict';
// Local-only progressive enhancement. No form submission, network, storage or automatic clipboard.
(() => {
  const get = id => document.getElementById('report-' + id);
  const root = get('controls'), area = get('area'), hint = get('hint'), env = get('env'),
    steps = get('steps'), expected = get('expected'), actual = get('actual'),
    review = get('review'), generate = get('generate'), clear = get('clear'),
    result = get('result'), output = get('output');
  if (![root, area, hint, env, steps, expected, actual, review, generate, clear, result, output].every(Boolean)) return;
  const hints = new Map([
    ['simulator', 'Include the command, selected network and synthetic input; do not claim RF delivery.'],
    ['website', 'Include the public page path and browser version, without query parameters or credentials.'],
    ['compile', 'Include the SDK version and first redacted compiler error; do not attach binaries or full environment dumps.'],
    ['hardware', 'Include model and radio variant only; do not boot or flash the current diagnostic or include device serial numbers.']
  ]);
  const fields = [[env, 240], [steps, 1500], [expected, 500], [actual, 500]];
  function ready() {
    return hints.has(area.value) && review.checked && fields.every(([el, max]) => el.value.trim().length > 0 && el.value.length <= max);
  }
  function refresh() {
    hint.textContent = hints.get(area.value) || 'Select a supported report area.';
    generate.disabled = !ready();
  }
  function invalidate() {
    output.value = '';
    review.checked = false;
    result.textContent = 'Review your updated fields before generating a new preview.';
    refresh();
  }
  for (const [el] of fields) el.addEventListener('input', invalidate);
  area.addEventListener('change', invalidate);
  review.addEventListener('change', () => { output.value = ''; result.textContent = ''; refresh(); });
  generate.addEventListener('click', () => {
    if (!ready()) { invalidate(); return; }
    const body = ['Project version: ' + root.dataset.version, 'Area: ' + area.value,
      'Environment:\n' + env.value.trim(), 'Steps to reproduce:\n' + steps.value.trim(),
      'Expected result:\n' + expected.value.trim(), 'Actual result:\n' + actual.value.trim()];
    output.value = body.join('\n\n');
    result.textContent = 'Preview generated locally. Review again before copying to a public issue.';
  });
  clear.addEventListener('click', () => {
    area.value = 'simulator';
    for (const [el] of fields) el.value = '';
    invalidate(); result.textContent = 'All report fields cleared.';
  });
  // Reset state even if the browser restored values from an earlier navigation.
  for (const [el] of fields) el.value = '';
  area.value = 'simulator'; review.checked = false; output.value = ''; refresh(); root.hidden = false;
})();
