// Typesets the formulas with MathJax, and again on the pages that instant navigation opens. MathJax loads on the first
// page that has a formula.
(() => {
  const LIBRARY = "https://cdn.jsdelivr.net/npm/mathjax@3.2.2/es5/tex-mml-chtml.js";
  window.MathJax = {
    tex: { inlineMath: [["\\(", "\\)"]], displayMath: [["\\[", "\\]"]], processEscapes: true, processEnvironments: true },
    options: { ignoreHtmlClass: ".*", processHtmlClass: "arithmatex" },
    startup: { typeset: false },
  };
  let library = null;
  document$.subscribe(async () => {
    if (!document.querySelector(".arithmatex")) return;
    library ??= new Promise((resolve, reject) => {
      const script = document.createElement("script");
      script.src = LIBRARY;
      script.onload = () => resolve(MathJax.startup.promise);
      script.onerror = reject;
      document.head.append(script);
    });
    await library;
    MathJax.startup.output.clearCache();
    MathJax.typesetClear();
    MathJax.texReset();
    await MathJax.typesetPromise();
  });
})();
