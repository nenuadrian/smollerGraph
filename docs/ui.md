# The UI and the explorer

## The UI

`sg serve` serves a graph over HTTP, with a page that runs Cypher queries and draws what they
return on a canvas, a path as the nodes on it and the relationships between them, laid out by [D3](https://d3js.org)'s force simulation, up to 500 nodes at a
time, with the rows in a table, the plan, and what the query cost on the server. A search finds a
node by name, clicking a node shows the record of the node as it's kept on disk, with the chain of
properties and the chains of relationships out and in, and double-clicking it draws the nodes at
the other end of both. The second button there draws the ten nodes with the most similar embeddings, each
at a distance that grows as their cosine falls:

```bash
./build/sg serve wikidata.sg 8474
```

Then open http://localhost:8474. Drag a node with a mouse or a finger to move it. Drag the
background to pan, and turn the wheel or pinch the background to zoom.
When a query returns rows but no nodes to draw, the page shows **Table**. For example,
`MATCH (n) RETURN count(n)` shows one row even when the count is zero.

A query on the page stops with an error once the rows take about 64 MB or it has run for five seconds
(`kQueryLimits` in `src/server.cc`), since a pattern of a few hops can match more than a server has
memory for. `sg query` and the library run a query to the end. A program that serves other people can
pass a [`RunLimits`](api:RunLimits) to `Run`.

With Docker, `docker compose up` loads the mammals and birds,
gives them their embeddings and serves them there, and `docker compose -f compose.yaml -f compose.friends.yaml up` serves the
friends from the benchmarks, with their weights, which the page draws on each relationship.

### Relationship properties

With the 1,000 people and ten friends each from [Building and running](building.md), start
`./build/sg serve friends.sg 8474` and run this query on the page.

```cypher
MATCH (a {name: 'Person 1'})-[r:KNOWS]->(b)
WHERE r.weight < 5
RETURN b.name, r.weight
```

**Table** shows `Person 27` and `4`. In the JSON from `/api/query`, the first cell identifies
the person with `{"id": 26, "value": "Person 27"}` and the second identifies the friendship
with `{"relationship": 4, "value": 4}`. A missing property has a `null` value in either cell.

Try `RETURN r.weight` alone. **Graph** still draws both people and the relationships
between them, up to the same limit of 500 nodes.

## In a browser

The UI also runs in a browser, without a server. Built with
[Emscripten](https://emscripten.org) (`brew install emscripten`), the library is WebAssembly, and the
page builds the graph of mammals and birds, with their embeddings, from the Wikidata facts each time
it opens, in the memory of the page, and keeps nothing:

```bash
emcmake cmake -S . -B build-web -G Ninja
cmake --build build-web
ctest --test-dir build-web
python3 -m http.server -d build-web/explorer 8475
```

Then open http://localhost:8475, or http://localhost:8475/?graph=company for the made-up company's
Active Directory, which opens on the attack paths. CI publishes it with the docs, at
[smollergraph.github.io/explorer](https://smollergraph.github.io/explorer/)
and [the company's](https://smollergraph.github.io/explorer/?graph=company).
