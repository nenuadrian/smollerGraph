# smollerGraph

A small graph database, built from scratch in C++ on the YouTube series
[Building smollerGraph](https://smollergraph.nenuadrian.com). Each step of each episode is a tag
in this repository, so you can check out the code at any point in a video.

<p align="center">
  <a href="#downloads">Download</a> ·
  <a href="https://nenuadrian.github.io/smollerGraph/explorer/">Try it in your browser</a> ·
  <a href="#building-and-running">Build locally</a> ·
  <a href="docs/decisions/README.md">Read the decisions</a> ·
  <a href="https://www.youtube.com/playlist?list=PLXdS55uOLqMw">Watch the series</a> ·
  <a href="https://smollergraph.nenuadrian.com">Website</a> ·
  <a href="https://nenuadrian.github.io/smollerGraph/">Documentation</a>
</p>

<div align="center">
  <a href="https://www.youtube.com/playlist?list=PLXdS55uOLqMw"><img src="https://img.shields.io/badge/YouTube-watch%20the%20series-FF0000?logo=youtube&amp;logoColor=white" alt="YouTube"></a>
  <a href="https://github.com/nenuadrian/smollergraph/actions/workflows/ci.yml"><img src="https://github.com/nenuadrian/smollergraph/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
  <a href="https://nenuadrian.github.io/smollerGraph/coverage/"><img src="https://nenuadrian.github.io/smollerGraph/coverage/badge.svg" alt="Coverage"></a>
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

- [Downloads](#downloads)
- [Building and running](#building-and-running), with the facts of
  [mammals and birds from Wikidata](#mammals-and-birds-from-wikidata) and of
  [a company's Active Directory](#a-companys-active-directory)
- [The UI](#the-ui), and the explorer [in a browser](#in-a-browser)
- [In another project](#in-another-project) and [on a phone](#on-a-phone)
- [Deploying](#deploying)
- [Testing](#testing), with [coverage](#coverage)
- [Debugging](#debugging), with [GDB in Docker](#gdb-in-docker),
  [attaching to sg serve](#attaching-to-sg-serve), [some commands](#some-commands) and
  [LLDB on a Mac](#lldb-on-a-mac)
- [API docs](#api-docs) and [decisions](#decisions)
- [Benchmarks](#benchmarks)
- [With Docker](#with-docker)
- [Licence](#licence)

## Downloads

Each release, from 0.21.0 on, has `sg` built for Linux, macOS and Windows, and the explorer, on
[the releases page](https://github.com/nenuadrian/smollerGraph/releases/latest):

| File | For |
|---|---|
| `smollergraph-0.24.0-linux-x86_64.tar.gz` | Linux on Intel and AMD processors: Ubuntu 22.04, Debian 12, Fedora 41, Rocky Linux 9, Amazon Linux 2023 or newer |
| `smollergraph-0.24.0-linux-aarch64.tar.gz` | Linux on Arm processors, the same systems |
| `smollergraph-0.24.0-macos-universal.zip` | macOS 13 or newer, on Apple's processors or Intel's |
| `smollergraph-0.24.0-windows-x64.zip` | Windows 10 or 11, 64-bit |
| `smollergraph-0.24.0-web.zip` | The explorer, for any web server to serve |

Each archive of `sg` has the program, the UI's page in `ui` beside it, and the facts in `data`:

```bash
tar xzf smollergraph-0.24.0-linux-x86_64.tar.gz
cd smollergraph-0.24.0-linux-x86_64
./sg load wikidata.sg data/wikidata.txt
./sg serve wikidata.sg 8474
```

On Windows, it's `sg.exe` in the same commands. `sg` isn't signed with an Apple Developer ID, so
macOS won't open a copy downloaded with a browser until you allow it in System Settings, under
Privacy & Security, or `xattr -d com.apple.quarantine sg` takes the download's mark off it.

`SHA256SUMS` has each archive's checksum, and GitHub's attestation says which workflow built it,
from which commit:

```bash
sha256sum --check --ignore-missing SHA256SUMS     # shasum -a 256 on macOS
gh attestation verify smollergraph-0.24.0-linux-x86_64.tar.gz --repo nenuadrian/smollerGraph
```

A version's tag, pushed here, makes the release: `.github/workflows/release.yml` builds each
archive on GitHub's runner for its system, runs the tests there, and uploads them with their
checksums. The Linux and web archives build in Docker too, as `docker build --target linux-package
--output dist .` and `--target web-package`.

## Building and running

You need CMake 3.28 or newer, Ninja and a C++20 compiler.

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/sg load animals.sg examples/data/animals.txt
./build/sg walk animals.sg "Red fox" EATS 2
./build/sg path animals.sg "Tawny owl" Rabbit EATS
./build/sg path friends.sg "Person 1" "Person 2" KNOWS weight
./build/sg query animals.sg "MATCH (a {name: 'Red fox'})-[:EATS*2]->(c) RETURN c.name"
```

`sg path` finds a shortest path between two nodes, along relationships of one type followed either
way, with a breadth-first search from both ends, which meet in the middle, and says how many nodes
it reached and how many pages it read. Given a property's key, such as `weight`, it finds a cheapest
path instead, whose weights add up to the least, with Dijkstra's algorithm, from both ends too.

`sg embed` gives each node an embedding, a vector of 256 numbers that stands for where it is in the
graph, with FastRP, as Neo4j's Graph Data Science library computes them: a sparse random vector for
each node, then rounds in which a node's vector becomes the sum of its neighbours' vectors. It keeps
them in the graph's folder, a kibibyte for each node, and `sg similar` prints the nodes whose
embeddings point most nearly the same way as a node's, by their cosine:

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

`sg query` answers a small subset of [Cypher](https://opencypher.org): a pattern of nodes, with a
label and properties to match, joined by relationships of a type, or of any of a few with bars
between them, `-[:EATS|LIVES_IN]->`, that go right, `-[:EATS]->`,
left, `<-[:EATS]-`, or either way, `-[:EATS]-`, for one hop or `*N`, then an optional `WHERE` of
comparisons joined by `AND`, such as `b.weight_g < 1000`, and `RETURN [DISTINCT]` properties of its
variables. `MATCH p = shortestPath((a {name: 'Red fox'})-[:PARENT_TAXON*]-(b {name: 'Lion'}))`
finds a shortest path between two nodes, which `RETURN p` returns, and `length(p)` its length.
`MATCH p = (a {name: 'Person 1'})-[:KNOWS* WSHORTEST(weight)]-(b {name: 'Person 2'})`, as Kùzu
writes it, finds a cheapest path, and `cost(p)` returns what its weights add up to. The plan starts from the node that's cheapest to
find, by its name in the index, then by its label, and expands from it both ways along the pattern,
or for a shortest path, finds both its ends, and `EXPLAIN` in front shows it.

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

## The UI

`sg serve` serves a graph over HTTP, with a page that runs Cypher queries and draws what they
return on a canvas, a path as its nodes and the relationships between them, laid out by [D3](https://d3js.org)'s force simulation, up to 500 nodes at a
time, with the rows in a table, the plan, and what the query cost on the server. A search finds a
node by its name, clicking a node shows its record as it's kept on disk, with its chain of
properties and its chains of relationships out and in, and double-clicking it draws the nodes at
the other end of both. Its second button draws the ten nodes whose embeddings are most like its, each
at a distance that grows as their cosine falls:

```bash
./build/sg serve wikidata.sg 8474
```

Then open http://localhost:8474. Or, with Docker, `docker compose up` loads the mammals and birds,
gives them their embeddings and serves them there, and `docker compose -f compose.yaml -f compose.friends.yaml up` serves the
friends from the benchmarks, with their weights, which the page draws on each relationship.

## In a browser

The UI also runs in a browser on its own, without a server. Built with
[Emscripten](https://emscripten.org) (`brew install emscripten`), the library is WebAssembly, and the
page builds the graph of mammals and birds, with their embeddings, from the Wikidata facts each time
it opens, in its own memory, and keeps nothing:

```bash
emcmake cmake -S . -B build-web -G Ninja
cmake --build build-web
ctest --test-dir build-web
python3 -m http.server -d build-web/explorer 8475
```

Then open http://localhost:8475, or http://localhost:8475/?graph=company for the made-up company's
Active Directory, which opens on its attack paths. CI publishes it with the API docs, at
[nenuadrian.github.io/smollerGraph/explorer](https://nenuadrian.github.io/smollerGraph/explorer/)
and [the company's](https://nenuadrian.github.io/smollerGraph/explorer/?graph=company).

## In another project

smollerGraph is a library too, which another CMake project can fetch, as it would fetch Abseil, and
link. Fetched that way, it adds the library alone, with Abseil, and leaves the build type and the
C++ standard to the project, which needs C++20 or newer. `-DSMOLLERGRAPH_SG=ON` adds `sg` too, and
cpp-httplib for `sg serve`, which that project builds by naming it. Each release has a tag,
`v0.24.0` for episode 24:

```cmake
include(FetchContent)
FetchContent_Declare(
  smollergraph
  URL https://github.com/nenuadrian/smollerGraph/archive/refs/tags/v0.24.0.tar.gz
)
FetchContent_MakeAvailable(smollergraph)
target_link_libraries(your_target PRIVATE smollergraph::smollergraph)
```

The headers are in `include/smollergraph`, and `Execute` runs a query in one call:

```cpp
#include "smollergraph/facts.h"
#include "smollergraph/graph.h"
#include "smollergraph/plan.h"

smollergraph::Graph graph;  // in temporary files, which go with it
std::istringstream facts("(Red fox)-[:EATS]->(Rabbit)\n");
absl::Status loaded = smollergraph::LoadFacts(facts, graph);
absl::StatusOr<smollergraph::Result> result = smollergraph::Execute(
    graph, "MATCH (a {name: 'Red fox'})-[:EATS]->(b) RETURN b.name");
```

smollerGraph declares Abseil as `abseil`, so a project that declares it first shares its copy.
`tests/consumer` is a project like that, which CI builds on each change, on the code in hand, with
`-DFETCHCONTENT_SOURCE_DIR_SMOLLERGRAPH` pointing at the checkout.

## On a phone

An app on a phone can keep its data in smollerGraph the way most apps keep theirs in SQLite: the
library runs in the app's own process, the graph is a folder in the app's own files, and there's no
server. `examples/android-friends` is an Android app like that, Friends, a list of Elena's friends
with the people she might know above it, the friends of her friends, with the most friends in common
first.

It fetches the library at a version, as any other project does, builds it with the Android NDK into
`libfriends.so`, beside a thin layer that Java calls through JNI, and makes the APK with the SDK's
own tools, from CMake, without Gradle. [Its README](examples/android-friends/README.md) says what it
needs, how to build it and run it on a phone or the emulator, and how to copy its graph off the phone
for `sg`. In short, with the SDK in `ANDROID_HOME` and the NDK in `ANDROID_NDK_HOME`:

```bash
cd examples/android-friends
cmake --preset android
cmake --build --preset android --target run     # builds the APK, installs it with adb, and opens it
```

CI builds the app on each change, with the SDK and the NDK that GitHub's Ubuntu runners have.

## Deploying

`deploy.sh` copies the committed code to a server over SSH, and builds and runs it there with
Docker Compose. Caddy, in a container of its own, serves the page's files on port 8474 and passes
`/api/` requests on to `sg serve`, which isn't published:

```bash
./deploy.sh debian@203.0.113.7
```

The server needs Docker, with Compose. The UI answers anyone who can reach the port, and it reads
the graph, so there's nothing to change through it.

## Testing

```bash
ctest --test-dir build --output-on-failure
```

The library's tests and `sg serve`'s are GoogleTest's. `sg`'s own run it as a person would, through
`tests/sg_test.cmake`, and check what it prints and the code it exits with, on a graph of the
animals that the first of them loads into the build folder.

### Coverage

Which of our lines and branches the tests run, measured with Clang's source-based coverage, in
Docker with Clang 18, or on your machine with Clang, which a Mac has with Xcode.

```bash
docker build --target coverage --output coverage .
# or
tools/coverage.sh && python3 tools/coverage_report.py coverage
open coverage/index.html
```

`coverage/index.html` has the totals, the lines covered at the end of each episode, and a bar for
each file, which links to llvm-cov's page for it, with the times the tests ran each line. CI
publishes it with the API docs, at
[nenuadrian.github.io/smollerGraph/coverage](https://nenuadrian.github.io/smollerGraph/coverage/).
Each episode's numbers are in `docs/coverage/history.csv`, which `tools/coverage_history.sh`
measured, each episode's code built as it was. A release adds its own row.

## Debugging

A debugger stops a program while it runs, at a line or when a value changes, and shows its calls,
its variables and its memory. It needs a build without optimizations, which keeps each line where
it's written and each variable in its place, and with the debug information that maps the program
back to the code. The `debug` preset builds one in `build-debug`.

```bash
cmake --preset debug
cmake --build --preset debug
```

### GDB, in Docker

GDB runs on Linux, and not on a Mac with Apple silicon, so the Dockerfile's `debug` stage has it,
with the debug build and the animals loaded into `animals.sg`.

```bash
docker build --target debug -t smollergraph-debug .
docker run --rm -it --cap-add=SYS_PTRACE smollergraph-debug
gdb -q --args ./build-debug/sg query animals.sg "MATCH (a:Animal)-[:EATS]->(b {name: 'Field mouse'}) RETURN a.name"
```

`tools/gdb/smollergraph.py` has GDB's printers for our types. A plan prints as `EXPLAIN` shows it, a
token as the lexer made it, a node's, a relationship's or a property's record with the ids it links
to, and a buffer pool's frame by the page it holds. The file loads libstdc++'s printers too, for
`std::string`, `std::vector` and the rest, as GDB loads them with the shared library, and on Linux
sg carries its own copy of the library. `print/r` prints a value's fields, without the printers.

The `.gdbinit` at the top of the repository loads the file when GDB starts in that folder, once a
line in `~/.config/gdb/gdbinit` allows it, as the image's does.

```
add-auto-load-safe-path /path/to/smollerGraph/.gdbinit
```

Where CMake finds GDB, as in the debug stage, the `gdb.` tests run sg under GDB and check what the
printers print, and CI builds that stage, so a field renamed in a record fails a test there.

### Attaching to sg serve

`compose.debug.yaml` serves the debug build in Compose, behind the same Caddy, so the explorer at
http://localhost:8474 asks a server that GDB can attach to. GDB stops each of the server's threads
when it attaches and at each breakpoint, and the page waits for its answer until GDB lets sg go on,
or detaches.

```bash
docker compose -f compose.yaml -f compose.debug.yaml up -d --build
docker compose exec sg bash
gdb -q -p $(pidof sg)
```

Attaching needs `SYS_PTRACE` where the kernel restricts it, as Ubuntu's does and Docker Desktop's
doesn't, and the file gives it to sg's container. When sg stops on a signal, as when it can't read a
page, the kernel writes a core file of it, wherever its `core_pattern` says, which on Docker Desktop
is `core` in sg's folder, `/src`. `gdb build-debug/sg core` opens it, at the moment sg stopped. `ls`
says a core file of `sg serve` is about 500 MB long, as each buffer pool reserves room for 16,384
frames when it's made. The room it never wrote to is left out, as holes in the file, so the core
takes a few megabytes of the disk, which `du -h core` shows.

### Some commands

| To | In GDB |
|---|---|
| Stop where a function starts | `break PlanQuery` |
| Stop there for one node | `break Graph::FindProperty if node == 2` |
| Show the calls that led here | `bt` |
| Look at another call | `frame 2` |
| Print a variable, or a type | `print plan`, `ptype Token` |
| Run to the end of this function, and print what it returns | `finish` |
| Stop when a value changes | `watch -l frame.dirty` |
| Run commands each time it stops there | `commands`, then `end` |
| Print, and carry on | `dprintf Pager::Read,"page %u\n",id` |
| Attach to a program that's running | `gdb -p $(pidof sg)` |
| Open a core file | `gdb build-debug/sg core` |

### LLDB on a Mac

LLDB, which comes with Xcode's command line tools, debugs the Mac's own build, which the debug
preset makes there too, with the same commands under other names. Our printers are GDB's, so LLDB
prints our types by their fields.

## API docs

The comments in the headers are the API docs. With [Doxygen](https://www.doxygen.nl) installed
(`brew install doxygen graphviz`, or `apt install doxygen graphviz`), the `docs` target writes them
to `build/docs/html`:

```bash
cmake --build build --target docs
open build/docs/html/index.html
```

CI publishes them at [nenuadrian.github.io/smollerGraph](https://nenuadrian.github.io/smollerGraph/),
from each push to the public repository's main, and their menu links the coverage report.

Doxygen reads comments written its own ways, such as with three slashes, and ours start with two,
as Google's style guide writes them, so the build passes each header through a filter that gives
them their third.

## Decisions

Why smollerGraph is built the way it is, a short record for each choice that would be costly to
undo, with what else was weighed and what it costs, is in
[docs/decisions](docs/decisions/README.md), with how to propose one. The API docs publish them
too.

## Benchmarks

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
and Kùzu, as [decision 18](docs/decisions/0018-vanilla-versions-not-races.md) says, so
`compare.py` and `sg bench` are as episode 11 left them.

`tools/bench/ui.py` measures how many frames a second Chromium paints while the page's layout moves
a made-up graph, from 500 nodes to 20,000, drawn with SVG, drawn on a canvas, and not drawn at all,
with `sg serve` serving `ui/bench.html`, and writes them to `tools/bench/ui.json`. It opens a
window, as Chromium paints a canvas in software without one:

```bash
./build/sg serve animals.sg 8474 &
uv run --with playwright==1.64.0 python tools/bench/ui.py
```

## With Docker

The same build and tests on a clean Ubuntu, as CI runs them on each push:

```bash
docker build --target test .
```

And the API docs, with the explorer in `explorer/` and the coverage report in `coverage/`, as CI
publishes them, written to `site/`:

```bash
docker build --target docs --output site .
```

## Licence

MIT, see [LICENSE](LICENSE).
