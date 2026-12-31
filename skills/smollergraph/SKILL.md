---
name: smollergraph
description: Try smollerGraph, load a graph and query it with Cypher, use the library in a C++ project, or change it and send a pull request. Use when someone wants to download, build, query, embed or contribute to smollerGraph, the small graph database in C++ at github.com/smollerGraph/smollerGraph.
---

# smollerGraph

smollerGraph is a small graph database being built from scratch in C++20, to learn how one works inside. This guide
takes a person who is new to it to one of three places. If they haven't said which one they want, ask them first.

| They want to | Follow |
|---|---|
| Try it, with a sample graph or their own | [Try it](#try-it) |
| Use it in a C++ project | [Use the library](#use-the-library) |
| Change it | [Contribute](#contribute) |

The links lead to files of the repository. Without a clone, read them at
`https://raw.githubusercontent.com/smollerGraph/smollerGraph/main/<path>`. The docs have the commands and stay up to date
with the code, which is why this guide links to them in place of a copy.

## Working with the person

- Ask before you install a package, run something with `sudo`, or write outside of the folder you work in.
- Ask before you post on GitHub in their name, which includes a comment, a fork, an issue and a pull request.
- Report what you saw a command print. A build that ran without its tests is a build, and you say that the tests
  are still to run.
- Be plain about what it is. smollerGraph is for learning, answers a part of Cypher, and suits graphs that fit on one
  machine. Someone who needs a database for production is better served by an established one, such as Neo4j.

## Try it

The quickest way is [the explorer](https://smollergraph.github.io/explorer/), which runs in a browser with
the mammals and birds from Wikidata.

With Docker, this serves the same graph at http://localhost:8474.

```bash
docker run --rm -p 8474:8474 ghcr.io/smollergraph/smollergraph
```

The download has `sg` for Linux, macOS and Windows. [Downloads](../../docs/downloads.md) lists the archives, how to
check them and what macOS asks the first time. Find the newest version on
[the page of the latest release](https://github.com/smollerGraph/smollerGraph/releases/latest), since the versions in the
docs are examples. From the folder of the archive, this loads a graph and asks it something.

```bash
./sg load animals.sg data/animals.txt
./sg query animals.sg "MATCH (a {name: 'Red fox'})-[:EATS]->(b) RETURN b.name"
./sg serve animals.sg 8474
```

The query prints what the red fox eats, Rabbit and Field mouse among them. `sg serve` keeps running, with the page at
http://localhost:8474. Start it in the background, tell the person how to stop it, and stop it when they are done.

For a graph of their own, write a facts file, with one fact a line, such as `(Ada:Person {born: 1815})` or
`(Ada)-[:WROTE]->(Note G)`. [The facts file](../../docs/sample-graphs.md#the-facts-file) has the format and its limits,
and [Building and running](../../docs/building.md) has the Cypher that `sg query` answers. Load into a new folder after a
change to the facts or a failed load, because loading a fact a second time adds its relationship again.

## Use the library

[In another project](../../docs/library.md) has the CMake lines that fetch the library and a first program in C++. Take
the tag from the newest release. `tests/consumer` is a whole project that does it, which you can copy. The library is in
place once their target builds and prints the row of a query.

## Contribute

1. Clone the repository, and read [AGENTS.md](../../AGENTS.md) and [CONTRIBUTING.md](../../CONTRIBUTING.md).
   `AGENTS.md` has the commands, the rules of the code and its known pitfalls.
2. Ask what they would like to change. Without an idea, list
   [the open tasks for a start](https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22),
   look at the comments and at [the open pull requests](https://github.com/smollerGraph/smollerGraph/pulls) to see which
   ones are taken, and offer two or three that fit what they know.
3. Once they pick one, offer to say so in a comment on the issue. An idea without an issue gets one first.
4. Make the change on a branch from `main`, in one of two ways.
   - A new sample graph is a facts file in `examples/data/`, with its section in
     [The sample graphs](../../docs/sample-graphs.md). It takes the download and a text editor. Load it and run a query
     on it in place of the build and the tests.
   - A change to the code takes CMake, Ninja and a C++20 compiler. Build it and run the tests before the first change,
     to know that they pass on this machine. It comes with a test, and with the page of the docs that describes it.
5. Go through the change with the person. They know it and can answer questions about it before it goes to review.
6. Run all the tests, and the lint stage when the machine has Docker. Without Docker, say in the pull request that the
   style check is left to CI.
7. Fork the repository, push the branch to the fork, show the person the text of the pull request, and open it once they
   agree. It is done when the pull request is open. CI starts after a maintainer approves it, which can take a while.
