'use strict';
// Progressive enhancement: all chapters remain linked without scripts.
(() => {
  const root = document.getElementById('manual-search');
  const query = document.getElementById('manual-query');
  const count = document.getElementById('manual-results');
  const empty = document.getElementById('manual-empty');
  const cards = Array.from(document.querySelectorAll('#manual-chapters .chapter'));
  if (!root || !query || !count || !empty || !cards.length) return;
  function update() {
    const terms = query.value.slice(0, 120).toLowerCase().trim().split(/\s+/).filter(Boolean);
    let visible = 0;
    for (const card of cards) {
      const match = terms.every(term => card.textContent.toLowerCase().includes(term));
      card.hidden = !match;
      if (match) visible++;
    }
    count.textContent = `${visible} of ${cards.length} chapters`;
    empty.hidden = visible !== 0;
  }
  query.addEventListener('input', update);
  update();
  root.hidden = false;
})();
