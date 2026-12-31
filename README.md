# smollerGraph

A small graph database, built from scratch in C++ on the YouTube series
[Building smollerGraph](https://smollergraph.github.io/episodes/). Each step of each episode is a tag
in this repository, so you can check out the code at any point in a video.

<p align="center">
  <a href="https://smollergraph.github.io/downloads/">Download</a> ·
  <a href="https://smollergraph.github.io/explorer/">Try it in your browser</a> ·
  <a href="https://smollergraph.github.io/building/">Build locally</a> ·
  <a href="docs/decisions/README.md">Read the decisions</a> ·
  <a href="CONTRIBUTING.md">Contribute</a> ·
  <a href="https://www.youtube.com/playlist?list=PLXdS55uOLqMw">Watch the series</a> ·
  <a href="https://smollergraph.github.io/">Documentation</a>
</p>

<div align="center">
  <a href="https://www.youtube.com/playlist?list=PLXdS55uOLqMw"><img src="https://img.shields.io/badge/YouTube-watch%20the%20series-FF0000?logo=youtube&amp;logoColor=white" alt="YouTube"></a>
  <a href="https://discord.gg/76QJPm5XfZ"><img src="https://img.shields.io/badge/Discord-join%20the%20chat-5865F2?logo=discord&amp;logoColor=white" alt="Join the chat on Discord"></a>
  <a href="https://github.com/smollerGraph/smollerGraph/actions/workflows/ci.yml"><img src="https://github.com/smollerGraph/smollerGraph/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://smollergraph.github.io/coverage/"><img src="https://smollergraph.github.io/coverage/badge.svg" alt="Coverage"></a>
</div>

It keeps a graph in a folder of fixed-size records, in pages of 4 KiB that a buffer pool keeps in
memory, with a B+ tree that finds a node by its name, and each node's and relationship's properties
in a chain of records of their own. Labels and relationship types are tokens, numbers kept in place
of their names, as in Neo4j, and each relationship is in two chains, one of the relationships that
start at a node and one of those that end at it, so they can be followed either way. It loads facts
written as Cypher patterns, one a line, with a label after a colon and properties in braces, such as
`(Rabbit:Animal {legs: 4})`, walks relationships of one type from a node, and draws the graph in a
browser.

## Contents

- [Get started](#get-started)
- [Architecture](#architecture)
- [Documentation](#documentation)
- [Decisions](#decisions)
- [Contributing](#contributing)
- [Licence](#licence)

## Get started

A coding agent can take you through it, whether you want to try it, use it in a project or contribute, once you
give it this prompt.

```text
Set up smollerGraph with me from https://github.com/smollerGraph/smollerGraph
and read skills/smollergraph/SKILL.md first.
```

A release has `sg` for Linux, macOS and Windows, with the UI's page and the sample graphs, on
[the releases page](https://github.com/smollerGraph/smollerGraph/releases/latest):

```bash
tar xzf smollergraph-0.24.0-linux-x86_64.tar.gz
cd smollergraph-0.24.0-linux-x86_64
./sg load wikidata.sg data/wikidata.txt
./sg serve wikidata.sg 8474     # then open http://localhost:8474
```

With Docker, the image serves the mammals and birds from Wikidata, which are already loaded in it.

```bash
docker run --rm -p 8474:8474 ghcr.io/smollergraph/smollergraph     # then open http://localhost:8474
```

Or build it, with CMake 3.28 or newer, Ninja and a C++20 compiler:

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/sg load animals.sg examples/data/animals.txt
./build/sg query animals.sg "MATCH (a {name: 'Red fox'})-[:EATS*2]->(c) RETURN c.name"
```

## Architecture

Four programs use the library, namely `sg` with its commands, `sg serve`, the browser build and a project that
fetches smollerGraph with CMake. A query is parsed, planned and run on the `Graph`, which keeps its nodes,
relationships and properties in files of fixed-size records, with a B+ tree that finds a node by its name. Reads and
writes of those files go through a buffer pool of 4 KiB pages.

<p align="center">
  <img src="docs/architecture.svg" alt="The programs, the library's parts from the API down to the pager, and the graph's files" width="884">
</p>

The diagram is written in Graphviz, in [docs/architecture.dot](docs/architecture.dot), with the command that renders
it at the top of the file.

## Documentation

The docs, at [smollergraph.github.io](https://smollergraph.github.io/), have the rest, with the API reference from
the comments in the headers.

| Page | What it has |
|---|---|
| [How it works](https://smollergraph.github.io/how-it-works/) | How a graph is kept on disk and what a query goes through |
| [Downloads](https://smollergraph.github.io/downloads/) | Each release's archives, their checksums and where they were built, and the Docker image |
| [Building and running](https://smollergraph.github.io/building/) | `sg`'s commands, to load, walk, find paths, give nodes embeddings, export and answer Cypher, and the build in Docker |
| [Query the animals with Cypher](https://smollergraph.github.io/cypher/) | Follow the food chain from the red fox to wheat, with the rows each query returns |
| [The sample graphs](https://smollergraph.github.io/sample-graphs/) | Mammals and birds from Wikidata, a made-up company's Active Directory and a three-way clothing swap on campus |
| [The UI and the explorer](https://smollergraph.github.io/ui/) | The page `sg serve` serves, and the same page as WebAssembly, without a server |
| [In another project](https://smollergraph.github.io/library/) | The library fetched by another CMake project |
| [On a phone](https://smollergraph.github.io/phone/) | An Android app whose data lives in the library |
| [Deploying](https://smollergraph.github.io/deploying/) | The UI on one server, behind Caddy |
| [Testing](https://smollergraph.github.io/testing/) | The tests, and how much of the code they cover |
| [Debugging](https://smollergraph.github.io/debugging/) | GDB in Docker, on `sg serve` while it runs, and LLDB on a Mac |
| [Benchmarks](https://smollergraph.github.io/benchmarks/) | The generated social graph, and what the early episodes measured |
| [API reference](https://smollergraph.github.io/api/) | The library's classes and functions, by part |

## Decisions

Why smollerGraph is built the way it is, a short record for each choice that would be costly to
undo, with what else was weighed and what it costs, is in
[docs/decisions](docs/decisions/README.md), with how to propose one. The docs publish them too.

## Contributing

Pull requests are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) lists where to find a small task, how to
build and test the code, and which files a query goes through.

### Contributors

- [4onv](https://github.com/4onv), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3A4onv)
- [facelessdevhack](https://github.com/facelessdevhack), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3Afacelessdevhack)
- [GodBoii](https://github.com/GodBoii), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3AGodBoii)
- [Hassantech-hub](https://github.com/Hassantech-hub), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3AHassantech-hub)
- [mbahnasi](https://github.com/mbahnasi), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3Ambahnasi)
- [nenuadrian](https://github.com/nenuadrian), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3Anenuadrian)
- [Pybsama](https://github.com/Pybsama), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3APybsama)
- [sarthakshetty94](https://github.com/sarthakshetty94), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3Asarthakshetty94)
- [zzylos](https://github.com/zzylos), [pull requests](https://github.com/smollerGraph/smollerGraph/pulls?q=is%3Apr+author%3Azzylos)

## Licence

MIT, see [LICENSE](LICENSE).
