// A click on an image in the text opens it over the page, until a click or Esc.
(() => {
  const close = () => document.querySelector(".docs-zoom")?.remove();
  document.addEventListener("click", (event) => {
    const img = event.target;
    if (!(img instanceof HTMLImageElement) || !img.closest(".md-typeset") || img.closest("a, button, dialog, .twemoji")) return;
    event.preventDefault();
    const overlay = document.createElement("div");
    overlay.className = "docs-zoom";
    overlay.setAttribute("role", "dialog");
    overlay.setAttribute("aria-label", img.alt || "Image");
    const big = document.createElement("img");
    big.src = img.currentSrc || img.src;
    big.alt = img.alt;
    overlay.append(big);
    overlay.addEventListener("click", close);
    document.body.append(overlay);
  });
  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape") close();
  });
})();
