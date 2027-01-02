---
template: essay.html
title: About
description: What smollerGraph is, why I am building a graph database from scratch in C++ on YouTube, and where it is heading.
hide:
  - navigation
  - toc
---

# About

smollerGraph is a graph database being built from scratch in C++, a small one that you can read, run and understand from
one end to the other. The focus is on what happens behind the query, from how nodes and relationships are laid out on
disk and how a database follows them from one to the next, to how a Cypher pattern becomes a plan and how indexes keep
it fast. Transactions and a write-ahead log, which keep a graph correct through a crash, aren't implemented yet.

## Why graphs

Graphs are at the core of many of the problems we solve through engineering, such as knowledge graphs for search and AI,
healthcare, routes and maps, file systems, distributed systems, batch jobs and ETL loads in the enterprise, the entities
in a game engine, and cybersecurity, where tools such as [BloodHound](https://github.com/SpecterOps/BloodHound) find
attack paths through the accounts and machines of an organization. You can look for a few of those yourself in [a made-up
company's directory](https://smollergraph.github.io/explorer/?graph=company), in your browser.

## Where it started

The [first episode](https://smollergraph.github.io/ep001-graph-databases/) looks at two graph databases in depth.
[Neo4j](https://github.com/neo4j/neo4j) is a server written in Java, which keeps the graph as records that point at each
other. [Kùzu](https://github.com/kuzudb/kuzu) is an embedded database in C++, from research at the University of
Waterloo, with columns and compressed sparse row adjacency. smollerGraph learns from both. I measured it against them in
the early episodes, and later stopped, for the reasons in [a decision
record](decisions/0018-vanilla-versions-not-races.md).

## Where it's heading

smollerGraph is heading towards a [knowledge graph](https://en.wikipedia.org/wiki/Knowledge_graph), which keeps facts as
nodes and the relationships between them. It already has a page that draws the result of a query as a graph with
[D3](https://d3js.org), embeddings for the nodes, and a library that other programs link. At some point it's going to
meet [mvGPT](https://mvgpt.nenuadrian.com), the small GPT from another series on the channel, which is going to ask it
for facts. [nanoMMO](https://nanommo.github.io), the MMORPG I'm building in a third series, already uses it to check the
content of the game.

## Who it's for

It's for people who are curious about how a database works on the inside, in a codebase small enough to read. You don't
need to have written a database before. Each change is typed out on screen, with the reasons behind it.

## The code

The code is [on GitHub](https://github.com/smollerGraph/smollerGraph), and each step of an episode is a tag in the
repository, which lets you check out the code at that point in a video and run it yourself. The page of an episode lists
the steps, with links to browse the code at each one and to see what changed since the step before.

Contributions are welcome, and [the guide](https://github.com/smollerGraph/smollerGraph/blob/main/CONTRIBUTING.md) goes
from picking an issue to a pull request. After your first merged one, you can claim a contributor role on
[Discord](https://discord.gg/76QJPm5XfZ).

## Following along

New episodes go up on [YouTube](https://www.youtube.com/@adrian-m-nenu), and this site has [a page with all of
them](https://smollergraph.github.io/episodes/) and an [RSS feed](https://smollergraph.github.io/rss.xml).
