# GDB reads this file when it starts in this folder, once it's allowed to,
# with a line in ~/.config/gdb/gdbinit that names it, as the debug image has:
#
#   add-auto-load-safe-path /path/to/smollerGraph/.gdbinit
#
# It loads the printers for smollerGraph's types, and the standard library's.
source tools/gdb/smollergraph.py
