"""SVG diagrams for the docs.

DIAGRAMS has boxes in columns from left to right, each a link to a page. Lines turn on vertical tracks in
the gap before a column, one track per target box, so lines that share a track have the same target.

FLOWS has what the parts send each other over time, from top to bottom, with a lane for each part. A step is a
row of messages between lanes and of work in a lane, and the parts of it have the number of the step in data-step.

The SVG has classes and no colors. theme.css styles it, and diagrams.js reads data-id, data-group, data-a and
data-b. This came from nanoMMO's docs/theme/diagrams.py."""

from html import escape

W, H = 150, 52  # Size of a box.
PAD, LABEL = 10, 26  # Margin of a group around the boxes, and the height of the label.
R = 9  # Corner radius of the lines.

DATABASE = {
    "label": "smollerGraph's architecture",
    "columns": ["Ways in", "Answers", "Engine", "Graph", "Records", "Pages"],
    "gaps": [48, 84, 52, 52, 52],
    "height": 572,
    "nodes": [
        {"id": "cli", "col": 0, "y": 112, "title": "sg", "sub": "the command line", "page": "building.md"},
        {"id": "project", "col": 0, "y": 203, "title": "Your project", "sub": "FetchContent", "page": "library.md"},
        {"id": "ui", "col": 0, "y": 300, "title": "The UI", "sub": "D3 on a canvas", "page": "ui.md"},
        {"id": "explorer", "col": 0, "y": 400, "title": "The explorer", "sub": "in a browser", "page": "ui.md#in-a-browser"},
        {"id": "serve", "col": 1, "y": 300, "title": "sg serve", "sub": "HTTP and JSON", "page": "api/library.md#server"},
        {"id": "web", "col": 1, "y": 400, "title": "In the page", "sub": "WebAssembly", "page": "decisions/0023-the-explorer-in-a-browser.md"},
        {"id": "lexer", "col": 2, "y": 112, "title": "Lexer", "sub": "words and symbols", "page": "api/cypher.md#include-smollergraph-lexer-h", "group": "cypher"},
        {"id": "parser", "col": 2, "y": 178, "title": "Parser", "sub": "patterns", "page": "api/cypher.md#include-smollergraph-parser-h", "group": "cypher"},
        {"id": "plan", "col": 2, "y": 244, "title": "Plan", "sub": "Neo4j's operators", "page": "api/cypher.md#include-smollergraph-plan-h", "group": "cypher"},
        {"id": "query", "col": 2, "y": 310, "title": "Query", "sub": "walks and paths", "page": "api/cypher.md#include-smollergraph-query-h", "group": "cypher"},
        {"id": "facts", "col": 2, "y": 400, "title": "Facts", "sub": "a pattern a line", "page": "sample-graphs.md#the-facts-file"},
        {"id": "embed", "col": 2, "y": 466, "title": "Embeddings", "sub": "FastRP", "page": "decisions/0020-embeddings-with-fastrp.md"},
        {"id": "export", "col": 2, "y": 532, "title": "Export", "sub": "for PyTorch", "page": "decisions/0021-machine-learning-outside-the-database.md"},
        {"id": "graph", "col": 3, "y": 203, "title": "Graph", "sub": "nodes, relationships", "page": "api/storage.md#graph"},
        {"id": "tokens", "col": 4, "y": 112, "title": "Token store", "sub": "labels and types", "page": "decisions/0017-tokens-and-two-chains.md"},
        {"id": "records", "col": 4, "y": 203, "title": "Record file", "sub": "fixed-size records", "page": "api/storage.md#recordfile"},
        {"id": "names", "col": 4, "y": 300, "title": "Name index", "sub": "a B+ tree", "page": "decisions/0012-a-b-plus-tree-for-names.md"},
        {"id": "pool", "col": 5, "y": 203, "title": "Buffer pool", "sub": "pages in memory", "page": "decisions/0011-a-buffer-pool-of-our-own.md"},
        {"id": "pager", "col": 5, "y": 290, "title": "Pager", "sub": "pages of 4 KiB", "page": "api/storage.md#pager"},
        {"id": "folder", "col": 5, "y": 377, "title": "On disk", "sub": "a file for each kind", "page": "decisions/0007-fixed-size-records-in-pages-of-4-kib.md"},
    ],
    "groups": [
        {"id": "cypher", "title": "Cypher", "label": "Cypher", "page": "decisions/0013-a-subset-of-cypher.md"},
    ],
    # Track name to (following column, distance before it).
    "tracks": {
        "export": (2, 70),
        "embed": (2, 56),
        "facts": (2, 42),
        "cypher": (2, 28),
        "graph": (3, 22),
        "out": (4, 26),
        "pool": (5, 26),
    },
    "edges": [
        {"a": "cli", "b": "cypher", "track": "cypher"},
        {"a": "project", "b": "cypher"},
        {"a": "serve", "b": "cypher", "track": "cypher"},
        {"a": "web", "b": "cypher", "track": "cypher"},
        {"a": "cli", "b": "facts", "track": "facts"},
        {"a": "web", "b": "facts"},
        {"a": "cli", "b": "embed", "track": "embed"},
        {"a": "serve", "b": "embed", "track": "embed"},
        {"a": "web", "b": "embed", "track": "embed"},
        {"a": "cli", "b": "export", "track": "export"},
        {"a": "ui", "b": "serve"},
        {"a": "explorer", "b": "web"},
        {"a": "lexer", "b": "parser", "down": True},
        {"a": "parser", "b": "plan", "down": True},
        {"a": "plan", "b": "query", "down": True},
        {"a": "cypher", "b": "graph"},
        {"a": "facts", "b": "graph", "track": "graph"},
        {"a": "embed", "b": "graph", "track": "graph"},
        {"a": "export", "b": "graph", "track": "graph"},
        {"a": "graph", "b": "tokens", "track": "out"},
        {"a": "graph", "b": "records"},
        {"a": "graph", "b": "names", "track": "out"},
        {"a": "tokens", "b": "records", "down": True},
        {"a": "records", "b": "pool"},
        {"a": "names", "b": "pool", "track": "pool"},
        {"a": "pool", "b": "pager", "down": True},
        {"a": "pager", "b": "folder", "down": True},
    ],
}

DIAGRAMS = {"database": DATABASE}

# "spread" is the distance between lanes.
FLOWS = {
    "query": {
        "label": "What a Cypher query goes through",
        "spread": 200,
        "lanes": [
            {"id": "page", "title": "The page", "sub": "ui/app.js", "page": "ui.md"},
            {"id": "server", "title": "sg serve", "sub": "src/server.cc", "page": "api/library.md#server"},
            {"id": "cypher", "title": "Cypher", "sub": "src/parser.cc, plan.cc", "page": "api/cypher.md"},
            {"id": "graph", "title": "Graph", "sub": "src/graph.cc", "page": "api/storage.md#graph"},
            {"id": "pool", "title": "Buffer pool", "sub": "src/buffer_pool.cc", "page": "api/storage.md#bufferpool"},
        ],
        "steps": [
            [{"from": "page", "to": "server", "title": "GET /api/query", "sub": "with the query's text"}],
            [{"from": "server", "to": "cypher", "title": "Parse", "sub": "tokens, then a Query"}],
            [{"at": "cypher", "title": "PlanQuery", "sub": "from the cheapest node"}],
            [{"from": "cypher", "to": "graph", "title": "Find", "sub": "a node by name"}],
            [{"from": "graph", "to": "pool", "title": "Fetch", "sub": "pages of the B+ tree"}],
            [{"at": "pool", "title": "Reads the page", "sub": "if no frame has it"}],
            [{"from": "cypher", "to": "graph", "title": "Hops", "sub": "a node's relationships"}],
            [{"from": "graph", "to": "pool", "title": "Fetch", "sub": "each record on the chain"}],
            [{"from": "cypher", "to": "server", "title": "Result", "sub": "the columns and rows"}],
            [{"from": "server", "to": "page", "title": "JSON", "sub": "with the time and pages read"}],
            [{"at": "page", "title": "Draws the graph", "sub": "up to 500 nodes"}],
        ],
    },
}


def _layout(d):
    """Returns the x of the columns, (x, y, w, h) per box and group, and the x of the tracks."""
    xs = [0]
    for gap in d["gaps"]:
        xs.append(xs[-1] + W + gap)
    box = {n["id"]: (xs[n["col"]], n["y"] - H / 2, W, H) for n in d["nodes"]}
    for g in d["groups"]:
        inside = [box[n["id"]] for n in d["nodes"] if n.get("group") == g["id"]]
        x0 = min(b[0] for b in inside) - PAD
        x1 = max(b[0] + b[2] for b in inside) + PAD
        y0 = min(b[1] for b in inside) - (LABEL if g.get("label") else PAD)
        y1 = max(b[1] + b[3] for b in inside) + PAD
        box[g["id"]] = (x0, y0, x1 - x0, y1 - y0)
    tracks = {name: xs[col] - back for name, (col, back) in d["tracks"].items()}
    return xs, box, tracks


def _route(e, box, tracks, groups):
    """Corner points of a line from box a to box b."""
    a, b = box[e["a"]], box[e["b"]]
    if e.get("down"):
        x = (a[0] + a[2] / 2) if a[2] <= b[2] else (b[0] + b[2] / 2)
        return [(x, a[1] + a[3]), (x, b[1])]
    ya, yb = a[1] + a[3] / 2, b[1] + b[3] / 2
    if "track" not in e:
        # Horizontal line at the height of the box, since a group's side spans a range.
        y = yb if e["a"] in groups and e["b"] not in groups else ya
        return [(a[0] + a[2], y), (b[0], y)]
    start = (a[0] + a[2], ya)
    x = tracks[e["track"]]
    return [start, (x, ya), (x, yb), (b[0], yb)]


def _num(v):
    return f"{v:g}"


def _path(pts):
    """SVG path with rounded corners. The radius is limited by the shorter segment."""
    clean = [p for i, p in enumerate(pts) if i == 0 or p != pts[i - 1]]
    d = f"M{_num(clean[0][0])},{_num(clean[0][1])}"
    for i in range(1, len(clean) - 1):
        p0, p1, p2 = clean[i - 1], clean[i], clean[i + 1]
        l1 = ((p1[0] - p0[0]) ** 2 + (p1[1] - p0[1]) ** 2) ** 0.5
        l2 = ((p2[0] - p1[0]) ** 2 + (p2[1] - p1[1]) ** 2) ** 0.5
        r = min(R, l1 / 2, l2 / 2)
        a = (p1[0] - (p1[0] - p0[0]) / l1 * r, p1[1] - (p1[1] - p0[1]) / l1 * r)
        b = (p1[0] + (p2[0] - p1[0]) / l2 * r, p1[1] + (p2[1] - p1[1]) / l2 * r)
        d += f" L{_num(a[0])},{_num(a[1])} Q{_num(p1[0])},{_num(p1[1])} {_num(b[0])},{_num(b[1])}"
    return d + f" L{_num(clean[-1][0])},{_num(clean[-1][1])}"


def _box(b, r, name=""):
    """A box with rounded corners."""
    x, y, w, h = (_num(v) for v in b)
    kind = f' class="{name}"' if name else ""
    return f'<rect{kind} x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}"/>'


def _href(thing, link):
    return thing["url"] if "url" in thing else link(thing["page"])


def svg(name, link):
    """Renders a diagram. link maps a page such as ui.md#in-a-browser to a URL.

    Uses xlink:href, because Material's instant navigation assigns to href, which is read-only on
    SVG links and throws."""
    d = DIAGRAMS[name]
    xs, box, tracks = _layout(d)
    groups = {g["id"] for g in d["groups"]}
    lines = [(e, _route(e, box, tracks, groups)) for e in d["edges"]]
    left = min(-24, *(b[0] - 12 for b in box.values()))
    right = max(xs[-1] + W + 24, *(x + 12 for _, pts in lines for x, _ in pts))
    out = [
        f'<svg class="graph" viewBox="{_num(left)} 0 {_num(right - left)} {d["height"]}" '
        f'role="group" aria-label="{escape(d["label"])}">'
    ]
    for i, column in enumerate(d["columns"]):
        out.append(f'<text class="col" x="{_num(xs[i] + W / 2)}" y="18" text-anchor="middle">{escape(column)}</text>')
    for g in d["groups"]:
        b = box[g["id"]]
        label = f'<text x="{_num(b[0] + 12)}" y="{_num(b[1] + 17)}">{escape(g["label"])}</text>' if g.get("label") else ""
        out.append(
            f'<a class="group" xlink:href="{escape(_href(g, link))}" data-id="{g["id"]}" aria-label="{escape(g["title"])}">'
            f"{_box(b, 12)}{label}</a>"
        )
    out.append('<g class="edges">')
    for e, pts in lines:
        out.append(f'<path class="edge" d="{_path(pts)}" data-a="{e["a"]}" data-b="{e["b"]}"/>')
    out.append("</g>")
    ports = dict.fromkeys(p for _, pts in lines for p in (pts[0], pts[-1]))
    out.append('<g class="ports">' + "".join(f'<circle cx="{_num(x)}" cy="{_num(y)}" r="3.2"/>' for x, y in ports) + "</g>")
    for n in d["nodes"]:
        b = box[n["id"]]
        group = f' data-group="{n["group"]}"' if n.get("group") else ""
        out.append(
            f'<a class="node" xlink:href="{escape(_href(n, link))}" data-id="{n["id"]}"{group} '
            f'aria-label="{escape(n["title"])}, {escape(n["sub"])}">'
            f"{_box(b, 10, 'face')}"
            f'<text class="title" x="{_num(b[0] + 14)}" y="{_num(n["y"] - 2)}">{escape(n["title"])}</text>'
            f'<text class="sub" x="{_num(b[0] + 14)}" y="{_num(n["y"] + 14)}">{escape(n["sub"])}</text></a>'
        )
    out.append("</svg>")
    return "".join(out)


WORK, TALL = 184, 44  # Size of a box for work in a lane.
HEAD = 30  # Middle of the boxes on top of the lanes.


def _rows(d):
    """The height of each step's middle, and of the end of the lanes."""
    y, ys = HEAD + H / 2 + 16, []
    for step in d["steps"]:
        half = 30 if any("at" in part for part in step) else 27
        ys.append(y + half)
        y += 2 * half
    return ys, y + 6


def flow(name, link):
    """Renders a flow, with the classes of svg() and those of the lanes, steps and arrows."""
    d = FLOWS[name]
    side = (WORK if any("at" in part for step in d["steps"] for part in step) else W) / 2
    x = {lane["id"]: side + i * d["spread"] for i, lane in enumerate(d["lanes"])}
    ys, end = _rows(d)
    margin = 14
    width = max(x.values()) + side + 2 * margin
    out = [
        f'<svg class="graph flow" viewBox="{-margin} 0 {_num(width)} {_num(end + 4)}" role="group" aria-label="{escape(d["label"])}">',
        '<g class="lives">' + "".join(f'<path class="life" d="M{_num(at)},{HEAD + H / 2:g} V{_num(end)}"/>' for at in x.values()) + "</g>",
        '<g class="edges">',
    ]
    for i, (step, y) in enumerate(zip(d["steps"], ys), 1):
        for part in step:
            if "from" in part:
                a, b = x[part["from"]], x[part["to"]]
                way = 1 if b > a else -1
                out.append(f'<path class="edge" d="M{_num(a)},{_num(y)} H{_num(b - 9 * way)}" data-step="{i}" data-a="{part["from"]}" data-b="{part["to"]}"/>')
    out.append("</g>")
    for i, (step, y) in enumerate(zip(d["steps"], ys), 1):
        counts = {}
        out.append(f'<g class="step" data-step="{i}">')
        for part in step:
            title, sub = escape(part["title"]), escape(part["sub"])
            if "at" in part:
                left, top = x[part["at"]] - WORK / 2, y - TALL / 2
                out.append(
                    f'<g class="work" data-at="{part["at"]}">'
                    f"{_box((left, top, WORK, TALL), 8, 'face')}"
                    f'<text class="title" x="{_num(left + 18)}" y="{_num(y - 3)}">{title}</text>'
                    f'<text class="sub" x="{_num(left + 18)}" y="{_num(y + 13)}">{sub}</text></g>'
                )
                counts[left] = None
                continue
            a, b = x[part["from"]], x[part["to"]]
            way = 1 if b > a else -1
            # Centered on the gap beside the sender, off the lanes that a long line crosses.
            middle = a + way * d["spread"] / 2
            out.append(
                f'<polygon class="tip" points="{_num(b - way)},{_num(y)} {_num(b - 11 * way)},{_num(y - 5)} {_num(b - 11 * way)},{_num(y + 5)}"/>'
                f'<text class="title" x="{_num(middle)}" y="{_num(y - 7)}" text-anchor="middle">{title}</text>'
                f'<text class="sub" x="{_num(middle)}" y="{_num(y + 16)}" text-anchor="middle">{sub}</text>'
            )
            counts[a] = None
        for at in counts:
            out.append(f'<circle class="count" cx="{_num(at)}" cy="{_num(y)}" r="9.5"/><text class="number" x="{_num(at)}" y="{_num(y + 3.8)}" text-anchor="middle">{i}</text>')
        out.append("</g>")
    for lane in d["lanes"]:
        b = (x[lane["id"]] - W / 2, HEAD - H / 2, W, H)
        out.append(
            f'<a class="node" xlink:href="{escape(_href(lane, link))}" data-id="{lane["id"]}" aria-label="{escape(lane["title"])}, {escape(lane["sub"])}">'
            f"{_box(b, 10, 'face')}"
            f'<text class="title" x="{_num(b[0] + 14)}" y="{HEAD - 2}">{escape(lane["title"])}</text>'
            f'<text class="sub" x="{_num(b[0] + 14)}" y="{HEAD + 14}">{escape(lane["sub"])}</text></a>'
        )
    out.append("</svg>")
    return "".join(out)


def steps(name):
    """The steps of a flow as (where, title, sub) per part, for the list shown on phones."""
    d = FLOWS[name]
    title = {lane["id"]: lane["title"] for lane in d["lanes"]}
    return [
        [(title[part["at"]] if "at" in part else f'{title[part["from"]]} to {title[part["to"]]}', part["title"], part["sub"]) for part in step]
        for step in d["steps"]
    ]


def columns(name, link):
    """Boxes by column, for the list shown on phones."""
    d = DIAGRAMS[name]
    listed = []
    for i, column in enumerate(d["columns"]):
        items = [{"title": n["title"], "sub": n["sub"], "href": _href(n, link)} for n in d["nodes"] if n["col"] == i]
        if column or not listed:
            listed.append({"name": column, "items": items})
        else:  # A column without a name goes with the one before it.
            listed[-1]["items"] += items
    return listed


def html(name, link):
    """HTML for the docs, the SVG plus the list for phones."""
    if name in FLOWS:
        rows = "".join(
            "<li>" + "".join(f"<span><b>{escape(title)}</b>, {escape(sub)}<small>{escape(where)}</small></span>" for where, title, sub in step) + "</li>"
            for step in steps(name)
        )
        return (
            f'<div class="docs-diagram" data-diagram="{name}"><div class="docs-diagram-scroll" data-search-exclude>{flow(name, link)}</div>'
            f'<ol class="docs-diagram-list docs-diagram-steps" data-search-exclude>{rows}</ol></div>'
        )
    items = "".join(
        f'<li><span class="docs-diagram-col">{escape(c["name"])}</span><span class="docs-diagram-chips">'
        + "".join(f'<a href="{escape(i["href"])}">{escape(i["title"])}<small>{escape(i["sub"])}</small></a>' for i in c["items"])
        + "</span></li>"
        for c in columns(name, link)
    )
    return (
        f'<div class="docs-diagram" data-diagram="{name}"><div class="docs-diagram-scroll" data-search-exclude>{svg(name, link)}</div>'
        f'<ol class="docs-diagram-list" data-search-exclude>{items}</ol></div>'
    )
