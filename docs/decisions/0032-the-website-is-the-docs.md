# 32. One website, which is the docs, on the organization's Pages

## Status

Accepted

## Context

smollerGraph had two websites. The series' site, made by the engine of the videos with Astro, had the home page, the
episodes, an essay on how the database works and the page about the project. The docs of
[30](0030-the-docs-site-in-mkdocs-with-the-api-reference-inside-it.md), with the explorer and the coverage report, were
on the Pages of this repository, in another look and with another menu. A reader went back and forth between them, and
a pull request here couldn't change the home page.

On 29 December 2026 the repository moved to the smollerGraph organization on GitHub, which changed the address of the
docs. The two sites of nanoMMO had become part of the nanoMMO docs the day before.

## Decision

- The docs are the website, at https://smollergraph.github.io. `docs/index.md` is the home page, with the content in
  the front matter and the layout in `docs/theme/overrides/home.html`. `docs/about.md` and `docs/how-it-works.md` came
  over from the series' site.
- `docs/theme/overrides/` and `docs/assets/` hold the theme, on top of Material, in a dark and a light palette.
  `docs/theme/diagrams.py` draws the diagrams of the architecture as SVG, with links from their boxes to the docs.
- `ci.yml` builds the docs, the explorer and the coverage report in one job, and `website.yml` pushes them from `main`
  to the `docs` branch of `smollerGraph/smollergraph.github.io`, with a deploy key that writes to that repository alone.
- The pages of the episodes are made with the videos and pushed to `main` there, in the same look. The workflow of that
  repository joins the two branches, sends the old addresses to the new ones, and deploys the result.

## Alternatives considered

- The Pages of this repository for the docs, at `/smollerGraph/`, with the episodes at the root. Two deployments would
  need to agree on the menu, the search and the sitemap.
- The pages of the episodes in this repository. They change with an upload to YouTube, while the docs change with the
  code.

## Consequences

- A pull request can change the home page, and `docker build --target docs` builds it with the rest.
- The menu and the colors are kept in two places, here and in the site of the episodes.
- A change on `main` reaches the website through two workflows, the one here and the one that deploys.
