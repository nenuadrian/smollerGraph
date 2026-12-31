"""Write smollerGraph facts from a CSV of nodes and a CSV of relationships."""

import csv
import re
import shutil
import sys
import tempfile


def checked(text, field, limit):
    if not text or any(c in text for c in "\r\n\0"):
        raise ValueError(f"expected a nonempty, single-line {field}")
    if len(text.encode()) > limit:
        raise ValueError(f"{field} exceeds {limit} bytes")
    return text


def name(text, field="name", limit=47):
    if any(c in text for c in "()[]{}:"):
        raise ValueError(f"unexpected bracket or colon in {field} {text!r}")
    return checked(text, field, limit)


def value(text):
    if text.isascii() and text.isdigit():
        number = text.lstrip("0") or "0"
        if len(number) > 19 or int(number) > 2**63 - 1:
            raise ValueError("integer exceeds the signed 64-bit range")
        return number
    checked(text, "string value", 42)
    # The lexer reads up to the next matching quote, without escapes.
    quote = '"' if "'" in text else "'"
    if quote in text:
        raise ValueError("string contains both kinds of quote")
    if ")-[:" in text or "]->(" in text:
        raise ValueError("string contains a relationship delimiter")
    return quote + text + quote


def fact(row, relationship, nodes):
    if relationship:
        start = name(row.pop("from"))
        end = name(row.pop("to"))
        kind = name(row.pop("type"), "relationship type", 31)
        if start not in nodes:
            raise ValueError(f"unknown node {start!r} in 'from' column")
        if end not in nodes:
            raise ValueError(f"unknown node {end!r} in 'to' column")
        left, right = f"({start})-[:{kind}", f"]->({end})"
    else:
        node = name(row.pop("name"))
        if node in nodes:
            raise ValueError(f"duplicate node name {node!r}")
        nodes.add(node)
        left, right = "(" + node, ")"
        label = row.pop("label", "")
        if label:
            left += ":" + name(label, "label", 31)
    properties = [f"{key}: {value(text)}" for key, text in row.items() if text]
    if properties:
        left += " {" + ", ".join(properties) + "}"
    return left + right


def facts(path, nodes, relationship=False):
    required = {"from", "type", "to"} if relationship else {"name"}
    with open(path, encoding="utf-8-sig", newline="") as source:
        reader = csv.reader(source, strict=True)
        try:
            columns = next(reader, [])
            if len(set(columns)) != len(columns):
                raise ValueError("duplicate column name")
            for key in sorted(required.difference(columns)):
                raise ValueError(f"missing column {key!r}")
            for key in columns:
                if key in required or (not relationship and key == "label"):
                    continue
                if key == "name" or not re.fullmatch(r"[A-Za-z_][A-Za-z_0-9]{0,14}", key):
                    raise ValueError(f"invalid property key {key!r}")
            for cells in reader:
                if not cells:
                    continue
                if len(cells) != len(columns):
                    raise ValueError(f"expected {len(columns)} columns, got {len(cells)}")
                yield fact(dict(zip(columns, cells)), relationship, nodes)
        except (ValueError, csv.Error) as error:
            sys.exit(f"{path}:{reader.line_num or 1}: {error}")


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: python3 tools/csv_to_facts.py nodes.csv relationships.csv > facts.txt")
    sys.stdout.reconfigure(encoding="utf-8")
    nodes = set()
    try:
        # A bad last row must not leave a partial graph on stdout.
        with tempfile.SpooledTemporaryFile(max_size=1 << 20, mode="w+", encoding="utf-8") as output:
            for node in facts(sys.argv[1], nodes):
                print(node, file=output)
            for edge in facts(sys.argv[2], nodes, relationship=True):
                print(edge, file=output)
            output.seek(0)
            shutil.copyfileobj(output, sys.stdout)
    except OSError as error:
        sys.exit(str(error))


if __name__ == "__main__":
    main()
