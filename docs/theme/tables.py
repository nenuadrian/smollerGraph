"""Marks the tables of a page with the shape they take on a phone, for the stylesheet.

- pair, two columns with short names in the first, stays a table and breaks long words in the second.
- rows, with sentences in its cells, becomes a list, where the cells of a row stand under each other.
- grid, a wide table of short values, scrolls sideways under a fixed first column.

A table that fits a phone has no mark."""

import re
from html import escape, unescape

TABLE = re.compile(r"<table>.*?</table>", re.S)
ROW = re.compile(r"<tr>.*?</tr>", re.S)
CELL = re.compile(r"<t([hd])\b([^>]*)>(.*?)</t\1>", re.S)
TAG = re.compile(r"<[^>]+>")
ROLES = {"table": "table", "thead": "rowgroup", "tbody": "rowgroup", "tr": "row"}

# In characters. A phone has room for about 46 on a line.
LINE = 46
NAME = 18
SENTENCE = 34
LABEL = 24


def words(html):
    return " ".join(unescape(TAG.sub("", html)).split())


def shape(rows):
    widths = [max(map(len, column)) for column in zip(*rows, strict=False)]
    if sum(width + 2 for width in widths) <= LINE:
        return None
    if len(widths) == 2 and widths[0] <= NAME:
        return "pair"
    return "rows" if max(widths) >= SENTENCE else "grid"


def listed(table, heads):
    """Name the column of the cells for the stylesheet, and keep the roles that display: block takes away."""

    def row(match):
        columns = iter(heads)

        def cell(found):
            kind, attributes, inner = found.groups()
            head = next(columns, "")
            if kind == "h":
                return f'<th role="columnheader"{attributes}>{inner}</th>'
            label = f' data-label="{escape(head)}"' if head else ""
            return f'<td role="cell"{attributes}{label}>{inner}</td>'

        return CELL.sub(cell, match.group(0))

    table = ROW.sub(row, table)
    return re.sub(r"<(table|thead|tbody|tr)>", lambda tag: f'<{tag[1]} role="{ROLES[tag[1]]}">', table)


def mark(html):
    def one(match):
        table = match.group(0)
        rows = [[words(cell[3]) for cell in CELL.finditer(row)] for row in ROW.findall(table)]
        form = shape(rows) if rows else None
        # An attribute can't show a formula.
        if form == "rows" and len(rows[0]) > 2 and "arithmatex" in table.partition("</thead>")[0]:
            form = "grid"
        if form is None:
            return table
        marks = f'data-phone="{form}" data-columns="{len(rows[0])}"'
        if form == "rows":
            table = listed(table, rows[0])
            if max(map(len, rows[0][1:]), default=0) > LABEL:
                marks += ' data-labels="long"'
        return table.replace("<table", f"<table {marks}", 1)

    return TABLE.sub(one, html)
