// Pointing at a box or a group lights the lines that touch it and the boxes at
// their ends, and in a flow, the steps it takes part in. Pointing at a step
// lights that step.
(() => {
  const flow = (svg, el) => {
    svg.classList.toggle('lit', !!el);
    const lane = el?.dataset.id;
    const on = new Set();
    for (const edge of svg.querySelectorAll('.edge')) {
      const lit = lane ? edge.dataset.a === lane || edge.dataset.b === lane :
                         !!el && edge.dataset.step === el.dataset.step;
      edge.classList.toggle('on', lit);
      if (lit) on.add(edge.dataset.step);
    }
    for (const work of svg.querySelectorAll('.work')) {
      if (lane && work.dataset.at === lane)
        on.add(work.parentNode.dataset.step);
    }
    if (el && !lane) on.add(el.dataset.step);
    for (const step of svg.querySelectorAll('.step'))
      step.classList.toggle('on', on.has(step.dataset.step));
    for (const head of svg.querySelectorAll('.node'))
      head.classList.toggle('near', !!el && (head === el || !lane));
  };
  const light = (svg, el) => {
    if (svg.classList.contains('flow')) return flow(svg, el);
    svg.classList.toggle('lit', !!el);
    const ids = el ? [el.dataset.id, el.dataset.group].filter(Boolean) : [];
    const layer = svg.querySelector('.edges');
    const near = new Set();
    for (const edge of svg.querySelectorAll('.edge')) {
      const on = ids.includes(edge.dataset.a) || ids.includes(edge.dataset.b);
      edge.classList.toggle('on', on);
      if (on) {
        layer.appendChild(edge);
        near.add(edge.dataset.a).add(edge.dataset.b);
      }
    }
    // A group's boxes light, but not the ones beside the one pointed at.
    const own = el?.dataset.group;
    for (const thing of svg.querySelectorAll('[data-id]')) {
      const group = thing.dataset.group;
      const lit = thing === el || near.has(thing.dataset.id) ||
          ids.includes(thing.dataset.id) ||
          (!!group && group !== own && near.has(group));
      thing.classList.toggle('near', !!el && lit);
    }
  };
  const find = (target) => {
    const svg =
        target instanceof Element ? target.closest('.docs-diagram svg') : null;
    return [svg, svg ? target.closest('[data-id], .step') : null];
  };
  const point = (event) => {
    const [svg, el] = find(event.target);
    if (svg) light(svg, el);
  };
  const leave = (event) => {
    const [svg] = find(event.target);
    if (svg &&
        !(event.relatedTarget instanceof Element &&
          svg.contains(event.relatedTarget)))
      light(svg, null);
  };
  document.addEventListener('pointerover', point);
  document.addEventListener('focusin', point);
  document.addEventListener('pointerout', leave);
  document.addEventListener('focusout', leave);
})();
