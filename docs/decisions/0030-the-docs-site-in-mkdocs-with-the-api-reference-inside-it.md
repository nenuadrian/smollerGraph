# 30. The docs in MkDocs, with the API reference made from the headers inside them

## Status

Accepted

## Context

From episode 16, the docs site was Doxygen's (record [22](0022-api-docs-from-the-comments.md)), with the README as its
main page, the decision records as pages under it, and the API. Each guide to smollerGraph, from the downloads and
the commands to the explorer, debugging and the benchmarks, was a section of a README of about 450 lines, which
GitHub shows as one page. The API's pages had a search and a menu of their own, and a guide's commands didn't link to
the classes that run them.

nanoMMO, the series' other C++ project, made its docs that way in its 0.118.9 (15 December 2026), and smollerGraph
took the same layout after it, on the same day.

## Decision

The docs are a MkDocs site, with Material for its theme in the series' colours, built from `docs/` by
`mkdocs.yml`. The README's sections are its guide pages, such as `docs/building.md` and `docs/debugging.md`, and the
README keeps the start, the commands to get going and a table of the pages. `docs/theme/hooks.py` puts the decision
records in the menu, in their index's groups.

The API reference is part of the site. As the build starts, Doxygen reads `include/`'s headers into XML, with the
same filter as before giving each `//` comment its third slash, and `docs/theme/api.py`, nanoMMO's generator, writes
a page for each part of the library that `docs/theme/api.yml` names, with each documented class, function and
constant in the order of its header and a link to its line on GitHub. A guide page that a part names ends with an In
the code table, and a qualified name in backticks, such as `Graph::AddNode`, links to its entry.

`docker build --target docs` makes the site in a `docs-site` stage, with the explorer in `explorer/` and the coverage
report in `coverage/`, as CI publishes them. The `docs` target of CMake, `docs/doxygen/` and doxygen-awesome are gone.

## Alternatives considered

- **Doxygen as it was, with more pages.** Guide pages as Markdown that Doxygen shows, as it shows the decision
  records. They would keep Doxygen's search and menu, which find the API's names and leave the guide's text out.
- **Sphinx with Breathe.** The usual way to put a C++ API into written docs, which nanoMMO weighed and left for the
  move to Sphinx it would take.
- **The README as it was.** One file for each guide reads well on GitHub until it's long, and a reader who wants the
  debugger's commands scrolls past the downloads, the UI and the benchmarks to find them.

## Consequences

- A guide's change goes in its page in `docs/`, and the README's table names each page.
- A new header in `include/` needs a line in `docs/theme/api.yml`, or the docs' build fails and says which.
- The reference covers what has a comment, in place of Doxygen's `EXTRACT_ALL`, and links to GitHub in place of
  Doxygen's source browser.
- The addresses of Doxygen's pages, such as `classsmollergraph_1_1Graph.html`, no longer exist.
