# Testing

```bash
ctest --test-dir build --output-on-failure
```

The library's tests and `sg serve`'s are GoogleTest's. `sg`'s own run it as a person would, through
`tests/sg_test.cmake`, and check what it prints and the code it exits with, on a graph of the
animals that the first of them loads into the build folder.

The `gdb.` tests need the debug build, which is on the [debugging page](debugging.md), and the normal
build leaves them out.

## Coverage

Which of our lines and branches the tests run, measured with Clang's source-based coverage, in
Docker with Clang 18, or on your machine with Clang, which a Mac has with Xcode.

```bash
docker build --target coverage --output coverage .
# or
tools/coverage.sh && python3 tools/coverage_report.py coverage
open coverage/index.html
```

`coverage/index.html` has the totals, the lines covered at the end of each episode, and a bar for
each file, which links to llvm-cov's page for it, with the times the tests ran each line. CI
publishes it with the docs, at
[smollergraph.github.io/coverage](https://smollergraph.github.io/coverage/).
Each episode's numbers are in `docs/coverage/history.csv`, which `tools/coverage_history.sh`
measured, each episode's code built as it was. A release adds its own row.
