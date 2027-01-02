# Query the animals with Cypher

What does a red fox eat? Which plants feed those animals? In Cypher you draw the part
of the graph you want to find. A pair of parentheses stands for a node, and an arrow
between two nodes stands for a relationship.

## Load the animals

From the root of a [source build](building.md), load the
[animal facts](sample-graphs.md#the-facts-file) once into a new graph.

```bash
./build/sg load animals.sg examples/data/animals.txt
```

Run a query with `./build/sg query animals.sg "…"`, putting the query between the quotes.
For the examples below, open the shell instead and paste one line at a time.

```bash
./build/sg shell animals.sg
```

Leave the shell with Ctrl+D on a blank line (Ctrl+Z then Enter on Windows).
The examples show the column headings and rows. The time and page counts vary.
With the [0.24.0 download](downloads.md), use `./sg`, `data/animals.txt` and one
`./sg query` per example. The shell, string comparisons such as `STARTS WITH`,
named relationships, `count()`, `ORDER BY` and `LIMIT` came later.

## Find nodes with MATCH

`MATCH` finds the nodes that fit the pattern. In `(a:Animal)`, `a` is a name you give
the node for this query, and `Animal` is a label in the graph. `RETURN` picks the
columns. A dot reads a property of the node.

```cypher
MATCH (a:Animal) RETURN a.name, a.legs
```

```text
a.name | a.legs
Red fox | 4
Rabbit | 4
Field mouse | 4
Tawny owl | 2
```

## Filter with WHERE

Which four-legged animals weigh less than a kilogram? The file gives weights in grams.
With `AND`, both comparisons must hold for a row to pass.

```cypher
MATCH (a:Animal) WHERE a.legs = 4 AND a.weight_g < 1000 RETURN a.name, a.weight_g
```

```text
a.name | a.weight_g
Field mouse | 25
```

The comparison operators are `=`, `<>`, `<`, `<=`, `>` and `>=`. For text,
`STARTS WITH`, `ENDS WITH` and `CONTAINS` match a prefix, a suffix and a substring.
The letters in the text are case-sensitive.

```cypher
MATCH (a:Animal) WHERE a.name STARTS WITH 'R' RETURN a.name
```

```text
a.name
Red fox
Rabbit
```

## Follow a relationship

The fox is a single starting point. Put the name in braces, and follow each outgoing
`EATS` arrow. Give the relationship a name, `r`, to read a property of the arrow.
Only one of these facts has a source. The other gives `null`.

```cypher
MATCH (a {name: 'Red fox'})-[r:EATS]->(b) RETURN b.name, r.source
```

```text
b.name | r.source
Rabbit | Wikipedia
Field mouse | null
```

Who eats the field mouse? Start at the mouse and point the arrow back at it.

```cypher
MATCH (m {name: 'Field mouse'})<-[:EATS]-(a) RETURN a.name
```

```text
a.name
Red fox
Tawny owl
```

Leave the arrowhead off to follow a relationship either way. A bar lets the same step
follow either of two types. Here the owl belongs to a class and lives in a habitat.

```cypher
MATCH (a:Animal)-[:IS_A|LIVES_IN]->(b) WHERE a.legs = 2 RETURN b.name
```

```text
b.name
Bird
Forest
```

## Remove duplicates, sort and limit the rows

Two animals live in each habitat. Returning the name of the habitat alone gives four
rows. `DISTINCT` keeps one row for each different set of returned values.

```cypher
MATCH (a:Animal)-[:LIVES_IN]->(h) RETURN DISTINCT h.name
```

```text
h.name
Forest
Meadow
```

`LIMIT` caps the rows after aggregation, `DISTINCT` and sorting. Without `ORDER BY`, the habitat
you get depends on the order the query finds them in. A limit of zero keeps just
the column heading.

```cypher
MATCH (a:Animal)-[:LIVES_IN]->(h) RETURN DISTINCT h.name LIMIT 1
```

```text
h.name
Forest
```

Use `ORDER BY` to sort on returned properties, path functions and counts. `ASC` (the
default) sorts in ascending order, and `DESC` sorts in descending order. Supply
another returned key to break ties. To find the two heaviest animals, with names
ascending when weights tie:

```cypher
MATCH (a:Animal) RETURN a.name, a.weight_g ORDER BY a.weight_g DESC, a.name LIMIT 2
```

```text
a.name | a.weight_g
Red fox | 6000
Rabbit | 2000
```

Ascending order places text before numbers and missing values last; descending
order reverses this. Rows tied on every key retain their previous order.

## Count and group the matches

`count(*)` counts every match of the pattern, as does `count(a)` for a
bound variable. `count(a.diet)` counts only matches where that property is
present. Other returned columns group the matches, with missing properties
forming a single null group and numbers distinct from text.

```cypher
MATCH (a)-[:EATS]->(b) RETURN b.name, count(a) ORDER BY count(a) DESC, b.name LIMIT 2
```

```text
b.name | count(a)
Field mouse | 2
Clover | 1
```

An empty match with only counts returns one row of zeros; with other returned
columns it returns no groups. Aggregation runs before `DISTINCT`, sorting
and limiting. `count(DISTINCT ...)` is not supported.

## Walk two hops or find a shortest path

Which plants feed the animals the fox eats? `*2` follows exactly two `EATS` arrows.
The middle node can be either the rabbit or the field mouse.

```cypher
MATCH (a {name: 'Red fox'})-[:EATS*2]->(p:Plant) RETURN p.name
```

```text
p.name
Clover
Wheat
```

To see how the fox reaches wheat, name the path `p` and use `shortestPath` with a
star in place of a fixed hop count. `p` shows the route. `length(p)` counts the
relationships.

```cypher
MATCH p = shortestPath((a {name: 'Red fox'})-[:EATS*]->(b {name: 'Wheat'})) RETURN p, length(p)
```

```text
p | length(p)
(Red fox)-[:EATS]->(Field mouse)-[:EATS]->(Wheat) | 2
```

How many relationships separate the owl from each plant? Follow `EATS` in either
direction, return the path length and sort the longest first.

```cypher
MATCH p = shortestPath((a {name: 'Tawny owl'})-[:EATS*]-(b:Plant)) RETURN b.name, length(p) ORDER BY length(p) DESC
```

```text
b.name | length(p)
Clover | 4
Wheat | 2
```

A cheapest path can also be sorted by `cost(p)`, the sum of the weights, when
that column is returned.

## What a match is

The rules behind the examples can be stated on [the graph as a set of nodes and
relationships](how-it-works.md#what-a-graph-is). A pattern has nodes with a relationship between
neighbors, where `*N` stands for $N$ relationships with unnamed nodes in between. A match of a
pattern with $k$ relationships assigns a node $v_i \in V$ to each node of the pattern and a
relationship $e_i \in E$ to each relationship of the pattern.

$$
m = (v_0, e_1, v_1, e_2, \dots, e_k, v_k)
$$

It has to meet these conditions.

| Condition | Formally |
|---|---|
| A relationship joins two nodes the way the arrow points | $(\mathrm{from}(e_i), \mathrm{to}(e_i)) = (v_{i-1}, v_i)$ for `-->`, $(v_i, v_{i-1})$ for `<--`, and one of the two without an arrowhead |
| It has one of the types $T_i$ in the brackets | $\tau(e_i) \in T_i$ |
| No relationship is used twice, while a node can be | $e_i \ne e_j$ for $i \ne j$ |
| A node has the label that the pattern gives it | $\lambda(v_i) = \ell_i$ |
| Properties in braces and comparisons in `WHERE` hold | $\pi(x, \text{key})$ has a value, and it compares with the one in the query as the operator says |

A number and a text are unequal, and neither is less than the other. A relationship from a node to
the same node fits a step without an arrowhead twice, once each way.

`RETURN` turns each match in the set $M$ of all matches into a row, with a function per column. Two
matches can give the same row, which makes the result a collection with repeats. `DISTINCT` keeps
one row of each.

$$
\text{rows} = \big[\, (c_1(m), \dots, c_n(m)) : m \in M \,\big]
$$

`count` splits $M$ into groups $M_g$ by the values $g$ of the other columns.

$$
\text{count}(*) = \lvert M_g \rvert \qquad \text{count}(a.\text{key}) = \big\lvert \{\, m \in M_g : \pi(m(a), \text{key}) \text{ has a value} \,\} \big\rvert
$$

Here $m(a)$ is the node or the relationship that the match assigns to the variable `a`. The plan of
a query decides the order in which rows are found and doesn't change the set $M$.

## Shortest and cheapest paths

A star without a number stands for $k \ge 0$ relationships of the given types, all followed the way
the arrow says. Let $P(a, b)$ be the matches of `(a)-[:T*]-(b)` between two nodes, over all $k$. A
shortest path is one with the fewest relationships, and `length(p)` is their number.

$$
\text{dist}(a, b) = \min_{p \in P(a, b)} k
$$

A cheapest path, written `-[:T* WSHORTEST(weight)]-`, has the lowest sum of the weights
$w(e) = \pi(e, \text{weight})$ of the relationships on it, which `cost(p)` returns.

$$
\text{cost}(a, b) = \min_{p \in P(a, b)} \sum_{i=1}^{k} w(e_i)
$$

The weight has to be a whole number of 0 or more, and relationships without such a value aren't
followed. A query returns one path for each pair of nodes, also where several are equally good, and
no row for a pair without a path. From a node to the same node the path has a length of 0.
[Searching from both ends](how-it-works.md#searching-from-both-ends) says how the two are found.

## Read the plan

Put `EXPLAIN` before a query to see how it would run. Here the database looks up
the fox by name, follows the outgoing `EATS` relationships and reads each food's name.

```cypher
EXPLAIN MATCH (a {name: 'Red fox'})-[:EATS]->(b) RETURN b.name
```

```text
NodeIndexSeek (a {name: 'Red fox'})
Expand (a)-[:EATS]->(b)
Return b.name
```

## What is missing?

smollerGraph reads [a subset of Cypher](decisions/0013-a-subset-of-cypher.md).
These are some differences you may notice coming from Neo4j.

| Feature | What you can do today |
|---|---|
| `OR` in `WHERE` | Run separate queries. The bar between relationship types only applies to that step. |
| Writes such as `CREATE` and `SET` | Edit the [facts file](sample-graphs.md#the-facts-file) and load it into a fresh graph. |
