# Building and running

## With a coding agent

An agent such as Claude Code or Codex can take you through this page. Give it the prompt below, and it asks if you want
to try smollerGraph, use it in a project or contribute, then follows
[`skills/smollergraph/SKILL.md`](https://github.com/smollerGraph/smollerGraph/blob/main/skills/smollergraph/SKILL.md).

```text
Set up smollerGraph with me from https://github.com/smollerGraph/smollerGraph
and read skills/smollergraph/SKILL.md first.
```

## Building and running

You need CMake 3.28 or newer, Ninja and a C++20 compiler.

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/sg load animals.sg examples/data/animals.txt
./build/sg query animals.sg "MATCH (a:Animal) WHERE a.name STARTS WITH 'R' RETURN a.name"
./build/sg query animals.sg "MATCH (a) WHERE a.name CONTAINS 'mouse' RETURN a.name"
./build/sg query animals.sg "MATCH (a) WHERE a.diet ENDS WITH 'bivore' RETURN a.name"
./build/sg walk animals.sg "Red fox" EATS 2
./build/sg path animals.sg "Tawny owl" Rabbit EATS
./build/sg query animals.sg "MATCH (a {name: 'Red fox'})-[:EATS*2]->(c) RETURN c.name"
./build/make_friends 1000 10 friends
./build/sg load friends.sg friends/friends.txt
./build/sg path friends.sg "Person 1" "Person 2" KNOWS weight
```

To check a graph after an interrupted load, stop any writer first, then run:

```bash
./build/sg check animals.sg
# ok: relationship chains and name index agree
```

`sg check` opens existing files for reading only. It checks that each relationship is reachable exactly
once in its source node’s outgoing chain and its target node’s incoming chain, and that the B+ tree
finds the right node for each name. A cycle, broken link or missing entry reports the file and record
or index page; the command stops at the first error and exits with 1. A clean check exits with 0.
This checks structural agreement, not whether all intended facts were loaded. It does not check
properties, label/type tokens or embeddings, repair data, or take a snapshot during a write.

`sg load` stops at the first fact it can't read. It prints the line number, the reason and the
fact, for example `sg: line 4: expected ')': (Rabbit`. Comments and blank lines count towards the
line number. Facts above that line have already been added to the graph.

`sg path` finds a shortest path between two nodes, along relationships of one type followed either
way, with a breadth-first search from both ends, which meet in the middle, and says how many nodes
it reached and how many pages it read. Given a property's key, such as `weight`, it finds a cheapest
path instead, whose weights add up to the least, with Dijkstra's algorithm, from both ends too.

`sg embed` gives each node an embedding, a vector of 256 numbers that stands for where it is in the
graph, with FastRP, as Neo4j's Graph Data Science library computes them: a sparse random vector for
each node, then rounds in which a node's vector becomes the sum of its neighbours' vectors. It keeps
them in the graph's folder, a kibibyte for each node, and `sg similar` prints the nodes whose
embeddings point most nearly the same way as a node's, by their cosine
([the formulas](how-it-works.md#embeddings)):

```bash
./build/sg embed wikidata.sg PARENT_TAXON
./build/sg similar wikidata.sg "Blue whale" 10
```

`sg export` writes a graph into a folder for programs outside the database, such as a script that
trains a model on it: `nodes.jsonl`, a line of JSON for each node, with its id, name, label and
properties, and `relationships.csv`, the ids of the nodes each relationship joins, and its type.
`tools/gnn.py` trains a small graph neural network on it, a GraphSAGE of four layers in PyTorch,
which learns which species are threatened from their weights and from what's known of their
relatives, and writes the risk it gives the species it didn't learn from as facts, which `sg load`
adds to the graph, for Cypher to ask about:

```bash
./build/sg export wikidata.sg export
uv run --with torch --with numpy python tools/gnn.py export predictions.txt
./build/sg load wikidata.sg predictions.txt
./build/sg query wikidata.sg "MATCH (s:Species) WHERE s.status = 'least concern' AND s.risk > 70 RETURN s.name, s.risk"
```

For a first query and the rows to expect at each step, [query the animals with Cypher](cypher.md).

`sg query` answers a small subset of [Cypher](https://opencypher.org): a pattern of nodes, with a
label and properties to match, joined by relationships of a type, or of any of a few with bars
between them, `-[:EATS|LIVES_IN]->`, that go right, `-[:EATS]->`,
left, `<-[:EATS]-`, or either way, `-[:EATS]-`, for one hop or `*N`, then an optional `WHERE` of
comparisons joined by `AND`, such as `b.weight_g < 1000`, and `RETURN [DISTINCT]` properties of its
variables. Return `count(*)` or `count(a)` for the number of matches, or
`count(a.diet)` to count only matches with that property. The other returned
columns are the grouping keys (typed values, including one group for missing
properties). Without a grouping key an empty match returns one count row of
zero; with grouping keys it returns no rows. `count(DISTINCT ...)` is not
supported. `EXPLAIN` names this step `EagerAggregation`.

To sort rows, add `ORDER BY` and one or more returned properties or functions
(`length(p)`, `cost(p)` or `count(a)`). Each key can have `ASC` (the default) or `DESC`. With `ASC`, text
comes before numbers and missing properties come last; `DESC` reverses that order. Rows tied on
every key keep their previous order.
An optional `LIMIT n` takes the first n rows after aggregation, `DISTINCT` and sorting;
`LIMIT 0` returns the column headings but no rows.

To count the animals eating each node, with larger groups first:

```bash
./build/sg query animals.sg "MATCH (a)-[:EATS]->(b) RETURN b.name, count(a) ORDER BY count(a) DESC, b.name"
```

For the three heaviest animals, breaking ties by name:

```bash
./build/sg query animals.sg "MATCH (a:Animal) RETURN a.name, a.weight_g ORDER BY a.weight_g DESC, a.name LIMIT 3"
```

A match can visit a node again, but it can use each relationship only once, even when following
it the other way. Two relationships between the same nodes count separately. This query asks what
else the animals that eat a field mouse eat.

```bash
./build/sg query animals.sg "MATCH (m {name: 'Field mouse'})<-[:EATS]-(a)-[:EATS]->(b) RETURN a.name, b.name"
```

The only row is `Red fox | Rabbit`. Going back to the field mouse would use the same relationship
twice.

Give a relationship a name before the colon to use its properties in `WHERE` and `RETURN`.
In the animals graph, only one of the fox's meals has a source.

```bash
./build/sg query animals.sg "MATCH (a {name: 'Red fox'})-[r:EATS]->(b) RETURN b.name, r.source"
./build/sg query friends.sg "MATCH (a {name: 'Person 1'})-[r:KNOWS]->(b) WHERE r.weight < 5 RETURN b.name, r.weight"
```

The first query gives `Rabbit | Wikipedia` and `Field mouse | null`. A missing property gives
`null` in a result and passes no comparison. Each variable names one node or one relationship.
Leave a relationship with a star unnamed, as the query language here has no lists yet.

`MATCH p = shortestPath((a {name: 'Red fox'})-[:PARENT_TAXON*]-(b {name: 'Lion'}))`
finds a shortest path between two nodes, which `RETURN p` returns, and `length(p)` its length.
`MATCH p = (a {name: 'Person 1'})-[:KNOWS* WSHORTEST(weight)]-(b {name: 'Person 2'})`, as Kùzu
writes it, finds a cheapest path, and `cost(p)` returns what its weights add up to. The plan starts from the node that's cheapest to
find, by its name in the index, then by its label, and expands from it both ways along the pattern,
or for a shortest path, finds both its ends, and `EXPLAIN` in front shows it.

The longest of the owl's shortest paths to the plants (using either direction of `EATS`):

```bash
./build/sg query animals.sg "MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-(b:Plant)) RETURN b.name, length(p) ORDER BY length(p) DESC LIMIT 1"
```

This returns `Clover | 4`. A weighted path can instead be sorted by a returned `cost(p)`.
Only returned properties, these path functions and count expressions are sort keys; aliases
and general expressions are not supported.

`STARTS WITH`, `ENDS WITH` and `CONTAINS` look for text at the start, at the end or anywhere in
a string property. In the animals example, the names Red fox and Rabbit start with `'R'`, the
name Field mouse contains `'mouse'` and Rabbit's diet ends with `'bivore'`. The keywords ignore
case, but the text is case-sensitive. An empty string matches every string. Numbers and missing
properties never match.

## Run several queries on one graph

Start `./build/sg shell animals.sg` and enter one query per line. Try the same query twice.

```text
MATCH (a:Animal)-[:EATS]->(b:Plant) RETURN a.name, b.name
MATCH (a:Animal)-[:EATS]->(b:Plant) RETURN a.name, b.name
```

The second query reads zero pages from disk because the first left them in memory. Blank
lines are ignored. A mistake prints an error and you can try again. End the input with
Ctrl+D on an empty line (Ctrl+Z then Enter on Windows).

You can also pipe queries in or read them from a file. The prompt appears only at a terminal.
The shell exits with status 1 if any query failed, even when later queries succeeded.

```bash
echo "MATCH (a:Animal) RETURN a.name" | ./build/sg shell animals.sg
./build/sg shell animals.sg < queries.txt
```

## With Docker

The same build and tests on a clean Ubuntu, as CI runs them on each push:

```bash
docker build --target test .
```

And the docs, with the API reference, the explorer in `explorer/` and the coverage report in
`coverage/`, as CI publishes them, written to `site/`:

```bash
docker build --target docs --output site .
```
