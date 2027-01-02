# How it works

smollerGraph keeps a graph in a folder of files and answers a subset of Cypher about it. The library does both, and
`sg`, the page in a browser and your program are ways into the same code.

<!-- diagram: database -->

## What a graph is

A graph is a set of nodes $V$ and a set of relationships $E$, with functions that say what each of them has.

$$
G = (V, E, \mathrm{from}, \mathrm{to}, \lambda, \tau, \pi)
$$

| Symbol | Meaning |
|---|---|
| $\mathrm{from}, \mathrm{to} : E \to V$ | The node that a relationship starts at and the one that it ends at, which can be the same node |
| $\lambda : V \rightharpoonup \text{labels}$ | The label of a node. The harpoon marks a function that is undefined for some nodes |
| $\tau : E \to \text{types}$ | The type of a relationship |
| $\pi : (V \cup E) \times \text{keys} \rightharpoonup \text{values}$ | The value of a property, a whole number of 64 bits or a text. A key that isn't set has no value, which Cypher calls `null` |

Two relationships can have the same nodes and the same type, since a relationship is an element of $E$ and not a pair of
nodes. A name is a property that no two nodes share, which is what lets the facts file and the index refer to a node by
it.

$$
\pi(u, \text{name}) = \pi(v, \text{name}) \;\Rightarrow\; u = v \qquad u, v \in V
$$

[What a match is](cypher.md#what-a-match-is) defines the answer to a query on such a graph.

## A graph on disk

A graph is a folder with seven files, each made of pages of 4 KiB. Six of them hold records of a fixed size, where the id
of a record gives the page and the place in the page, which makes reading a node or a relationship one page read at
most. The seventh has the names in a B+ tree.

| File | What a record has | Size |
|---|---|---|
| `nodes` | A name, the token of the label, the first relationship out, the first relationship in and the first property | 64 bytes |
| `relationships` | The token of the type, the two nodes, the next relationship out, the next one in and the first property | 24 bytes |
| `properties` | A key, a whole number or a string, and the next property | 64 bytes |
| `labels`, `types` | A name, whose number is the token that nodes and relationships keep instead of the name, as in Neo4j | 32 bytes |
| `names` | The names of the nodes in order, each with the id of the node | 4 KiB for a node of the tree |
| `embeddings` | The 256 numbers of a node, which `sg embed` computes with [FastRP](#embeddings) | 1 KiB |

Nodes and relationships are numbered from 0 in the order they were added. Page 0 of a file holds the number of records,
and a page has room for $n = \lfloor 4096 / s \rfloor$ records of $s$ bytes, which is 64 nodes, 170 relationships or 4
embeddings. Record $i$ is found without a search (`RecordFile::PageOf` and `OffsetOf`).

$$
\text{page}(i) = 1 + \left\lfloor \frac{i}{n} \right\rfloor \qquad \text{offset}(i) = (i \bmod n)\, s
$$

The relationships of a node are two chains, one of those that start at it and one of those that end at it, which lets a
query follow them either way. The properties of a node or of a relationship are a chain as well.

A buffer pool per file keeps the pages in memory. The library asks the pool for a page, and the pool reads the file when
none of the frames has the page.

## What a query goes through

The page sends the text of a query to `sg serve`. In the explorer the same code runs in the page as WebAssembly, and
`sg query` runs it from the command line.

<!-- diagram: query -->

`PlanQuery` turns a query into steps, starting from the node of the pattern that is the cheapest to find. A name is
found in the index, a label by a scan that keeps the nodes with it, and otherwise each node is a start. The steps go
from there along the relationships of the pattern, with a filter as early as the node is known. `EXPLAIN` in front of a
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

A path between two nodes is a step as well, which searches from both ends.

## Searching from both ends

[Shortest and cheapest paths](cypher.md#shortest-and-cheapest-paths) are defined on the page about Cypher. Both searches
in `src/query.cc` run from the two ends at once, with the one from the end following the relationships backwards, and stop
by a condition that shows the path they have is a best one.

`ShortestPath` searches breadth first, a whole hop of one side at a time. After $s$ hops from the start and $t$ hops from
the end without a node in common, a path has more than $s + t$ relationships.

$$
\text{dist}(a, b) \ge s + t + 1
$$

The hop that reaches a node of the other side gives a path of $s + t + 1$ relationships, which is therefore a shortest
one. The side with fewer nodes to go on from takes the next hop.

`CheapestPath` runs Dijkstra's algorithm on both sides. With $c_a(v)$ and $c_b(v)$ as the lowest costs found so far from
the start to $v$ and from $v$ to the end, the best path so far goes through the node where their sum is lowest.

$$
\mu = \min_{v \text{ reached from both ends}} \big( c_a(v) + c_b(v) \big)
$$

Let $d_a$ and $d_b$ be the costs of the nodes that the two sides would settle next. The search ends once their sum
reaches the cost of the best path so far.

$$
d_a + d_b \ge \mu
$$

A path that costs less than $d_a + d_b$ has all of the nodes settled by one side or the other, since a node that neither
has settled is at least $d_a$ from the start and $d_b$ from the end. The cost of the path was compared with $\mu$ when the search
joined the two parts, and $\mu$ is the lowest cost of all. The argument needs weights of 0 or more, as Dijkstra's
algorithm does.

[Decision 19](decisions/0019-paths-from-both-ends.md) has what the second side saves, such as about 1,500 nodes reached in
place of 98,000 on a graph of 100,000 people.

## Embeddings

An embedding stands for the place of a node in the graph as a vector of $d = 256$ numbers. `sg embed` computes one per
node with FastRP (`src/embed.cc`), which starts from a random vector for each node $v$, drawn from a fixed seed.

$$
X^0_{v,j} = \begin{cases} +1 & \text{with probability } 1/6 \\ -1 & \text{with probability } 1/6 \\ 0 & \text{with probability } 2/3 \end{cases}
$$

In a round, the vector of a node becomes the sum of those of the neighbors $N(v)$, along relationships of one type in both
directions, scaled to a length of 1.

$$
S^k_v = \sum_{u \in N(v)} X^{k-1}_u \qquad X^k_v = \frac{S^k_v}{\lVert S^k_v \rVert_2}
$$

The embedding adds up the rounds from the second to the fifth.

$$
E_v = \sum_{k=2}^{5} X^k_v
$$

Round $k$ mixes the random vectors of the nodes that a walk of $k$ relationships leads to, and random vectors of unrelated
nodes are close to a right angle apart. Two nodes with the same neighbors have the same embedding. A node without
neighbors keeps a vector of zeros.

`sg similar` compares two nodes by the cosine of the angle between their embeddings, and prints the nodes where it is
highest, after comparing the one asked about with all others. A vector of zeros has a similarity of 0 to the rest.

$$
\text{sim}(u, v) = \frac{E_u \cdot E_v}{\lVert E_u \rVert_2 \, \lVert E_v \rVert_2}
$$

## Where to read more

The [decisions](decisions/README.md) say why it is built this way, and the [API reference](api/index.md) has the
classes and functions, from the comments in the headers. [Where a query
goes](https://github.com/smollerGraph/smollerGraph/blob/main/CONTRIBUTING.md#where-a-query-goes) lists the files that a
change to the query language touches.
