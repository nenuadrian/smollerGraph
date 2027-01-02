// The page: a query in our subset of Cypher, run by sg serve or by the graph
// in the page (api.js), with the answer as a graph on a canvas, as a table and
// as a plan, a history of the queries run, a search for a node by name,
// and an inspector that shows a node's record as it's kept on disk.
import {api} from './api.js';
import {colourOf, GraphView} from './view.js';

// Greets a visitor who opens the browser console.
console.log(
    '%csmollerGraph%c Hello! smollerGraph is open source, and you can ' +
        'contribute at\nhttps://github.com/smollerGraph/smollerGraph',
    'padding: 2px 8px; border-radius: 4px; background: #24331b; ' +
        'color: #c8f169; font-weight: bold',
    '');

const view =
    new GraphView(document.querySelector('#graph canvas'), inspect, expand);

// A number of things, such as 1 row or 307 rows.
function count(number, thing) {
  return `${number} ${thing}${number === 1 ? '' : 's'}`;
}

// A value as Cypher writes it: a number as it is, and a string in quotes,
// double ones when it holds a single one, as Pallas's cat does.
function literal(value) {
  if (typeof value !== 'string') return `${value}`;
  return value.includes('\'') ? `"${value}"` : `'${value}'`;
}

function showTab(name) {
  d3.selectAll('#tabs button').classed('active', function() {
    return this.value === name;
  });
  d3.selectAll('.tab').classed('active', function() {
    return this.id === name;
  });
}
d3.selectAll('#tabs button').on('click', function() {
  showTab(this.value);
});

// Running a query asks for the answer and, at the same time, for the plan, so
// the Plan tab always has the plan of the query that's shown.
const queryForm = d3.select('#query');
const text = queryForm.select('textarea');
const history = [];
// The status line's frame time comes a second after a query's answer, once a
// few frames have been painted.
let frameTimer = null;
async function run(q) {
  d3.select('#rows').text('');
  const explain = q.trim().toUpperCase().startsWith('EXPLAIN');
  const [answer, planned] = await Promise.all(
      [api.query(q), explain ? null : api.query(`EXPLAIN ${q}`)]);
  const status = d3.select('#status').classed('error', Boolean(answer.error));
  if (answer.error) {
    status.text(answer.error);
    return;
  }
  d3.select('#plan pre').text(answer.plan ?? planned.plan ?? '');
  if (explain) {
    showTab('plan');
    status.text('');
    return;
  }
  remember(q);
  showTable(answer);
  view.show(answer.nodes, answer.relationships);
  showLegend();
  if (answer.rows.length && !answer.nodes.length) showTab('table');
  // How much of the answer there is, and what it cost: where the graph is, on
  // the server or in the browser, the time from parsing to the last row, and
  // the pages read from the files, and the time a frame takes to paint.
  const more = answer.count > answer.rows.length ?
      ` (the first ${answer.rows.length})` :
      '';
  const summary = `${count(answer.count, 'row')}${more} · ` +
      `${count(answer.nodes.length, 'node')}, ` +
      `${count(answer.relationships.length, 'relationship')} drawn · ` +
      `${answer.ms.toFixed(2)} ms and ${count(answer.pages, 'page')} ` +
      api.where;
  status.text(summary);
  d3.select('#rows').text(count(answer.count, 'row') + ' found.');
  frameTimer?.stop();
  frameTimer = d3.timeout(() => {
    status.text(`${summary} · ${view.frameMs.toFixed(1)} ms a frame`);
  }, 1000);
}
queryForm.on('submit', (event) => {
  event.preventDefault();
  run(text.property('value'));
});
// Ctrl or Cmd and Enter runs the query, as in Neo4j Browser.
text.on('keydown', (event) => {
  if (event.key === 'Enter' && (event.ctrlKey || event.metaKey)) {
    event.preventDefault();
    run(text.property('value'));
  }
});

// The queries run, newest first, each once. Clicking one runs it again.
function remember(q) {
  const at = history.indexOf(q);
  if (at >= 0) history.splice(at, 1);
  history.unshift(q);
  d3.select('#history')
      .selectAll('li')
      .data(history, (q) => q)
      .join((enter) => {
        const item = enter.append('li');
        item.append('button');
        return item;
      })
      .select('button')
      .text((d) => d)
      .on('click', (event, d) => {
        text.property('value', d);
        run(d);
      });
}

// A key for the labels drawn, with their colours, over the graph.
function showLegend() {
  d3.select('#graph .legend')
      .selectAll('li')
      .data([...new Set(view.nodes.map((d) => d.label))].sort())
      .join('li')
      .text((d) => d || 'no label')
      .style('--colour', (d) => colourOf(d));
}

function showTable(answer) {
  const table = d3.select('#table table');
  table.selectAll('*').remove();
  table.append('tr')
      .selectAll('th')
      .data(answer.columns)
      .join('th')
      .text((d) => d);
  table.selectAll('tr.row')
      .data(answer.rows)
      .join('tr')
      .attr('class', 'row')
      .selectAll('td')
      .data((d) => d)
      .join('td')
      .text((d) => d.value === null ? 'null' : d.value);
}

// As a name is typed, sg serve suggests the names that start with it, from the
// index. Picking one shows that node and the record.
const search = d3.select('#search');
const searchInput = search.select('input');
const suggestions = search.select('ul');
let request = 0;
let active = -1;

function mark(index) {
  active = index;
  searchInput.attr('aria-activedescendant', index < 0 ? null : 'name-' + index);
  suggestions.selectAll('li').attr('aria-selected', (_, i) => i === index);
  if (index >= 0) {
    suggestions.selectAll('li').nodes()[index].scrollIntoView(
        {block: 'nearest'});
  }
}

function closeNames() {
  ++request;  // Ignore any answer still on the way.
  suggestions.selectAll('li').remove();
  searchInput.attr('aria-expanded', false);
  mark(-1);
}

function choose(name) {
  closeNames();
  searchInput.property('value', '');
  const q = `MATCH (n {name: ${literal(name)}}) RETURN n.name`;
  text.property('value', q);
  run(q).then(() => inspect(view.nodes[0]));
}

search.on('submit', (event) => {
  event.preventDefault();
  if (active >= 0) choose(suggestions.selectAll('li').data()[active]);
});

searchInput.on('blur', closeNames).on('keydown', (event) => {
  if (event.isComposing) return;
  const size = suggestions.selectAll('li').size();
  if (event.key === 'Escape') {
    // With no names to dismiss, let Escape reach the inspector.
    if (size) event.stopPropagation();
    closeNames();
    return;
  }
  if (!size || !['ArrowDown', 'ArrowUp'].includes(event.key)) return;
  event.preventDefault();
  if (event.key === 'ArrowDown') {
    mark((active + 1) % size);
  } else {
    mark(active <= 0 ? size - 1 : active - 1);
  }
});

searchInput.on('input', async () => {
  closeNames();
  const prefix = searchInput.property('value');
  if (!prefix) return;
  const current = request;
  const answer = await api.names(prefix);
  if (current !== request) return;
  suggestions.selectAll('li')
      .data(answer.names)
      .join('li')
      .attr('role', 'option')
      .attr('id', (_, i) => 'name-' + i)
      .attr('aria-selected', false)
      .text((d) => d)
      .on('mousedown', (event) => event.preventDefault())  // Keep input focus.
      .on('click', (event, name) => choose(name));
  searchInput.attr('aria-expanded', answer.names.length > 0);
});

// Double-clicking a node, or the inspector's button, draws the nodes at the
// other end of the relationships, those out of it and those into it.
d3.select('#inspector .expand').on('click', () => expand(view.selected));
async function expand(node) {
  const record = await api.node(node.id);
  const {outgoing, incoming} = record;
  view.show(
      [...outgoing, ...incoming].map(
          (d) => ({id: d.node, name: d.name, label: d.label})),
      [
        ...outgoing.map((d) => ({
                          id: d.id,
                          from: node.id,
                          to: d.node,
                          type: d.type,
                          properties: d.properties,
                        })),
        ...incoming.map((d) => ({
                          id: d.id,
                          from: d.node,
                          to: node.id,
                          type: d.type,
                          properties: d.properties,
                        })),
      ],
      true);
  showLegend();
}

// The inspector's second button draws the nodes whose embeddings are most like
// the node's, joined to it by their cosines, when sg embed has kept them.
d3.select('#inspector .similar').on('click', () => similar(view.selected));
async function similar(node) {
  const answer = await api.similar(node.id);
  const status = d3.select('#status').classed('error', Boolean(answer.error));
  if (answer.error) {
    status.text(answer.error);
    return;
  }
  // A line from the node to each of them, with the cosine, and the less alike,
  // the longer the line.
  const links = [];
  for (const d of answer.similar) {
    links.push({
      id: `similar ${d.id}`,
      from: node.id,
      to: d.id,
      type: 'SIMILAR',
      properties: {cosine: d.cosine.toFixed(2)},
      distance: 80 + 300 * (1 - d.cosine),
    });
  }
  view.show([node, ...answer.similar], links);
  showLegend();
  status.text(
      `The ${count(answer.similar.length, 'node')} most like ` +
      `${node.name}, by the cosines of their embeddings`);
}

// The inspector closes with the button or with Escape, which gives the
// graph the full width back, most of all in a small window.
function closeInspector() {
  d3.select('#inspector').classed('open', false);
}
d3.select('#inspector .close').on('click', closeInspector);
d3.select(document).on('keydown.inspector', (event) => {
  if (event.key === 'Escape') closeInspector();
});

// Clicking a node shows the record as sg keeps it on disk: the label, where
// it is, the bytes, the chain of properties, and the chains of relationships,
// out and in.
async function inspect(node) {
  if (!node) return;
  view.select(node);
  const record = await api.node(node.id);
  const panel = d3.select('#inspector').classed('open', true);
  panel.select('h2').text(record.name);
  panel.select('.label')
      .text(record.label || 'no label')
      .style('color', colourOf(record.label));
  panel.select('.where').text(
      `Node ${record.id}: page ${record.page}, offset ${record.offset}`);
  panel.select('.bytes').text(record.bytes);
  panel.select('.properties')
      .selectAll('li')
      .data(record.properties)
      .join('li')
      .text(
          (d) => `${d.key}: ${literal(d.value)}\n` +
              `Property ${d.id}: page ${d.page}, offset ${d.offset}`);
  for (const [chain, arrow] of [['outgoing', '→'], ['incoming', '←']]) {
    panel.select(`.${chain}`)
        .selectAll('li')
        .data(record[chain])
        .join('li')
        .text(
            (d) => `${d.type} ${arrow} ${d.name}\n` +
                `Relationship ${d.id}: page ${d.page}, offset ${d.offset}`);
  }
}

// In the browser build, the header links to the graphs the page can make,
// with the one it made marked, and the company's graph opens on a query for it.
if (api.graph) {
  d3.select('#graphs')
      .classed('shown', true)
      .selectAll('a')
      .classed('active', function() {
        return this.dataset.graph === api.graph;
      });
}
if (api.opening) text.property('value', api.opening);
run(text.property('value'));
