# 27. Debug in Linux with GDB, with printers for our types in the repository

## Status

Accepted

## Context

Until episode 23, nothing in smollerGraph was set up for a debugger. A build with no type is
optimized (`CMakeLists.txt`), and an optimized build moves code and drops variables, which a
debugger then shows as `<optimized out>`. The series is made on a Mac with Apple silicon, which has
LLDB, with Xcode, and on which GDB doesn't run. sg's downloads for Linux carry their own copy of
libstdc++ (decision 25), and GDB loads libstdc++'s printers with the shared library, so at
`ep022/end` GDB printed sg's `std::vector` of tokens as libstdc++'s three pointers, and a
`NodePattern` as two screens of fields.

## Decision

- `CMakePresets.json` has a `debug` preset, which builds in `build-debug` without optimizations and
  with debug information, beside `release`, which builds as the README's commands do.
- GDB runs in Linux, in the Dockerfile's `debug` stage, which has it, with the debug build and the
  animals loaded. The image's GDB leaves address space randomization on, as Docker doesn't let a
  program turn it off, and reads the repository's `.gdbinit`.
- `tools/gdb/smollergraph.py` registers libstdc++'s printers and xmethods from
  `/usr/share/gcc/python`, and adds printers for our own types. A token, a plan's step and a plan
  print as `EXPLAIN` shows them, the three records with `none` where a chain ends, and a buffer
  pool's frame and a graph by what they hold. They're written in Python against GDB's API, and read the standard library's types as
  libstdc++ lays them out.
- `compose.debug.yaml` serves the debug build behind the same Caddy as `compose.yaml`, with
  `SYS_PTRACE`, which GDB needs to attach where the kernel restricts ptrace, as Ubuntu's does, and
  core files of any size.
- The `gdb.` tests run sg under GDB with the printers, where CMake finds GDB, and check what they
  print, a plan against the text `EXPLAIN` prints among them. The debug stage runs them, and CI
  builds it.

## Alternatives considered

- LLDB in Linux too, so one debugger serves both machines. LLDB 18 is a package away in the clang
  stage. GDB is what Linux has, where sg is deployed and its downloads run, its printers come with
  libstdc++, and its Python API is the one most of what's written about pretty-printers uses. LLDB
  stays for the Mac, where it reads libc++ well, with the same commands under other names.
- Printing from the code, with logs or a function that dumps a plan. `EXPLAIN` does that for plans
  already. A breakpoint's `commands` and `dprintf` log without building the program again, and a
  debugger also stops threads, watches memory and opens a core file.
- An IDE's debugger, such as VS Code's. It's a front end for GDB or LLDB, and the printers work in
  it too, so the choice doesn't change.
- rr, which records a run and replays it backwards. It needs the processor's performance counters,
  which Docker Desktop's virtual machine doesn't offer on a Mac. Not weighed further.
- Linking libstdc++ as a shared library in debug builds, so GDB finds its printers itself. The debug
  build would then differ from what a release ships, and the printers for our own types would still
  need a file.

## Consequences

- `print plan` in GDB prints what `EXPLAIN` does, and a record prints as the ids it links to. A
  printer reads the fields it names, so renaming or moving one breaks it, and the `gdb.` tests,
  which run in CI, say so.
- The printers read libstdc++'s fields, such as `_M_string_length`, which a new version of the
  library could change. libstdc++'s own printers follow those changes, and ours would need to.
- Debugging on a Mac means Docker, or LLDB without our printers.
- In Docker, GDB can't turn address space randomization off, so addresses differ from one run to
  the next. Breakpoints, watchpoints and printers don't depend on them.
- `ls` says a core file of `sg serve` is about 500 MB long, as each buffer pool reserves room for
  16,384 frames when it's made. The room it never wrote to is holes in the file, and the cores of the
  Wikidata graph's server took 1.3 MB and 6.7 MB of the disk in two runs (`ep023/step-4`).
- The first core file showed that `sg` named the wrong error when a read came up short, as when a
  file is shorter than the pager thinks. `pread` returns fewer bytes without setting `errno`, and
  the message named whatever had failed before, "No such file or directory". A short read or write
  is an input/output error since `ep023/step-6`, as on Windows.
