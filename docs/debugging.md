# Debugging

A debugger stops a program while it runs, at a line or when a value changes, and shows its calls,
its variables and its memory. It needs a build without optimizations, which keeps each line where
it's written and each variable in its place, and with the debug information that maps the program
back to the code. The `debug` preset builds one in `build-debug`.

```bash
cmake --preset debug
cmake --build --preset debug
```

## GDB, in Docker

GDB runs on Linux, and not on a Mac with Apple silicon, so the Dockerfile's `debug` stage has it,
with the debug build and the animals loaded into `animals.sg`.

```bash
docker build --target debug -t smollergraph-debug .
docker run --rm -it --cap-add=SYS_PTRACE smollergraph-debug
gdb -q --args ./build-debug/sg query animals.sg "MATCH (a:Animal)-[:EATS]->(b {name: 'Field mouse'}) RETURN a.name"
```

`tools/gdb/smollergraph.py` has GDB's printers for our types. A plan prints as `EXPLAIN` shows it, a
token as the lexer made it, a node's, a relationship's or a property's record with the ids it links
to, and a buffer pool's frame by the page it holds. The file loads libstdc++'s printers too, for
`std::string`, `std::vector` and the rest, as GDB loads them with the shared library, and on Linux
sg carries its own copy of the library. `print/r` prints a value's fields, without the printers.

For a query ending in `LIMIT 0`, `print plan` shows `Limit 0` after the `Return` line. Without a
`LIMIT` clause, the `Return` line is last.

The `.gdbinit` at the top of the repository loads the file when GDB starts in that folder, once a
line in `~/.config/gdb/gdbinit` allows it, as the image's does.

```
add-auto-load-safe-path /path/to/smollerGraph/.gdbinit
```

Where CMake finds GDB, as in the debug stage, the `gdb.` tests run sg under GDB and check what the
printers print, and CI builds that stage, so a field renamed in a record fails a test there.

## Attaching to sg serve

`compose.debug.yaml` serves the debug build in Compose, behind the same Caddy, so the explorer at
http://localhost:8474 asks a server that GDB can attach to. GDB stops each of the server's threads
when it attaches and at each breakpoint, and the page waits for its answer until GDB lets sg go on,
or detaches.

```bash
docker compose -f compose.yaml -f compose.debug.yaml up -d --build
docker compose exec sg bash
gdb -q -p $(pidof sg)
```

Attaching needs `SYS_PTRACE` where the kernel restricts it, as Ubuntu's does and Docker Desktop's
doesn't, and the file gives it to sg's container. When sg stops on a signal, as when it can't read a
page, the kernel writes a core file of it, wherever its `core_pattern` says, which on Docker Desktop
is `core` in sg's folder, `/src`. `gdb build-debug/sg core` opens it, at the moment sg stopped. `ls`
says a core file of `sg serve` is about 500 MB long, as each buffer pool reserves room for 16,384
frames when it's made. The room it never wrote to is left out, as holes in the file, so the core
takes a few megabytes of the disk, which `du -h core` shows.

## Some commands

| To | In GDB |
|---|---|
| Stop where a function starts | `break PlanQuery` |
| Stop there for one node | `break Graph::FindProperty if node == 2` |
| Show the calls that led here | `bt` |
| Look at another call | `frame 2` |
| Print a variable, or a type | `print plan`, `ptype Token` |
| Run to the end of this function, and print what it returns | `finish` |
| Stop when a value changes | `watch -l frame.dirty` |
| Run commands each time it stops there | `commands`, then `end` |
| Print, and carry on | `dprintf Pager::Read,"page %u\n",id` |
| Attach to a program that's running | `gdb -p $(pidof sg)` |
| Open a core file | `gdb build-debug/sg core` |

## LLDB on a Mac

LLDB, which comes with Xcode's command line tools, debugs the Mac's own build, which the debug
preset makes there too, with the same commands under other names. Our printers are GDB's, so LLDB
prints our types by their fields.
