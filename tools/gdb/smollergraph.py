"""GDB's pretty-printers for smollerGraph's types, which print a value as the
database means it, in place of its fields: a token as the parser reads it,
a plan as EXPLAIN shows it, a record with the ids it links to, and a buffer
pool's frame by the page it holds. The .gdbinit at the top of the repository
loads them, once GDB is allowed to read it, or by hand:

    (gdb) source tools/gdb/smollergraph.py

print/r prints a value's fields, without them. They read the standard
library's types as libstdc++, GCC's, lays them out, which is what sg is built
with on Linux, where GDB runs.
"""

import glob
import sys

import gdb
import gdb.printing


def register_libstdcxx():
    """Registers libstdc++'s own printers, for std::string, std::vector and
    the rest, and its xmethods, which let an expression such as tokens_[2] or
    rows.size() work without calling the program's code. GDB loads them with
    libstdc++.so, and on Linux sg carries its own copy of the library, linked
    in (CMakeLists.txt), so for sg there's no libstdc++.so to load them with.
    """
    for folder in sorted(glob.glob("/usr/share/gcc*/python")):
        if folder not in sys.path:
            sys.path.insert(0, folder)
    try:
        from libstdcxx.v6 import register_libstdcxx_printers
    except ImportError:
        print("smollerGraph: GDB has no printers for the standard library here")
        return
    register_libstdcxx_printers(None)


def enumerator(value):
    """An enum's value by its enumerator's name, as kExpand for
    smollergraph::Step::Kind::kExpand."""
    return str(value).split("::")[-1]


def text(string):
    """A std::string's characters, from the pointer and the length libstdc++
    keeps."""
    length = int(string["_M_string_length"])
    return string["_M_dataplus"]["_M_p"].string(length=length)


def items(vector):
    """A std::vector's items, in order, from its first to the one before its
    end, the two pointers libstdc++ keeps."""
    item = vector["_M_impl"]["_M_start"]
    end = vector["_M_impl"]["_M_finish"]
    while item != end:
        yield item.dereference()
        item += 1


def alternative(variant):
    """The value a std::variant holds. Its alternatives share the storage, at
    its start, and _M_index says which one it is."""
    index = int(variant["_M_index"])
    kind = variant.type.strip_typedefs().template_argument(index)
    return variant["_M_u"].address.cast(kind.pointer()).dereference()


def literal(value):
    """A Value as Cypher writes it, a string in quotes and a number as it is,
    as the planner's Literal does."""
    held = alternative(value)
    if held.type.strip_typedefs().code == gdb.TYPE_CODE_INT:
        return str(int(held))
    return "'" + text(held) + "'"


class TokenPrinter:
    """A token as the lexer made it: its kind, its text and where it starts
    in the query, as in word MATCH at 0."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        kind = enumerator(self.value["kind"])[1:].lower()
        at = int(self.value["at"])
        if kind == "end":
            return f"end at {at}"
        word = text(self.value["text"])
        if kind == "string":
            word = "'" + word + "'"
        return f"{kind} {word} at {at}"


def arrow(direction, types, variable=""):
    """A relationship as Cypher writes it, pointing the way it's followed, as
    the planner's Arrow does."""
    left = "<-[" if direction == "kIn" else "-["
    right = "]->" if direction == "kOut" else "]-"
    return left + variable + ":" + types + right


def step_line(step, slots):
    """One of a plan's steps, as EXPLAIN shows it (Explain, in plan.cc), with
    its slots named by `slots`, a function of a slot's number."""
    kind = enumerator(step["kind"])[1:]
    source, to = slots(int(step["from"])), slots(int(step["to"]))
    name = text(step["text"])
    relationship = text(step["relationship"])
    types = "|".join(text(t) for t in items(step["types"]))
    direction = enumerator(step["direction"])
    if kind == "NodeIndexSeek":
        return f"NodeIndexSeek ({to} {{name: '{name}'}})"
    if kind == "AllNodesScan":
        return f"AllNodesScan ({to})"
    if kind == "NodeByLabelScan":
        return f"NodeByLabelScan ({to}:{name})"
    if kind == "Expand":
        return f"Expand ({source}){arrow(direction, types, relationship)}({to})"
    if kind == "Filter":
        op = text(step["op"])
        return f"Filter {relationship or source}.{name} {op} {literal(step['value'])}"
    if kind == "HasLabel":
        return f"Filter {source}:{name}"
    if kind == "ShortestPath":
        return f"ShortestPath ({source}){arrow(direction, types + '*')}({to})"
    weight = text(step["weight"])
    path = arrow(direction, f"{types}* WSHORTEST({weight})")
    return f"CheapestPath ({source}){path}({to})"


class StepPrinter:
    """A step of a plan, as EXPLAIN shows it. A step on its own doesn't know
    the variables of its slots, so it names each by its number, as EXPLAIN
    names a node the pattern gives no variable: _0, _1."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        return step_line(self.value, lambda slot: f"_{slot}")


class PlanPrinter:
    """A plan's steps, what it aggregates and returns, how it sorts and limits,
    as EXPLAIN shows them, with each slot named by its variable."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        # In a frame's line, such as bt prints, GDB prints a struct as ...,
        # and a plan's lines would break it up, so it's ... there too.
        if hasattr(gdb, "print_options") and gdb.print_options().get("summary"):
            return "..."
        variables = [text(v) for v in items(self.value["slots"])]

        def slot(number):
            if 0 <= number < len(variables) and variables[number]:
                return variables[number]
            return f"_{number}"

        lines = [step_line(step, slot) for step in items(self.value["steps"])]
        columns = list(items(self.value["returns"]))
        if any(text(column["function"]) == "count" for column in columns):
            lines.append("EagerAggregation")
        headings = [text(column["heading"]) for column in columns]
        distinct = bool(self.value["distinct"])
        lines.append(("Return DISTINCT " if distinct else "Return ") + ", ".join(headings))
        keys = []
        for key in items(self.value["order_by"]):
            direction = " DESC" if bool(key["descending"]) else " ASC"
            keys.append(headings[int(key["column"])] + direction)
        if keys:
            lines.append("Sort " + ", ".join(keys))
        limit = self.value["limit"]["_M_payload"]
        if bool(limit["_M_engaged"]):
            lines.append(f"Limit {int(limit['_M_payload']['_M_value'])}")
        return "\n".join(lines)


NONE = 0xFFFFFFFF


def link(value):
    """An id in a record that points at another record, or none at the end of
    a chain, where it's UINT32_MAX, as kNoRelationship and kNoProperty are."""
    number = int(value)
    return "none" if number == NONE else str(number)


class NodeRecordPrinter:
    """A node's record as it is on disk: its name, its label's token, and the
    first of its relationships out, of those in, and of its properties."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        record = self.value
        return (f"({record['name'].string()}) label {link(record['label'])}, "
                f"first_out {link(record['first_out'])}, "
                f"first_in {link(record['first_in'])}, "
                f"first_property {link(record['first_property'])}")


class RelationshipRecordPrinter:
    """A relationship's record: the nodes it joins and its type's token, then
    the next relationship in each of its nodes' chains, and its first
    property."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        record = self.value
        return (f"({link(record['from'])})-[type {link(record['type'])}]->"
                f"({link(record['to'])}), next_out {link(record['next_out'])}, "
                f"next_in {link(record['next_in'])}, "
                f"first_property {link(record['first_property'])}")


class PropertyRecordPrinter:
    """A property's record: its key and its value, a whole number in the
    value's first 8 bytes or a string that runs to its zero, and the next
    property in the chain."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        record = self.value
        if enumerator(record["type"]) == "kInteger":
            # The bytes are read in the program's byte order, as ValueOf
            # copies them into an int64_t.
            data = bytes(int(record["value"][i]) & 0xFF for i in range(8))
            value = str(int(gdb.Value(data, gdb.lookup_type("long long"))))
        else:
            value = "'" + record["value"].string() + "'"
        return f"{record['key'].string()}: {value}, next {link(record['next'])}"


class FramePrinter:
    """A buffer pool's frame: the page it holds, how many handles pin it, and
    whether it's dirty, changed and not yet written back, and referenced,
    fetched since the clock's hand last passed it. The page's 4 KiB are left
    out, and print/r shows them."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        frame = self.value
        pins = int(frame["pins"])
        parts = [f"page {int(frame['id'])}",
                 "1 pin" if pins == 1 else f"{pins} pins",
                 "dirty" if bool(frame["dirty"]) else "clean"]
        if bool(frame["referenced"]):
            parts.append("referenced")
        return ", ".join(parts)


class GraphPrinter:
    """A graph by what it holds, how many nodes, relationships and properties,
    which its record files count, in place of the files themselves."""

    def __init__(self, value):
        self.value = value

    def to_string(self):
        graph = self.value
        counts = [int(graph[files]["count_"])
                  for files in ("nodes_", "relationships_", "properties_")]
        return "{} nodes, {} relationships, {} properties".format(*counts)


def printers():
    collection = gdb.printing.RegexpCollectionPrettyPrinter("smollergraph")
    collection.add_printer("Token", "^smollergraph::Token$", TokenPrinter)
    collection.add_printer("Step", "^smollergraph::Step$", StepPrinter)
    collection.add_printer("Plan", "^smollergraph::Plan$", PlanPrinter)
    collection.add_printer("NodeRecord", "^smollergraph::NodeRecord$",
                           NodeRecordPrinter)
    collection.add_printer("RelationshipRecord",
                           "^smollergraph::RelationshipRecord$",
                           RelationshipRecordPrinter)
    collection.add_printer("PropertyRecord", "^smollergraph::PropertyRecord$",
                           PropertyRecordPrinter)
    collection.add_printer("Frame", "^smollergraph::BufferPool::Frame$",
                           FramePrinter)
    collection.add_printer("Graph", "^smollergraph::Graph$", GraphPrinter)
    return collection


register_libstdcxx()
gdb.printing.register_pretty_printer(None, printers(), replace=True)
