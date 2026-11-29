# 28. The library alone for other projects, and sg when they ask for it

## Status

Accepted

## Context

Decision 24 gave a project that fetched smollerGraph the library and `sg`, which that project built
only when it named it. `sg` needs cpp-httplib, for `sg serve`, so FetchContent downloaded
cpp-httplib for every such project, whether it built `sg` or not, and declared it under the name
`httplib`, unhashed.

That cost something twice. In episode 24, an Android app configured with the NDK fetched
smollerGraph at `ep023/end`, and downloaded cpp-httplib's 11 MB of sources for a server it would
never build. Earlier, on 20 November 2026, nanoMMO, the game that checks its content with our
library, declared a newer cpp-httplib of its own after fetching smollerGraph v0.20.0, and got ours,
as FetchContent keeps the first declaration of a name. Ours looked names up on a thread of glibc's
that ThreadSanitizer doesn't see, and the game's sanitizer run crashed in a test that posts
traces over HTTP.

## Decision

- Fetched by another project, the build adds the library, `smollergraph::smollergraph`, and
  Abseil, which it needs, and nothing else. `sg`, with cpp-httplib, comes when that project sets
  `SMOLLERGRAPH_SG`, an option that's off unless it does, and is built when that project names it.
  Built on its own, smollerGraph has `sg` as before.
- `tests/consumer`, which doesn't ask for `sg`, checks in CI that its build has no cpp-httplib.
- The rest of decision 24 stands. The tests, the tools, the browser build and the docs, with the
  build type and the C++ standard, are for smollerGraph as the top-level project. The library asks
  for C++20 at least, its paths come from `PROJECT_SOURCE_DIR` and `PROJECT_BINARY_DIR`, its
  headers are in `include/smollergraph`, `Execute` runs a query in one call, CI builds
  `tests/consumer` on the code in hand, and each release has a version's tag.

## Alternatives considered

- Keeping `sg` for every project, with cpp-httplib declared with `URL_HASH`. The download would be
  checked, but no smaller, and a project with its own cpp-httplib would still get whichever was
  declared first.
- Leaving `sg` out of other projects altogether. A project that wanted `sg` beside its own programs
  would then build smollerGraph a second time, on its own. The option costs a few lines.
- An `sg` without `serve` for other projects, built without cpp-httplib. That's two versions of one
  program to keep working. Not weighed further.

## Consequences

- A project that built `sg` from a fetched smollerGraph before 0.24.0 sets `SMOLLERGRAPH_SG` to
  `ON`. nanoMMO links the library alone, and doesn't.
- A phone's build of the library takes Abseil and smollerGraph and nothing else: 155 build steps,
  most of them Abseil's ([0029](0029-an-android-app-that-embeds-the-library.md)).
