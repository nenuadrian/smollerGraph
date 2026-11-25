# 26. Measure test coverage with Clang, and publish it with the API docs

## Status

Accepted

## Context

Until episode 22, nothing said which of smollerGraph's code its tests ran. Measured at `ep021/end`,
they ran 79.5% of its 2,098 lines, 95% of the library's and none of `sg`'s, `main.cc` and
`server.cc`, which means the program a release ships had no tests of its own. Measured the same way
at each episode's end, the tests ran 64% of episode 1's 100 lines, about 56% at episodes 3 and 4, as
`sg` grew, and about 80% from episode 10 on (`docs/coverage/history.csv`).

## Decision

- `tools/coverage.sh` builds the code with Clang's source-based coverage (`-fprofile-instr-generate
  -fcoverage-mapping`), without optimizations, in `build-coverage`, runs ctest with each process
  writing its counts to a file of its own, adds them up with `llvm-profdata`, and writes llvm-cov's
  report, a table, the totals as JSON, and a page for each file. It counts the library and `sg`, and
  leaves out the libraries we fetch and the tests.
- `tools/coverage.list` keeps Clang's counters off the libraries we fetch. Otherwise GoogleTest's
  `main` shares its name with `sg`'s, and llvm-cov leaves out a function whose counts don't match
  its code, as `sg`'s didn't until a test ran it. The first measurement left `sg`'s `main` out, and
  said 80.9%, with a single warning, "functions have mismatched data".
- The Dockerfile's `clang` stage, Clang 18 with clang-tidy, Clang's runtime and LLVM's tools, is
  shared by `tidy` and `coverage`.
- `sg`'s tests run it as a person would, through `tests/sg_test.cmake`, which checks the code it
  exits with and what it prints against a regular expression, on a graph the first of them loads in
  the build folder. `sg serve`'s server is a class, `Server`, which a test binds to a free port, and
  stops from another thread (`tests/server_test.cc`).
- `tools/coverage_report.py` turns the report into a page in the API docs' look, with a bar for each
  file and the lines covered at the end of each episode, restyles llvm-cov's pages, and writes a
  badge, which the README shows. CI publishes it from the public repository, with the API docs, at
  [nenuadrian.github.io/smollerGraph/coverage](https://nenuadrian.github.io/smollerGraph/coverage/),
  and the docs' menu links it.
- No coverage number fails CI.

## Alternatives considered

- GCC's gcov, with lcov or gcovr for the pages, as GCC builds the rest. Clang's source-based
  coverage counts regions and branches as the source writes them, and Clang was in the image
  already, for clang-tidy.
- Codecov or Coveralls, which keep the history and comment on each pull request, and need an account
  and a token, with the report on another site. GitHub Pages serves the API docs already.
- A minimum that fails CI. A number to defend asks for tests that run lines more than tests that
  check something, and the report is for reading.
- Testing `sg` in the same process, with its commands moved into a function that takes its arguments
  and streams. Running the program tests what a person gets, its exit code and its messages, and
  `main.cc` stays as it was.

## Consequences

- The tests run 96.0% of the 2,123 lines at `ep022/end`, and 85.5% of the branches. What's left is
  mostly `sg serve`'s listening, which runs until the process is stopped, a few of `sg`'s errors,
  and in the library, what stops the program when the disk fails, which a test can't cause without a
  fake file system.
- Writing `sg`'s tests found that its commands opened a folder that wasn't there by making an empty
  graph in it, and answered with no rows (fixed at `ep022/step-3`). The server's test of a busy port
  failed on Windows, in the release workflow run by hand, as Windows' `SO_REUSEADDR` lets a second
  program take a port in use. The server sets `SO_EXCLUSIVEADDRUSE` there instead (`ep022/step-5`).
- The number counts code built on Linux. The Windows and macOS branches of the pager and of `sg`
  aren't compiled there, so they're not in it.
- `sg`'s tests share one graph, so they take turns, and ctest runs them one at a time.
- A warning from llvm-cov about mismatched data means a function is missing from the numbers.
- A release adds its row to `docs/coverage/history.csv`, and the page draws the build it's made from
  after the rows.
