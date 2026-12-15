# The sample graphs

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
