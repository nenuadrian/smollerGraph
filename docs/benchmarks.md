# Benchmarks

`make_friends` writes a social graph of made-up people, who each know ten others, with a weight on
each friendship in the facts, as LDBC's Social Network Benchmark weighs them in its cheapest path
question: `max(round(40 - sqrt(messages)), 1)`, for a number of messages the two have sent each
other, from 1 to 1,600.

`tools/bench/compare.py` loads a generated social graph into smollerGraph, Kùzu and Neo4j (in
Docker), and asks each of them two questions in Cypher from a thousand people, three times over: how
many people are two hops of KNOWS away, following them out of a person, and following them in.
`sg bench` parses and plans each query as well as running it. It writes the medians to
`tools/bench/results.json`:

```bash
./build/make_friends 100000 10 tools/bench/data
uv run --with kuzu --with neo4j python tools/bench/compare.py
```

Episodes 3, 5 and 11 measured changes this way. From episode 12, the series stopped racing Neo4j
and Kùzu, as [decision 18](decisions/0018-vanilla-versions-not-races.md) says, so
`compare.py` and `sg bench` are as episode 11 left them.

`tools/bench/ui.py` measures how many frames a second Chromium paints while the page's layout moves
a made-up graph, from 500 nodes to 20,000, drawn with SVG, drawn on a canvas, and not drawn at all,
with `sg serve` serving `ui/bench.html`, and writes them to `tools/bench/ui.json`. It opens a
window, as Chromium paints a canvas in software without one:

```bash
./build/sg serve animals.sg 8474 &
uv run --with playwright==1.64.0 python tools/bench/ui.py
```
