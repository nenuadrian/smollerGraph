# How it works

smollerGraph keeps a graph in a folder of files and answers a subset of Cypher about it. The library does both, and
`sg`, the page in a browser and your own program are ways into the same code.

<!-- diagram: database -->

## A graph on disk

A graph is a folder with seven files, each made of pages of 4 KiB. Six of them hold records of a fixed size, where the id
of a record gives its page and its place in the page, which makes reading a node or a relationship one page read at
most. The seventh has the names in a B+ tree.

| File | What a record has | Size |
|---|---|---|
| `nodes` | A name, the token of its label, its first relationship out, its first relationship in and its first property | 64 bytes |
| `relationships` | The token of its type, the two nodes, the next relationship out, the next one in and its first property | 24 bytes |
| `properties` | A key, a whole number or a string, and the next property | 64 bytes |
| `labels`, `types` | A name, whose number is the token that nodes and relationships keep in its place, as in Neo4j | 32 bytes |
| `names` | The names of the nodes in order, each with the id of its node | 4 KiB for a node of the tree |
| `embeddings` | The 256 numbers of a node, which `sg embed` computes with FastRP | 1 KiB |

The relationships of a node are two chains, one of those that start at it and one of those that end at it, which lets a
query follow them either way. The properties of a node or of a relationship are a chain as well.

A buffer pool per file keeps its pages in memory. The library asks the pool for a page, and the pool reads the file when
none of its frames has the page.

## What a query goes through

The page sends the text of a query to `sg serve`. In the explorer the same code runs in the page as WebAssembly, and
`sg query` runs it from the command line.

<!-- diagram: query -->

`PlanQuery` turns a query into steps, starting from the node of the pattern that is the cheapest to find. A name is
found in the index, a label by a scan that keeps the nodes with it, and otherwise each node is a start. The steps go
from there along the relationships of the pattern, with a filter as early as its node is known. `EXPLAIN` in front of a
query prints them.

```bash
./build/sg query animals.sg "EXPLAIN MATCH (a {name: 'Red fox'})-[:EATS*2]->(c) RETURN c.name"
```

```text
NodeIndexSeek (a {name: 'Red fox'})
Expand (a)-[:EATS]->(_1)
Expand (_1)-[:EATS]->(c)
Return c.name
```

A path between two nodes is a step as well. `shortestPath` searches breadth first from both ends, which meet in the
middle, and `WSHORTEST` finds the cheapest path with Dijkstra's algorithm.

## Where to read more

The [decisions](decisions/README.md) say why it is built this way, and the [API reference](api/index.md) has the
classes and functions, from the comments in the headers. [Where a query
goes](https://github.com/smollerGraph/smollerGraph/blob/main/CONTRIBUTING.md#where-a-query-goes) lists the files that a
change to the query language touches.
