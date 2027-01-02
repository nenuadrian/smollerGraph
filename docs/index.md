---
template: home.html
title: smollerGraph, a graph database built from scratch in C++
description: Learn how a graph database works inside, from nodes and relationships on disk to a Cypher query that becomes a plan, in one being built from scratch in C++.
hide:
  - navigation
  - toc
pitch: ["A graph database,", "built from scratch in C++."]
badges:
  - label: Tests
    image: https://img.shields.io/github/actions/workflow/status/smollerGraph/smollerGraph/ci.yml?branch=main&label=tests&labelColor=0e1513&style=flat-square
    url: https://github.com/smollerGraph/smollerGraph/actions/workflows/ci.yml
  - label: Test coverage
    image: https://img.shields.io/endpoint?url=https%3A%2F%2Fsmollergraph.github.io%2Fcoverage%2Fbadge.json&labelColor=0e1513&style=flat-square
    url: https://smollergraph.github.io/coverage/
  - label: Latest release
    image: https://img.shields.io/github/v/release/smollerGraph/smollerGraph?label=release&labelColor=0e1513&color=c8f169&style=flat-square
    url: https://github.com/smollerGraph/smollerGraph/releases/latest
  - label: Discord
    image: https://img.shields.io/badge/join%20the%20chat-5865F2?logo=discord&logoColor=white&label=Discord&labelColor=0e1513&style=flat-square
    url: https://discord.gg/76QJPm5XfZ
  - label: GitHub stars
    image: https://img.shields.io/github/stars/smollerGraph/smollerGraph?logo=github&label=stars&labelColor=0e1513&color=c8f169&style=flat-square
    url: https://github.com/smollerGraph/smollerGraph
actions:
  - label: Try it in your browser
    url: https://smollergraph.github.io/explorer/
  - label: Get started
    page: building.md
  - label: Watch the series
    url: https://www.youtube.com/playlist?list=PLXdS55uOLqMw
# The panel under the buttons, a tab for each way to start, with a line to copy or an address to open.
start:
  - name: Agent
    copy: Set up smollerGraph with me from https://github.com/smollerGraph/smollerGraph and read skills/smollergraph/SKILL.md first.
    note: A coding agent that gets this helps you try the database, use the library or contribute.
    more: { label: What it follows, page: building.md, anchor: with-a-coding-agent }
  - name: Browser
    open: https://smollergraph.github.io/explorer/
    note: Cypher on the mammals and birds from Wikidata, as WebAssembly.
    more: { label: The UI and the explorer, page: ui.md }
  - name: Download
    open: https://github.com/smollerGraph/smollerGraph/releases/latest
    note: The command line program for Linux, macOS and Windows.
    more: { label: Which file to take, page: downloads.md }
  - name: Docker
    copy: docker run --rm -p 8474:8474 ghcr.io/smollergraph/smollergraph
    note: The graph of mammals and birds, on port 8474 of your machine.
    more: { label: With Docker, page: downloads.md, anchor: with-docker }
# Frames of the episodes, in docs/assets/screens, which scripts/screens.py in the series' repository takes.
screens:
  - { image: in-the-browser, episode: ep018-in-a-browser, caption: "The dog family, queried in the browser, with the whole database compiled to WebAssembly in the page" }
  - { image: lion-similar, episode: ep014-embeddings, caption: "The ten nodes most like the lion, by the cosines of their embeddings" }
  - { image: carnivores, episode: ep010-a-real-graph, caption: "The carnivores in the Wikidata graph, 454 nodes drawn on a canvas" }
  - { image: platypus-whale, episode: ep012-shortest-paths, caption: "The shortest path from the platypus to the blue whale, up the taxonomy to Mammalia and down again" }
  - { image: graph-class, episode: ep016-api-docs, caption: "The Graph class in the API docs of episode 16, which Doxygen makes from the headers' comments" }
  - { image: cat-family, episode: ep011-both-ways, caption: "The cat family's neighbours both ways, with the genera pointing in and Carnivora out" }
  - { image: friends-path, episode: ep013-cheapest-paths, caption: "The cheapest path between two people in the friends graph, with each friendship's weight" }
  - { image: decisions, episode: ep017-decision-records, caption: "The index of the decision records, published with the API docs" }
  - { image: fox-lion, episode: ep012-shortest-paths, caption: "The shortest path from the red fox to the lion, through Carnivora" }
  - { image: record, episode: ep004-drawing-the-graph, caption: "A walk from the red fox, and the fox's record, byte by byte, in the inspector" }
  - { image: carnivores-close, episode: ep010-a-real-graph, caption: "Closer in on the carnivores, round the order and the families in it" }
  - { image: whale-similar, episode: ep014-embeddings, caption: "The ten nodes most like the blue whale, with the genus close by and the rorqual family further out" }
  - { image: explain, episode: ep007-cypher-subset, caption: "EXPLAIN on the page, the plan for a two-hop Cypher query" }
  - { image: where, episode: ep009-properties, caption: "WHERE on a property, what eats something under a kilogram, and the red fox's properties" }
  - { image: include-graph, episode: ep016-api-docs, caption: "query.h in the API docs, with the files that include it" }
  - { image: first-drawing, episode: ep004-drawing-the-graph, caption: "The animals' graph, drawn in the browser with D3's force simulation" }
paths:
  - title: I want to try it
    summary: Ask a graph questions in Cypher, in your browser or on your machine.
    links:
      - label: Open the explorer
        url: https://smollergraph.github.io/explorer/
      - label: Find attack paths in a company
        url: https://smollergraph.github.io/explorer/?graph=company
      - label: Download sg
        page: downloads.md
      - label: See the sample graphs
        page: sample-graphs.md
      - label: Query the animals with Cypher
        page: cypher.md
  - title: I want to understand it
    summary: See how a graph is kept on disk and how a query is answered.
    links:
      - label: Read how it works
        page: how-it-works.md
      - label: Read the design decisions
        page: decisions/README.md
      - label: Browse the API
        page: api/index.md
  - title: I want to use it
    summary: Put the library in your program, or the database on a server.
    links:
      - label: In a CMake project
        page: library.md
      - label: In an Android app
        page: phone.md
      - label: On a server
        page: deploying.md
  - title: I want to contribute
    summary: Pick a task, build the project and run the checks that CI runs.
    links:
      - label: How to contribute
        url: https://github.com/smollerGraph/smollerGraph/blob/main/CONTRIBUTING.md
      - label: Tasks for a start
        url: https://github.com/smollerGraph/smollerGraph/issues?q=is%3Aissue+is%3Aopen+label%3A%22good+first+issue%22
      - label: Run the tests
        page: testing.md
      - label: Ask on Discord
        url: https://discord.gg/76QJPm5XfZ
diagram: database
# The website puts the newest three in their place (compose.py in smollerGraph/smollergraph.github.io).
episodes:
  - id: ep024-android-app
    title: Embedding a C++ database in an Android app
  - id: ep023-gdb
    title: Debugging a C++ database with GDB
  - id: ep022-coverage
    title: Test coverage in C++ with Clang and llvm-cov
---

smollerGraph is a small graph database being built from scratch in C++, to learn [how one works
inside](how-it-works.md). The [episodes](https://www.youtube.com/playlist?list=PLXdS55uOLqMw) go from how it
keeps [nodes and relationships on disk](decisions/0007-fixed-size-records-in-pages-of-4-kib.md) up to how [a
Cypher query](decisions/0013-a-subset-of-cypher.md) becomes a plan that runs, [measured against Neo4j and
Kùzu](benchmarks.md) along the way, and it's heading towards a knowledge graph that
[mvGPT](https://mvgpt.nenuadrian.com) can ask for facts.
