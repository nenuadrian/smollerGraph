# The sample graphs

## The facts file

`sg load` reads a text file with one fact a line, which is a node, or two nodes with a relationship between them. The
file [`examples/data/animals.txt`](https://github.com/smollerGraph/smollerGraph/blob/main/examples/data/animals.txt) is a
short one, and the archive of a release has it as `data/animals.txt`.

`sg load` accepts both LF and CRLF line endings and an optional UTF-8 byte order mark at the start of the file.
It skips blank lines and ignores spaces and tabs after a fact.

```text
# People and what they wrote
(Ada:Person {born: 1815, field: 'maths'})
(Ada)-[:WROTE {year: 1843}]->(Note G:Text)
```

| Part | Format | Limit |
|---|---|---|
| Name of a node | Text without brackets or braces, which stands for the same node in each fact | 47 bytes |
| Label | After a colon, and optional | 31 bytes |
| Relationship type | After `[:` | 31 bytes |
| Properties | In braces, after a space, and optional | 15 bytes for a key |
| Value of a property | A whole number from 0 up, or text in single or double quotes | 42 bytes for text |
| Comment | A line that starts with `#` | |

`sg load` stops at the first line that it can't read and prints it, while the facts before that line stay in the graph.
Loading them again adds their relationships a second time. Remove the folder of the graph, or name a new one, after a
failed load or a change to the file.

## From two CSV files

Write the nodes in `nodes.csv`. The `name` column identifies the node. The `label` column is optional.

```csv
name,label,born,topic
Ada,Person,1815,
Note G,Text,,Ada's notes
```

Each name appears once in `nodes.csv`, even when two rows have different labels.
In `relationships.csv`, `from` and `to` must match names in `nodes.csv` exactly, including case.
The `type` column names the relationship.

```csv
from,type,to,year
Ada,WROTE,Note G,1843
```

Run these commands from the repository with Python 3 and `sg` on your path.

```bash
python3 tools/csv_to_facts.py nodes.csv relationships.csv > people.txt
sg load people.sg people.txt
sg query people.sg "MATCH (a:Person)-[:WROTE]->(b) WHERE a.born > 1800 RETURN a.name, a.born, b.name, b.topic"
```

The row is `Ada | 1815 | Note G | Ada's notes`. The number in `born` lets the query compare years.

Save both files as UTF-8. The other columns are properties. Their names start with a letter or underscore and can
continue with digits too, all in ASCII. An empty cell leaves the property out. A value of only digits becomes a
whole number, so leading zeros fall away. Other values are text. A text can have either kind of quote, but not
both, and has to fit on one line.

The script checks both files before it writes any facts. For example, `Note g` in place of `Note G` in the
example above gives `relationships.csv:2: unknown node 'Note g' in 'to' column`. Fix the row and run the script again
before loading the graph.

## Mammals and birds from Wikidata

`examples/data/wikidata.txt` holds 21,834 taxa from [Wikidata](https://www.wikidata.org), which is
under CC0: each species of mammal and bird that the IUCN has assessed, with its scientific name, its
conservation status, its weight when Wikidata has one, and the genera, families, orders and classes
above it, joined by `PARENT_TAXON`. `tools/wikidata.py` writes it from Wikidata's query service, in
a few minutes:

```bash
python3 tools/wikidata.py examples/data/wikidata.txt
./build/sg load wikidata.sg examples/data/wikidata.txt
./build/sg query wikidata.sg "MATCH (s:Species {name: 'Red fox'})-[:PARENT_TAXON*3]->(o) RETURN o.name"
```

## A company's Active Directory

`examples/data/company.txt` is a made-up company's Active Directory, written by `tools/company.py`
from two lists of names and a seeded random generator: 275 accounts, 277 computers and 9 groups,
joined the way [BloodHound](https://github.com/SpecterOps/BloodHound) draws them, each relationship
pointing the way an attacker would go, with `MemberOf`, `AdminTo`, `HasSession`,
`ForceChangePassword` and `GenericAll`. A shortest path along any of the five, from an account to
Domain Admins, is an attack path:

```bash
python3 tools/company.py examples/data/company.txt
./build/sg load company.sg examples/data/company.txt
./build/sg query company.sg "MATCH p = shortestPath((u:User)-[:MemberOf|AdminTo|HasSession|ForceChangePassword|GenericAll*]->(g:Group {name: 'Domain Admins'})) RETURN u.name, length(p)"
```

## A campus clothing swap

In [campus-swap.txt](https://github.com/smollerGraph/smollerGraph/blob/main/examples/data/campus-swap.txt)
each of 13 students offers one item.
Follow `WANTS` from a student to an item, then `OFFERED_BY` to the student who has it.
For example, Bo wants Eva's blue cap and Eva wants Bo's red scarf. They can trade directly.

```bash
./build/sg load campus.sg examples/data/campus-swap.txt
./build/sg query campus.sg "MATCH (s:Student)-[:WANTS]->(i:Item)-[:OFFERED_BY]->(t) RETURN s.name, i.name, t.name"
```

Maya wants Leo's sweater, but Leo doesn't want her hoodie. Can she trade anyway?
Look for a way back to Maya in six hops, two for each student.

```bash
./build/sg query campus.sg "MATCH (a {name: 'Maya'})-[:WANTS]->(b)-[:OFFERED_BY]->(c)-[:WANTS]->(d)-[:OFFERED_BY]->(e)-[:WANTS]->(f)-[:OFFERED_BY]->(g {name: 'Maya'}) RETURN a.name, b.name, c.name, d.name, e.name, f.name, g.name"
```

The row reads `Maya | Cream sweater | Leo | Denim jacket | Noor | Green hoodie | Maya`.
Noor wants Maya's hoodie, so the three can swap together.

Now try Sam's cardigan. Who wants it?

```bash
./build/sg query campus.sg "MATCH (s:Student)-[:WANTS]->(i {name: 'Grey cardigan'}) RETURN s.name"
```

Ren and Inez both do. Sam can trade directly with Ren, or trade with Ana and Inez
in a three-way swap. The two trades share the cardigan, so only one can go ahead.
