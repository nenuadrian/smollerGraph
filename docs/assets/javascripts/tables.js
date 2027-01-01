// Tables that are wider than a phone scroll with the arrow keys as well.
(() => {
  const reach = () => {
    for (const table of document.querySelectorAll(".md-typeset__scrollwrap")) {
      if (table.scrollWidth > table.clientWidth) table.tabIndex = 0;
      else table.removeAttribute("tabindex");
    }
  };
  // The theme wraps the tables of a page after it has swapped it in.
  document$.subscribe(() => setTimeout(reach));
  window.addEventListener("resize", reach);
})();
