# Contributing to smollerGraph

Thanks for having a look! I (Adrian) build smollerGraph on a YouTube series, and I'd like other people
to build it with me. The whole database is about 4,000 lines of C++, small enough to read in an
evening, which makes it a good place to see how a graph database works from the inside.

## Find something to do

- The issues labeled
  [good first issue](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22)
  are small, name the files to change and say when the work is done. I keep them for contributors.
- Those labeled
  [help wanted](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22help+wanted%22)
  have a choice to make before the code, which we can talk through on the issue.
- A comment on the issue that you're taking it keeps two people from writing the same change.
- For an idea that isn't in the list, open an issue first. A fix for a bug or a typo can go straight
  to a pull request.
- For a question, join us on [Discord](https://discord.gg/76QJPm5XfZ).

More labels say what a task takes.

| Label | What to expect |
|---|---|
| [no compiler needed](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22no+compiler+needed%22) | Text, a script or the page, with the `sg` of a release |
| [intermediate](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22intermediate%22) | Several files in one or two parts of the database |
| [advanced](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22advanced%22) | A design to agree on first, or a task that goes deep into one part |
| [full stack](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22full+stack%22) | A feature that goes from the parser and the plan to the JSON and the page |
| [accessibility](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22accessibility%22) | Makes the page easier to use for people with a disability |

A new sample graph takes a text editor and the `sg` from
[the latest release](https://github.com/smollerGraph/smollerGraph/releases/latest), without a compiler.

## Build it and run the tests

You need CMake 3.28 or newer, Ninja and a C++20 compiler. The first configure downloads Abseil and
GoogleTest.

```bash
git clone https://github.com/smollerGraph/smollerGraph.git
cd smollerGraph
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
./build/sg load animals.sg examples/data/animals.txt
./build/sg query animals.sg "MATCH (a {name: 'Red fox'})-[:EATS]->(b) RETURN b.name"
```

## Where a query goes

Most changes to the query language touch these files in this order, with a test in `tests/` beside
the ones that are there.

| Step | Files | What it does |
|---|---|---|
| `Lex` | `src/lexer.cc` | Splits the text into tokens |
| `Parse` | `src/parser.cc`, `include/smollergraph/parser.h` | Reads the tokens into a `Query`, with a function for each part of the grammar |
| `PlanQuery` | `src/plan.cc` | Turns the `Query` into steps, which `EXPLAIN` prints |
| `Run` | `src/plan.cc`, `src/query.cc` | Runs the steps on a `Graph` and returns the rows, with the walks and the path searches in `query.cc` |
| `Graph` | `src/graph.cc` | Keeps the nodes, relationships and properties in records on disk |

The [decision records](docs/decisions/README.md) say why it is built this way. A change that would be
costly to undo, such as one to the files on disk, needs a new record, and that page explains how to
propose one.

## Open the pull request

- Push your branch to your fork and open the pull request against `main`, with one change in it.
- You don't need to ask for a review, since GitHub requests mine when you open the pull request.
- CI builds the project and runs the tests, the style checks and clang-tidy. GitHub holds it on your
  first pull request until I approve it. These two do most of the same on your machine, with Docker.

  ```bash
  docker build --target test .
  docker build --target lint .
  ```

- The code follows [Google's C++ style](https://google.github.io/styleguide/cppguide.html), with errors
  as `absl::Status`.
- A change in what a query or a command does also goes into `docs/`, on the page that describes it.
- The tags of an episode stay as they were in the video, while your change goes on `main` after them.
- The code is under the [MIT license](LICENSE), and your contribution goes out under it too.

Questions are welcome on the issue that you're working on, including the ones that feel too small to
ask.
