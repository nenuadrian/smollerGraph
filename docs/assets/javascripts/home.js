// The home page's moving parts, which start again each time instant navigation
// comes back to the page: the graph behind the hero, the ways to start and the
// deck of screens.
(() => {
  const still = matchMedia('(prefers-reduced-motion: reduce)');

  // A property graph drifting behind the hero, with a query that walks a path
  // through it now and then, the relationships in coral and the nodes it
  // reaches in lime. It stays quiet behind [data-calm], where the text is.
  const field = (canvas, signal) => {
    const CELL = 110;
    const HOP = 0.5;
    const HOPS = 5;
    const FADE = 2.4;
    const EVERY = 1.6;
    const COLORS = {
      slate: {
        node: '200 241 105',
        rel: '255 140 107',
        edge: '42 64 57',
        ring: '58 87 78',
        fill: '#0e1513'
      },
      default: {
        node: '122 176 32',
        rel: '226 96 60',
        edge: '205 217 199',
        ring: '168 187 160',
        fill: '#f6f8f3'
      },
    };
    const host = canvas.parentElement;
    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    let w = 0;
    let h = 0;
    let nodes = [];
    let adjacent = [];
    let edges = [];
    let walks = [];
    let calm = null;
    let visible = true;
    let last = 0;
    let clock = 0;
    let nextWalk = 0;

    // Nodes on a jittered grid with holes, each joined to the two or three
    // nearest ones.
    const layout = () => {
      const dpr = Math.min(devicePixelRatio || 1, 2);
      w = canvas.clientWidth;
      h = canvas.clientHeight;
      canvas.width = Math.round(w * dpr);
      canvas.height = Math.round(h * dpr);
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      nodes = [];
      for (let j = -1; j * CELL < h + CELL; j++) {
        for (let i = -1; i * CELL < w + CELL; i++) {
          if (Math.random() < 0.2) continue;
          nodes.push({
            x: (i + 0.5 + (Math.random() - 0.5) * 0.85) * CELL,
            y: (j + 0.5 + (Math.random() - 0.5) * 0.85) * CELL,
            ax: (0.05 + Math.random() * 0.1) * CELL,
            ay: (0.05 + Math.random() * 0.1) * CELL,
            fx: 0.06 + Math.random() * 0.08,
            fy: 0.05 + Math.random() * 0.08,
            ph: Math.random() * Math.PI * 2,
            r: 4 + (Math.random() > 0.85 ? 3 : 0) + Math.random() * 1.5,
          });
        }
      }
      adjacent = nodes.map(() => []);
      edges = [];
      const seen = new Set();
      nodes.forEach((a, i) => {
        const near = nodes.map((b, k) => [k, Math.hypot(a.x - b.x, a.y - b.y)])
                         .filter(([k, d]) => k !== i && d < CELL * 1.6)
                         .sort((p, q) => p[1] - q[1])
                         .slice(0, Math.random() < 0.4 ? 3 : 2);
        for (const [k] of near) {
          const id = i < k ? `${i}:${k}` : `${k}:${i}`;
          if (seen.has(id)) continue;
          seen.add(id);
          edges.push([i, k]);
          adjacent[i].push(k);
          adjacent[k].push(i);
        }
      });
      walks = [];
      const box = host.querySelector('[data-calm]')?.getBoundingClientRect();
      const origin = canvas.getBoundingClientRect();
      calm = box ?
          new DOMRect(
              box.x - origin.x, box.y - origin.y, box.width, box.height) :
          null;
    };

    const at = (n) => ({
      x: n.x + n.ax * Math.sin(clock * n.fx + n.ph),
      y: n.y + n.ay * Math.cos(clock * n.fy + n.ph * 1.3),
    });
    const quiet = (x, y) => !!calm && x > calm.x - 60 && x < calm.right + 60 &&
        y > calm.y - 40 && y < calm.bottom + 40;

    // A walk starts at a node clear of the text and takes up to five hops, to a
    // node it hasn't been to each time.
    const spawn = () => {
      const starts =
          nodes.map((n, i) => [at(n), i])
              .filter(
                  ([p, i]) => p.x > 0 && p.x < w && p.y > 0 && p.y < h &&
                      !quiet(p.x, p.y) && adjacent[i].length);
      if (!starts.length) return;
      let current = starts[Math.floor(Math.random() * starts.length)][1];
      const path = [current];
      for (let k = 0; k < HOPS; k++) {
        const next = adjacent[current].filter((n) => !path.includes(n));
        if (!next.length) break;
        current = next[Math.floor(Math.random() * next.length)];
        path.push(current);
      }
      walks.push({path, born: clock});
    };

    const draw = () => {
      const color = COLORS[document.body.dataset.mdColorScheme] ?? COLORS.slate;
      ctx.clearRect(0, 0, w, h);
      const pos = nodes.map(at);
      ctx.lineWidth = 1.2;
      ctx.strokeStyle = `rgb(${color.edge})`;
      ctx.beginPath();
      for (const [a, b] of edges) {
        ctx.moveTo(pos[a].x, pos[a].y);
        ctx.lineTo(pos[b].x, pos[b].y);
      }
      ctx.stroke();
      // Each hop of a walk draws out in turn, then the whole path fades.
      const lit = new Map();
      ctx.lineWidth = 2.6;
      ctx.lineCap = 'round';
      for (const walk of walks) {
        const age = clock - walk.born;
        const fade =
            Math.max(0, 1 - Math.max(0, age - HOPS * HOP) / FADE) ** 1.5;
        lit.set(walk.path[0], Math.max(lit.get(walk.path[0]) ?? 0, fade));
        for (let k = 1; k < walk.path.length; k++) {
          const done = Math.min(1, Math.max(0, (age - (k - 1) * HOP) / HOP));
          if (done <= 0) break;
          const [a, b] = [pos[walk.path[k - 1]], pos[walk.path[k]]];
          ctx.strokeStyle = `rgb(${color.rel} / ${fade})`;
          ctx.beginPath();
          ctx.moveTo(a.x, a.y);
          ctx.lineTo(a.x + (b.x - a.x) * done, a.y + (b.y - a.y) * done);
          ctx.stroke();
          if (done >= 1)
            lit.set(walk.path[k], Math.max(lit.get(walk.path[k]) ?? 0, fade));
        }
      }
      ctx.lineWidth = 1.6;
      nodes.forEach((n, i) => {
        const on = lit.get(i) ?? 0;
        ctx.beginPath();
        ctx.arc(pos[i].x, pos[i].y, n.r * (1 + on * 0.25), 0, Math.PI * 2);
        ctx.fillStyle = color.fill;
        ctx.fill();
        if (on > 0) {
          ctx.fillStyle = `rgb(${color.node} / ${on})`;
          ctx.fill();
        }
        ctx.strokeStyle = on > 0 ? `rgb(${color.node} / ${Math.max(on, 0.4)})` :
                                   `rgb(${color.ring})`;
        ctx.stroke();
      });
      // The top and the bottom fade into the page.
      ctx.globalCompositeOperation = 'destination-in';
      const edge = ctx.createLinearGradient(0, 0, 0, h);
      edge.addColorStop(0, 'rgb(0 0 0 / 0)');
      edge.addColorStop(0.16, 'rgb(0 0 0 / 1)');
      edge.addColorStop(0.84, 'rgb(0 0 0 / 1)');
      edge.addColorStop(1, 'rgb(0 0 0 / 0)');
      ctx.fillStyle = edge;
      ctx.fillRect(0, 0, w, h);
      if (calm) {
        const longest = Math.max(calm.width, calm.height);
        const r = longest * 0.75;
        ctx.globalCompositeOperation = 'destination-out';
        ctx.save();
        ctx.translate(calm.x + calm.width / 2, calm.y + calm.height / 2);
        ctx.scale(calm.width / longest, calm.height / longest);
        const hush = ctx.createRadialGradient(0, 0, 0, 0, 0, r);
        hush.addColorStop(0, 'rgb(0 0 0 / 0.92)');
        hush.addColorStop(0.65, 'rgb(0 0 0 / 0.78)');
        hush.addColorStop(1, 'rgb(0 0 0 / 0)');
        ctx.fillStyle = hush;
        ctx.fillRect(-r, -r, 2 * r, 2 * r);
        ctx.restore();
      }
      ctx.globalCompositeOperation = 'source-over';
    };

    const tick = (now) => {
      if (signal.aborted) return;
      if (!visible || document.hidden) {
        last = 0;
        return;
      }
      if (last) clock += Math.min(now - last, 100) / 1000;
      last = now;
      while (clock >= nextWalk) {
        spawn();
        nextWalk = clock + EVERY * (0.6 + Math.random() * 0.8);
      }
      walks = walks.filter((walk) => clock - walk.born < HOPS * HOP + FADE);
      draw();
      requestAnimationFrame(tick);
    };
    const start = () => {
      if (!still.matches && visible && !document.hidden && !last)
        requestAnimationFrame(tick);
    };
    // For less motion, one frame with a walk on it.
    const frame = () => {
      spawn();
      clock += HOPS * HOP;
      draw();
    };

    layout();
    if (still.matches) frame();
    const seen = new IntersectionObserver(([entry]) => {
      visible = entry.isIntersecting;
      start();
    });
    seen.observe(canvas);
    document.addEventListener('visibilitychange', start, {signal});
    let timer = 0;
    const resized = new ResizeObserver(() => {
      clearTimeout(timer);
      timer = setTimeout(() => {
        if (signal.aborted ||
            (canvas.clientWidth === w && canvas.clientHeight === h))
          return;
        layout();
        if (still.matches) frame();
      }, 150);
    });
    resized.observe(canvas);
    const scheme = new MutationObserver(draw);
    scheme.observe(document.body, {attributeFilter: ['data-md-color-scheme']});
    signal.addEventListener(
        'abort',
        () => [seen, resized, scheme].forEach(
            (observer) => observer.disconnect()));
  };

  // The ways to start, a tab each, and the button that copies a line.
  const ways = (start) => {
    const tabs = [...start.querySelectorAll('[role=tab]')];
    const panels = [...start.querySelectorAll('[role=tabpanel]')];
    const show = (to) => {
      tabs.forEach((tab, i) => {
        tab.setAttribute('aria-selected', String(i === to));
        tab.tabIndex = i === to ? 0 : -1;
        panels[i].toggleAttribute('data-open', i === to);
      });
    };
    tabs.forEach((tab, i) => {
      tab.addEventListener('click', () => show(i));
      tab.addEventListener('keydown', (event) => {
        const end = tabs.length - 1;
        const to = {
          ArrowRight: i === end ? 0 : i + 1,
          ArrowLeft: i === 0 ? end : i - 1,
          Home: 0,
          End: end
        }[event.key];
        if (to === undefined) return;
        event.preventDefault();
        show(to);
        tabs[to].focus();
      });
    });
    for (const button of start.querySelectorAll('[data-copy]')) {
      const code = button.parentElement.querySelector('code');
      button.addEventListener('click', async () => {
        try {
          await navigator.clipboard.writeText(code.textContent.trim());
        } catch {
          getSelection()?.selectAllChildren(
              code);  // Without access to the clipboard, the line is ready for
                      // the keyboard.
          return;
        }
        button.dataset.copied = '';
        button.setAttribute('aria-label', 'Copied');
        setTimeout(() => {
          delete button.dataset.copied;
          button.setAttribute('aria-label', 'Copy');
        }, 1500);
      });
    }
  };

  // The screens, as a deck fanned on a shallow arc and round in a ring. It
  // opens from one stack the first time it comes into view, moves on after a
  // few seconds, and holds still under the pointer, a finger or the keyboard.
  const screens = (deck, signal) => {
    const cards = [...deck.querySelectorAll('.docs-screen')];
    const n = cards.length;
    const dialog = document.querySelector('.docs-viewer');
    const wrap = (d) => d - n * Math.round(d / n);
    let position = 0;  // The screen at the front, unbounded either way.
    let target = 0;
    let raf = 0;
    let last = 0;
    let front = -1;
    let drag = null;
    let velocity = 0;
    let draggedAt = 0;
    let quietUntil = 0;
    const held = {pointer: false, touch: false, keys: false};
    let seen = false;
    const later = () => (quietUntil = performance.now() + 6000);
    const index = () => ((Math.round(position) % n) + n) % n;
    const gap = () => cards[0].offsetWidth * (innerWidth <= 640 ? 0.6 : 0.62);

    const place = () => {
      cards.forEach((card, i) => {
        const k = wrap(i - position);
        const a = Math.abs(k);
        card.style.setProperty('--k', k.toFixed(4));
        card.style.setProperty('--a', a.toFixed(4));
        card.style.setProperty('--c', Math.max(0, 1 - a).toFixed(4));
        card.style.setProperty('--z', String(100 - Math.round(a * 10)));
        card.toggleAttribute('data-far', a > 3.2);
      });
      if (index() === front) return;
      front = index();
      cards.forEach((card, i) => {
        card.toggleAttribute('data-front', i === front);
        card.tabIndex = i === front ? 0 : -1;
      });
    };
    const frame = (now) => {
      const dt = Math.min(64, now - last);
      last = now;
      position += (target - position) * (1 - Math.exp(-dt / 140));
      if (Math.abs(target - position) < 0.0008) {
        position = target;
        raf = 0;
        place();
        return;
      }
      place();
      raf = requestAnimationFrame(frame);
    };
    const go = (to) => {
      target = Math.round(to);
      if (still.matches) {
        position = target;
        place();
      } else if (!raf) {
        last = performance.now();
        raf = requestAnimationFrame(frame);
      }
    };
    const halt = () => {
      cancelAnimationFrame(raf);
      raf = 0;
    };

    // The front screen, bigger, with the arrows going round them all.
    let zoomed = 0;
    const show = (i) => {
      zoomed = (i + n) % n;
      const {caption, episode} = cards[zoomed].dataset;
      const image = dialog.querySelector('img');
      image.src = cards[zoomed].querySelector('img').src;
      image.alt = caption;
      dialog.querySelector('figcaption span').textContent = caption;
      const from = dialog.querySelector('.docs-from');
      from.href = `${dialog.dataset.website}${episode}/`;
      from.textContent = `From episode ${Number(episode.slice(2, 5))}`;
    };
    dialog.querySelector('[data-before]')
        .addEventListener('click', () => show(zoomed - 1));
    dialog.querySelector('[data-after]')
        .addEventListener('click', () => show(zoomed + 1));
    dialog.querySelector('[data-close]')
        .addEventListener('click', () => dialog.close());
    dialog.addEventListener(
        'click', (event) => event.target === dialog && dialog.close());
    dialog.addEventListener('keydown', (event) => {
      if (event.key === 'ArrowLeft') show(zoomed - 1);
      if (event.key === 'ArrowRight') show(zoomed + 1);
    });
    dialog.addEventListener('close', () => {
      go(position + wrap(zoomed - position));
      cards[zoomed].focus({preventScroll: true});
    });

    const timer = setInterval(() => {
      const busy = held.pointer || held.touch || held.keys || drag ||
          dialog.open || deck.hasAttribute('data-stacked');
      if (seen && !still.matches && !busy && performance.now() > quietUntil)
        go(target + 1);
    }, 4200);

    // The deck follows a drag, and settles on the nearest screen, a little
    // further after a flick.
    deck.addEventListener('pointerdown', (event) => {
      if (event.button !== 0) return;
      halt();
      drag = {
        x: event.clientX,
        y: event.clientY,
        from: position,
        t: event.timeStamp,
        moved: false,
        id: event.pointerId
      };
      velocity = 0;
    });
    deck.addEventListener('pointermove', (event) => {
      if (!drag || event.pointerId !== drag.id) return;
      const dx = event.clientX - drag.x;
      const dy = event.clientY - drag.y;
      if (!drag.moved) {
        if (Math.abs(dx) < 6) return;
        if (Math.abs(dy) > Math.abs(dx)) {
          drag = null;
          go(position);
          return;
        }
        drag.moved = true;
        deck.setAttribute('data-dragging', '');
        deck.setPointerCapture(event.pointerId);
      }
      const next = drag.from - dx / gap();
      velocity = 0.8 * velocity +
          (0.2 * (next - position)) / Math.max(1, event.timeStamp - drag.t);
      drag.t = event.timeStamp;
      position = next;
      place();
    });
    const release = (event) => {
      if (!drag || event.pointerId !== drag.id) return;
      if (drag.moved) {
        draggedAt = performance.now();
        go(position + Math.max(-2, Math.min(2, velocity * 220)));
        later();
      } else {
        go(position);
      }
      deck.removeAttribute('data-dragging');
      drag = null;
    };
    deck.addEventListener('pointerup', release);
    deck.addEventListener('pointercancel', release);
    cards.forEach(
        (card, i) => card.addEventListener(
            'click',
            () => {
              if (performance.now() - draggedAt < 300) return;
              if (i === index() && Math.abs(target - position) < 0.5) {
                show(i);
                dialog.showModal();
              } else {
                go(position + wrap(i - position));
                later();
              }
            }),
    );
    deck.addEventListener('keydown', (event) => {
      if (event.key === 'ArrowLeft')
        go(target - 1);
      else if (event.key === 'ArrowRight')
        go(target + 1);
      else
        return;
      event.preventDefault();
      later();
      cards[((target % n) + n) % n].focus({preventScroll: true});
    });
    let wheel = 0;
    deck.addEventListener(
        'wheel',
        (event) => {
          if (Math.abs(event.deltaX) <= Math.abs(event.deltaY)) return;
          event.preventDefault();
          halt();
          position += event.deltaX / gap();
          place();
          later();
          clearTimeout(wheel);
          wheel = setTimeout(() => go(position), 140);
        },
        {passive: false},
    );
    deck.addEventListener(
        'pointerenter',
        (event) => (held.pointer = event.pointerType === 'mouse'));
    deck.addEventListener('pointerleave', () => (held.pointer = false));
    deck.addEventListener(
        'touchstart', () => (held.touch = true), {passive: true});
    deck.addEventListener('touchend', () => {
      held.touch = false;
      later();
    });
    // A click focuses a screen as well, and would hold the deck for good,
    // unlike the keyboard.
    deck.addEventListener(
        'focusin',
        (event) => (held.keys = event.target.matches(':focus-visible')));
    deck.addEventListener('focusout', () => {
      if (held.keys) later();
      held.keys = false;
    });

    let ticking = false;
    const lift = () => {
      ticking = false;
      const box = deck.getBoundingClientRect();
      deck.style.setProperty(
          '--lift',
          Math.max(0, Math.min(1, -box.top / Math.max(1, box.height * 0.7)))
              .toFixed(4));
    };
    const observer = new IntersectionObserver(
        ([entry]) => {
          seen = entry.isIntersecting;
          if (seen) deck.removeAttribute('data-stacked');
        },
        {threshold: 0.25},
    );
    observer.observe(deck);
    if (still.matches) deck.removeAttribute('data-stacked');
    addEventListener(
        'scroll',
        () => {
          if (ticking || still.matches) return;
          ticking = true;
          requestAnimationFrame(lift);
        },
        {passive: true, signal},
    );
    signal.addEventListener('abort', () => {
      clearInterval(timer);
      observer.disconnect();
      halt();
    });
    place();
  };

  let page = new AbortController();
  document$.subscribe(() => {
    page.abort();
    page = new AbortController();
    const canvas = document.querySelector('.docs-field');
    const start = document.querySelector('[data-start]');
    const deck = document.querySelector('[data-deck]');
    if (canvas) field(canvas, page.signal);
    if (start) ways(start);
    if (deck) screens(deck, page.signal);
  });
})();
