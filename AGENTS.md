# Guide for coding agents

smollerGraph is a small graph database in C++20. The library keeps a graph in files of fixed-size records and answers
a subset of Cypher, and `sg` is the program on top of it, with a page that draws the graph in a browser.

This page has the commands, the rules of the codebase and the known pitfalls. The full guides are in
[docs/](docs/index.md), and [CONTRIBUTING.md](CONTRIBUTING.md) goes from an issue to a pull request.
[skills/smollergraph/SKILL.md](skills/smollergraph/SKILL.md) is for helping a person who is new to try it, use it in a
project or contribute.

## Build, test and check

```bash
cmake -S . -B build -G Ninja                # configures build/ and downloads the libraries
cmake --build build
ctest --test-dir build -R PlanTest          # the tests with PlanTest in their name
ctest --test-dir build --output-on-failure  # all tests
docker build --target lint .                # clang-format 19 and cpplint, as in CI
docker build --target test .                # the build and the tests, as in CI
docker build --target tidy .                # clang-tidy 18, as in CI
docker build --target docs-site .           # the docs, which fail on a broken link
```

- Run the tests that a change touches while working on it, then all tests and the lint stage once before the pull
  request.
- CI also builds `tests/consumer`, a project that fetches the library, runs the tests of the GDB printers (the
  `debug` stage), and builds the Android app in `examples/android-friends`.

Load a graph to try a change on, and put `EXPLAIN` in front of a query to see the plan.

```bash
./build/sg load animals.sg examples/data/animals.txt
./build/sg query animals.sg "MATCH (a {name: 'Red fox'})-[:EATS]->(b) RETURN b.name"
./build/sg serve animals.sg 8474            # the page, at http://localhost:8474
```

## Where to start

| Change | Code | Guide |
|---|---|---|
| The syntax of a query | `src/lexer.cc`, then `src/parser.cc` | [Where a query goes](CONTRIBUTING.md#where-a-query-goes) |
| How a query is planned and run | `src/plan.cc`, with the walks and the path searches in `src/query.cc` | [Building and running](docs/building.md) |
| What is kept on disk | `src/graph.cc`, `src/name_index.cc`, `src/token_store.cc` | [Record 7](docs/decisions/0007-fixed-size-records-in-pages-of-4-kib.md), [record 15](docs/decisions/0015-properties-in-chains-of-records.md) |
| Pages and their cache | `src/pager.cc`, `src/buffer_pool.cc` | [Record 11](docs/decisions/0011-a-buffer-pool-of-our-own.md) |
| The format of a facts file | `src/facts.cc` | [The facts file](docs/sample-graphs.md#the-facts-file) |
| A command of `sg` | `src/main.cc` | [Building and running](docs/building.md) |
| The server and the JSON | `src/server.cc`, `src/api.cc` | [The UI](docs/ui.md) |
| The page | `ui/`, with `src/web.cc` for the build that runs in a browser | [The UI](docs/ui.md) |

## Architecture

- The library is `include/smollergraph/` with most of `src/`. `main.cc` and `server.cc` belong to `sg`, and `web.cc` to
  the browser build. The library links Abseil alone, which keeps it small for a project that fetches it.
- Errors are `absl::Status` and `absl::StatusOr` ([record 9](docs/decisions/0009-errors-as-absl-status.md)).
- `NodeRecord`, `RelationshipRecord` and `PropertyRecord` are the layout of the files, and the files carry no version.
  A change to one makes the graphs that people have loaded unreadable, and needs a decision record.
- `sg serve` reads on several threads and writes on none.
- Cypher follows the syntax and the meaning that Neo4j gives it. Where Neo4j has no syntax for something, as for
  weighted paths, it follows Kùzu.
- smollerGraph is a plain version of what larger databases do, for learning how they work. A race against them isn't a
  goal ([record 18](docs/decisions/0018-vanilla-versions-not-races.md)). The cost of a query inside smollerGraph, such
  as the pages it reads, is worth reporting.
- A choice that is costly to reverse gets a [decision record](docs/decisions/README.md). Read the existing ones before
  proposing another storage layout, library or query language.

## Code

- The style is Google's C++ style guide at 80 columns. `clang-format` covers the JavaScript in `ui/` and the Java of the
  Android app too.
- Comments say what a reader can't see in the code, such as a unit, a layout on disk or the reason for a choice.
- A change in behavior comes with a test in `tests/`, beside the ones for the same file.

## Known pitfalls

- A new `.cc` file goes on a list in `CMakeLists.txt`, for the library, for `sg` or for `smollergraph_tests`. A new file
  in `ui/` goes on the list that the browser build copies.
- The tests of the commands of `sg` are the `sg_test` lines in `CMakeLists.txt`, which compare the output with a regular
  expression. A change to what a command prints changes them.
- The plan tests compare the text of `EXPLAIN`, line by line.
- A name takes 47 bytes, a label or a relationship type 31, the key of a property 15, and the text 42. `sg load` refuses
  a fact with a longer one.
- Loading the same facts twice adds the relationships a second time. Load into a new folder for each try.
- `tools/gdb/smollergraph.py` reads the records and other classes by the names of their fields. Search it when renaming
  one.
- A new header in `include/smollergraph/` needs an area in `docs/theme/api.yml`, or the docs build fails.
- `examples/data/wikidata.txt` and `company.txt` are written by `tools/wikidata.py` and `tools/company.py`. Change the
  script and run it again.
- The browser build has no threads and no server, and the page builds the graph in memory each time it opens.

## Docs

- A change in what a query or a command does goes on the page for it in `docs/` in the same pull request.
- Pages are technical and in the present tense, with commands that a reader can run as they are.
- The website, https://smollergraph.github.io, is these docs. The content of the home page is the front matter of
  `docs/index.md`, the layout is `docs/theme/overrides/home.html`, and the look is `docs/assets/stylesheets/theme.css`,
  in a dark and a light palette. Look at a change to them in both, and at the width of a phone.
- `docs/theme/diagrams.py` draws the diagrams, and a box that links to a page or heading that is gone fails the build.

## Pull requests

- Branch from `main` and keep a pull request to one change.
- Say what changes and why, and which of the checks above you ran. Add `Closes #N` when it resolves an issue.
- The tags of the episodes, such as `ep024/end`, stay as they are.
- The version in `CMakeLists.txt` changes with a release.
