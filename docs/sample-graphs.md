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
