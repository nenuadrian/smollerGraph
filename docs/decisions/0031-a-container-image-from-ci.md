# 31. A container image on GitHub's registry, published by CI once the tests pass

## Status

Accepted

## Context

Running `sg` in Docker took a clone of the repository and a build from the toolchain up, since `compose.yaml` and
`deploy.sh` both build the image where it runs. The downloads of [0025](0025-release-downloads-from-a-tag.md) come
with a version's tag, and on 24 December 2026 the newest of those was 0.21.0, while `main` was at 0.24.0.

## Decision

- The Dockerfile's `image` stage is Ubuntu 24.04 with the files of the Linux archive in `/opt/smollergraph`. The
  Wikidata graph is loaded and embedded as the image is built, and the container starts with
  `sg serve wikidata.sg 8474 0.0.0.0`. Other commands of `sg` go after the image's name, and run in `/graphs`.
- `tini` is the container's first process, because `sg` has no handler for SIGTERM, which Linux drops for process 1.
  `sg` runs as user 1000.
- `.github/workflows/image.yml` builds the stage on GitHub's x86 and Arm runners, starts the container, asks it for
  the page, a query and similar nodes, stops it with SIGTERM, and loads a graph into a mounted folder.
- `ci.yml` calls it after the tests, and publishes `ghcr.io/smollergraph/smollergraph:latest` from the public
  repository's `main`. On a pull request the image is built and tested, and stays on the runner.
- `release.yml` calls it after the release, and publishes the version's tag, such as `0.24.0`.

## Alternatives considered

- `latest` as the newest release, which is what many projects do. `main` is the newest finished code here, and
  0.21.0 is the one release so far.
- Both processors on one x86 runner with QEMU, which is one job in place of two, and compiles far slower.
- Docker Hub, which needs an account and a token kept as a secret, where GitHub's registry takes the workflow's token.
- Loading the graph when the container starts, as `compose.yaml` does. The image would be 29 MB smaller, and a
  container would load and embed the graph again each time.

## Consequences

- `docker run -p 8474:8474 ghcr.io/smollergraph/smollergraph` needs Docker alone.
- A push to `main` builds `sg` twice more, on Ubuntu 22.04 for each processor, which also runs the tests on Arm.
- `compose.yaml` and `deploy.sh` still build from the code in hand, as a deploy can be of a commit that isn't public.
- `latest` moves with `main`, and a digest pins one build of it.
