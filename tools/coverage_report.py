"""Turns llvm-cov's report, as tools/coverage.sh writes it, into pages that
look like the docs: a summary, index.html, with the totals, a line for
each episode's coverage, and a bar for each file, which links to llvm-cov's
page for it, restyled, and a badge, as badge.svg for the README and as
badge.json for the website, where shields.io draws it.

    python3 tools/coverage_report.py coverage

It reads summary.json and llvm-cov/ in that folder, the episodes' numbers in
docs/coverage/history.csv, and the version in CMakeLists.txt.
"""

import csv
import html
import json
import re
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DOCS = "https://smollergraph.github.io/"
FONTS = ("https://fonts.googleapis.com/css2?family=Inter:wght@400;600"
         "&family=JetBrains+Mono:wght@500;700&display=swap")
CODE = "https://github.com/smollerGraph/smollerGraph"


def percent(part):
    """A share of a summary's count, as a percentage, or None for no count."""
    return 100 * part["covered"] / part["count"] if part["count"] else None


def shown(value):
    """A percentage as the page shows it, with one decimal, or a dash."""
    return "–" if value is None else f"{value:.1f}%"


def episodes(totals, version):
    """Each episode's line coverage, from history.csv, and this build's, as
    (episode, percent, lines) tuples. This build is the episode its version
    says, as in 0.22.0 for episode 22."""
    rows = {}
    with open(ROOT / "docs" / "coverage" / "history.csv") as file:
        for row in csv.DictReader(file):
            lines = int(row["lines"])
            rows[int(row["episode"])] = (
                100 * int(row["lines_covered"]) / lines, lines)
    rows[int(version.split(".")[1])] = (
        percent(totals["lines"]), totals["lines"]["count"])
    return [(episode, *rows[episode]) for episode in sorted(rows)]


def trend(points):
    """A line chart of line coverage by episode, as SVG, with each point's
    numbers in a tooltip."""
    width, height = 720, 240
    left, right, top, bottom = 44, 16, 16, 34
    low = min(10 * int(value // 10) for _, value, _ in points)
    first, last = points[0][0], points[-1][0]

    def x(episode):
        return left + (episode - first) / max(last - first, 1) * (
            width - left - right)

    def y(value):
        return top + (100 - value) / (100 - low) * (height - top - bottom)

    parts = [f'<svg class="trend" viewBox="0 0 {width} {height}" '
             'role="img" aria-label="Line coverage at the end of each '
             'episode">']
    for value in range(low, 101, 10):
        parts.append(f'<line class="grid" x1="{left}" x2="{width - right}" '
                     f'y1="{y(value):.1f}" y2="{y(value):.1f}"/>'
                     f'<text class="axis" x="{left - 8}" y="{y(value) + 4:.1f}"'
                     f' text-anchor="end">{value}%</text>')
    for episode, _, _ in points:
        if episode == first or episode == last or episode % 5 == 0:
            parts.append(f'<text class="axis" x="{x(episode):.1f}" '
                         f'y="{height - 12}" text-anchor="middle">'
                         f'{episode}</text>')
    path = " ".join(f"{'M' if i == 0 else 'L'}{x(e):.1f},{y(v):.1f}"
                    for i, (e, v, _) in enumerate(points))
    parts.append(f'<path class="line" d="{path}"/>')
    for episode, value, lines in points:
        # The dot is small, and the circle around it is what the pointer
        # finds, with the episode's numbers in its tooltip.
        parts.append(f'<g class="point"><circle class="dot" '
                     f'cx="{x(episode):.1f}" cy="{y(value):.1f}" r="4"/>'
                     f'<circle class="hit" cx="{x(episode):.1f}" '
                     f'cy="{y(value):.1f}" r="12"><title>Episode {episode}: '
                     f'{value:.1f}% of {lines:,} lines</title></circle></g>')
    episode, value, _ = points[-1]
    parts.append(f'<text class="label" x="{x(episode) - 8:.1f}" '
                 f'y="{y(value) - 10:.1f}" text-anchor="end">'
                 f'{value:.1f}%</text>')
    parts.append("</svg>")
    return "".join(parts)


def files_table(files, out):
    """A row for each of our files, with a bar for its lines, grouped by
    folder, each name linking to llvm-cov's page for it."""
    rows = []
    folder = None
    for file in sorted(files, key=lambda file: file["filename"]):
        name = Path(file["filename"])
        relative = name.relative_to(ROOT) if name.is_relative_to(ROOT) else name
        if str(relative.parent) != folder:
            folder = str(relative.parent)
            rows.append(f'<tr class="folder"><th colspan="4">{folder}/</th>'
                        "</tr>")
        lines = file["summary"]["lines"]
        branches = file["summary"]["branches"]
        share = percent(lines) or 0
        # llvm-cov names each file's page after its whole path.
        page = f"llvm-cov/coverage{name.as_posix()}.html"
        if not (out / page).exists():
            page = None
        title = html.escape(relative.name)
        link = f'<a href="{page}">{title}</a>' if page else title
        rows.append(
            f"<tr><td>{link}</td>"
            f'<td><div class="bar" title="{lines["covered"]:,} of '
            f'{lines["count"]:,} lines"><div style="width: {share:.1f}%">'
            f"</div></div></td>"
            f'<td class="number">{shown(percent(lines))}<small>'
            f'{lines["covered"]:,} of {lines["count"]:,}</small></td>'
            f'<td class="number">{shown(percent(branches))}</td></tr>')
    return "\n".join(rows)


def badge(value):
    """A badge, like those the README's CI badge comes from, that says the
    coverage of lines, in green from 90%, yellow from 75%, and red below."""
    text = f"{value:.0f}%"
    colour = "#4c1" if value >= 90 else "#dfb317" if value >= 75 else "#e05d44"
    # Verdana at 11 pixels is about 7 pixels a character.
    label_width, value_width = 63, 7 * len(text) + 10
    width = label_width + value_width
    return f"""<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="20" role="img" aria-label="coverage: {text}">
<title>coverage: {text}</title>
<linearGradient id="s" x2="0" y2="100%"><stop offset="0" stop-color="#bbb" stop-opacity=".1"/><stop offset="1" stop-opacity=".1"/></linearGradient>
<clipPath id="r"><rect width="{width}" height="20" rx="3" fill="#fff"/></clipPath>
<g clip-path="url(#r)"><rect width="{label_width}" height="20" fill="#555"/><rect x="{label_width}" width="{value_width}" height="20" fill="{colour}"/><rect width="{width}" height="20" fill="url(#s)"/></g>
<g fill="#fff" text-anchor="middle" font-family="Verdana,Geneva,DejaVu Sans,sans-serif" font-size="11">
<text x="{label_width / 2}" y="15" fill="#010101" fill-opacity=".3">coverage</text><text x="{label_width / 2}" y="14">coverage</text>
<text x="{label_width + value_width / 2}" y="15" fill="#010101" fill-opacity=".3">{text}</text><text x="{label_width + value_width / 2}" y="14">{text}</text>
</g></svg>
"""


def badge_data(value):
    """The badge's text and color, for shields.io's endpoint badge."""
    color = "c8f169" if value >= 90 else "yellow" if value >= 75 else "red"
    return json.dumps({"schemaVersion": 1, "label": "coverage",
                       "message": f"{value:.0f}%", "color": color}) + "\n"


def restyle(out):
    """Gives llvm-cov's pages the docs' look, and a way back to the summary."""
    pages = out / "llvm-cov"
    with open(pages / "style.css", "a") as style:
        style.write((ROOT / "docs" / "coverage" / "llvm-cov.css").read_text())
    for page in pages.rglob("*.html"):
        back = "../" * (len(page.relative_to(out).parts) - 1)
        text = page.read_text()
        # The docs' fonts, which the stylesheet names.
        text = text.replace("</head>", f'<link rel="stylesheet" href="{FONTS}"></head>', 1)
        text = text.replace(
            "<body>",
            f'<body><nav class="docs"><a href="{DOCS}">smollerGraph</a> › '
            f'<a href="{back}index.html">Test coverage</a></nav>', 1)
        # Each file by its path in the repository, as in src/plan.cc.
        text = text.replace(f"<pre>{ROOT.as_posix()}/", "<pre>")
        page.write_text(text)


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "coverage").resolve()
    summary = json.loads((out / "summary.json").read_text())["data"][0]
    totals = summary["totals"]
    version = re.search(r"project\(smollergraph VERSION ([0-9.]+)",
                        (ROOT / "CMakeLists.txt").read_text()).group(1)
    template = (ROOT / "docs" / "coverage" / "index.html").read_text()
    stats = {
        name: (shown(percent(totals[name])),
               f'{totals[name]["covered"]:,} of {totals[name]["count"]:,}')
        for name in ("lines", "branches", "functions")
    }
    page = template
    for key, value in {
        "version": version,
        "date": datetime.now(timezone.utc).strftime("%-d %B %Y"),
        "docs": DOCS,
        "code": CODE,
        "lines": stats["lines"][0],
        "lines_of": stats["lines"][1],
        "branches": stats["branches"][0],
        "branches_of": stats["branches"][1],
        "functions": stats["functions"][0],
        "functions_of": stats["functions"][1],
        "trend": trend(episodes(totals, version)),
        "files": files_table(summary["files"], out),
    }.items():
        page = page.replace("{{" + key + "}}", value)
    (out / "index.html").write_text(page)
    (out / "badge.svg").write_text(badge(percent(totals["lines"])))
    (out / "badge.json").write_text(badge_data(percent(totals["lines"])))
    restyle(out)


if __name__ == "__main__":
    main()
