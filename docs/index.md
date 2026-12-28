# smollerGraph

A small graph database, built from scratch in C++ on the YouTube series
[Building smollerGraph](https://smollergraph.nenuadrian.com). Each step of each episode is a tag
in this repository, so you can check out the code at any point in a video.

It keeps a graph in a folder of fixed-size records, in pages of 4 KiB that a buffer pool keeps in
memory, with a B+ tree that finds a node by its name, and each node's and relationship's properties
in a chain of records of their own. Labels and relationship types are tokens, numbers kept in place
of their names, as in Neo4j, and each relationship is in two chains, one of the relationships that
start at a node and one of those that end at it, so they can be followed either way. It loads facts
written as Cypher patterns, one a line, with a label after a colon and properties in braces, such as
`(Rabbit:Animal {legs: 4})`, walks relationships of one type from a node, and draws the graph in a
browser.

## The guide

- [Downloads](downloads.md): `sg` for Linux, macOS and Windows, and the explorer, from each release, with their
  checksums and where they were built, and the Docker image.
- [Building and running](building.md): `sg` built with CMake, its commands to load, walk, find paths, give nodes
  embeddings, export a graph and answer Cypher, and the same build and docs in Docker.
- [The sample graphs](sample-graphs.md): the mammals and birds from Wikidata, and a made-up company's Active
  Directory, with the scripts that write them.
- [The UI and the explorer](ui.md): the page that `sg serve` serves, which runs Cypher and draws what it returns,
  and the same page in a browser without a server, as WebAssembly.
- [In another project](library.md): the library fetched by another CMake project.
- [On a phone](phone.md): an Android app whose data lives in the library.

## Running it

- [Deploying](deploying.md): the UI on one server, behind Caddy.
- [Testing](testing.md): the tests, and how much of the code they cover.
- [Debugging](debugging.md): GDB in Docker, on `sg serve` while it runs, and LLDB on a Mac.
- [Benchmarks](benchmarks.md): the generated social graph, and what the early episodes measured.

The [decisions](decisions/README.md) say why smollerGraph is built the way it is, and the
[API reference](api/index.md) has the library's classes and functions, from the comments in its headers. The
[explorer](https://nenuadrian.github.io/smollerGraph/explorer/) runs in your browser, and the
[coverage report](https://nenuadrian.github.io/smollerGraph/coverage/) has what the tests run, episode by episode.

Questions and ideas are welcome on [Discord](https://discord.gg/76QJPm5XfZ).
