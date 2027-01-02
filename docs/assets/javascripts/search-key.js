// Cmd K, or Ctrl K off a Mac, opens the search, beside the / and S of the
// theme.
(() => {
  const mac = /Mac|iPhone|iPad/.test(navigator.platform);
  const form = document.querySelector('.md-search__form');
  if (form) {
    const key = document.createElement('span');
    key.className = 'docs-search-key';
    key.setAttribute('aria-hidden', 'true');
    key.textContent = mac ? '⌘ K' : 'Ctrl K';
    form.append(key);
  }
  document.addEventListener('keydown', (event) => {
    if (event.key.toLowerCase() !== 'k' || !(event.metaKey || event.ctrlKey) ||
        event.altKey || event.shiftKey)
      return;
    const input = document.querySelector('[data-md-component=search-query]');
    if (!input) return;
    event.preventDefault();
    input.focus();  // the theme opens the search when the field takes the focus
  });
})();
