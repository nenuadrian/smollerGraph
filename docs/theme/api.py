"""The C++ API reference, made from the comments in the headers as the docs build, into pages of the
docs site itself. Doxygen reads the headers into XML, and this turns what's documented in it into a
page for each area of the code that docs/theme/api.yml names, in the order of its headers, each
entry with a link to its line on GitHub. The guide pages link to entries with api: links, and each
guide page that an area names gets an "In the code" section with that area's headers.

hooks.py calls make() as the build starts, link() for a page's api: links, and in_the_code() for its
section."""

import posixpath
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from dataclasses import dataclass, field
from fnmatch import fnmatch
from pathlib import Path

import yaml

GITHUB = "https://github.com/smollerGraph/smollerGraph/blob/main/"
# The code that the reference covers, from the root of the repository: the library's headers.
SOURCES = ["include"]
# The namespace all of it is in, which the reference leaves off names.
NAMESPACE = "smollergraph"

DOXYFILE = """\
INPUT                = {inputs}
STRIP_FROM_PATH      = {root}
OUTPUT_DIRECTORY     = {out}
RECURSIVE            = YES
FILE_PATTERNS        = *.h
EXCLUDE_PATTERNS     = */third_party/*
GENERATE_HTML        = NO
GENERATE_LATEX       = NO
GENERATE_XML         = YES
XML_PROGRAMLISTING   = NO
AUTOLINK_SUPPORT     = NO
JAVADOC_AUTOBRIEF    = YES
# Our comments start with two slashes, as Google's style guide writes them, and Doxygen reads those with
# three, so each comment that starts a line in a header gets its third.
FILTER_PATTERNS      = "*.h=sed -E 's#^ *//#&/#'"
EXTRACT_PRIVATE      = YES
QUIET                = YES
WARNINGS             = NO
WARN_IF_UNDOCUMENTED = NO
"""

KINDS = {"class", "struct", "union"}
MEMBERS = {"function", "variable", "enum", "typedef", "define"}


@dataclass
class Entry:
    """A class, or a function, variable, enum or alias outside one, with its members."""

    kind: str
    name: str
    header: str
    line: int
    signature: str
    text: str
    anchor: str = ""
    members: list = field(default_factory=list)
    meta: str = ""


@dataclass
class Area:
    page: str
    title: str
    guide: str
    intro: str
    patterns: list
    section: str
    headers: dict = field(default_factory=dict)


class Api:
    def __init__(self):
        self.sections = []
        self.areas = []
        # A name, such as Server::Broadcast or Broadcast, to where its entries are, as (page, anchor).
        self.symbols = {}
        self.problems = []


def run_doxygen(root, out):
    doxyfile = Path(out) / "Doxyfile"
    doxyfile.write_text(
        DOXYFILE.format(
            inputs=" ".join(str(root / s) for s in SOURCES if (root / s).is_dir()),
            root=f"{root}/",
            out=out,
        ),
        encoding="utf-8",
    )
    subprocess.run(["doxygen", str(doxyfile)], check=True, capture_output=True)
    return Path(out) / "xml"


def short(name):
    """A name without the namespace, which all of the code is in, spaced as the code is."""
    name = re.sub(rf"\b{NAMESPACE}::", "", name)
    name = re.sub(r"<\s+", "<", name)
    name = re.sub(r"\s+>", ">", name)
    name = re.sub(r"\s+([&*]+)(?=\w)", r"\1 ", name)
    return re.sub(r"\s+([&*]+)", r"\1", name)


# Text, as Markdown that shows it as it is.
def plain(text):
    text = re.sub(r"([\\`*_\[\]])", r"\\\1", text)
    return text.replace("<", "&lt;")


class Writer:
    """Doxygen's description XML, as Markdown."""

    def __init__(self, api, page):
        self.api = api
        self.page = page

    def code(self, text):
        target = self.api.find(text.removesuffix("()"), self.page)
        if "`" in text:
            return f"<code>{plain(text)}</code>"
        if target:
            return f"[`{text}`]({target})"
        return f"`{text}`"

    def inline(self, el):
        out = [plain(el.text or "")]
        for child in el:
            tag = child.tag
            if tag == "computeroutput":
                out.append(self.code("".join(child.itertext())))
            elif tag in ("bold", "emphasis"):
                mark = "**" if tag == "bold" else "*"
                out.append(mark + self.inline(child).strip() + mark)
            elif tag == "ulink":
                out.append(f"[{self.inline(child)}]({child.get('url')})")
            elif tag == "linebreak":
                out.append(" ")
            elif tag == "ndash":
                out.append("–")
            elif tag == "mdash":
                out.append("—")
            elif tag in ("itemizedlist", "orderedlist", "programlisting", "simplesect", "parameterlist"):
                pass
            else:
                out.append(self.inline(child))
            out.append(plain(child.tail or ""))
        return "".join(out)

    def blocks(self, el):
        """The paragraphs, lists and code of a description."""
        if el is None:
            return []
        out = []
        for para in el.iter("para"):
            text = re.sub(r"\s+", " ", self.inline(para)).strip()
            if text:
                out.append(re.sub(r"^(#+|\d+\.|[-+>])", r"\\\1", text))
            for lst in para:
                if lst.tag in ("itemizedlist", "orderedlist"):
                    items = []
                    for i, item in enumerate(lst.findall("listitem"), 1):
                        body = " ".join(
                            re.sub(r"\s+", " ", self.inline(p)).strip() for p in item.findall("para")
                        )
                        items.append(("- " if lst.tag == "itemizedlist" else f"{i}. ") + body)
                    out.append("\n".join(items))
                elif lst.tag == "programlisting":
                    lines = ["".join(line.itertext()) for line in lst.findall("codeline")]
                    out.append("```cpp\n" + "\n".join(lines) + "\n```")
        return out

    def describe(self, node):
        """A member's or a class's description: the brief, then the rest."""
        parts = []
        for tag in ("briefdescription", "detaileddescription", "inbodydescription"):
            parts += self.blocks(node.find(tag))
        # A paragraph inside a list item is read again by iter(), so keep each once.
        seen, unique = set(), []
        for p in parts:
            if p not in seen:
                seen.add(p)
                unique.append(p)
        return "\n\n".join(unique)


def text_of(node, tag):
    el = node.find(tag)
    return re.sub(r"\s+", " ", "".join(el.itertext())).strip() if el is not None else ""


def documented(node):
    return any(text_of(node, t) for t in ("briefdescription", "detaileddescription", "inbodydescription"))


def signature(member):
    kind = member.get("kind")
    name = text_of(member, "name")
    kind_type = short(text_of(member, "type")).replace(" *", "*").replace(" &", "&")
    if kind == "function":
        args = short(text_of(member, "argsstring"))
        prefix = "static " if member.get("static") == "yes" and "static" not in kind_type else ""
        return f"{prefix}{kind_type} {name}{args}".strip()
    if kind == "variable":
        init = short(text_of(member, "initializer"))
        init = init if init.startswith("{") else f" {init}"
        init = init if init and len(init) <= 48 and "\n" not in init else ""
        prefix = "static " if member.get("static") == "yes" and "static" not in kind_type else ""
        return f"{prefix}{kind_type} {name}{short(text_of(member, 'argsstring'))}{init}".strip()
    if kind == "enum":
        strong = "enum class" if member.get("strong") == "yes" else "enum"
        return f"{strong} {name}"
    if kind == "typedef":
        definition = short(text_of(member, "definition"))
        if definition.startswith("using "):
            return re.sub(r"^using (\w+::)*", "using ", definition)
        return f"using {name} = {kind_type}"
    if kind == "define":
        return f"#define {name}"
    return name


def slug(text):
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


def load(config_file):
    """The areas, from api.yml, before Doxygen has read the code."""
    api = Api()
    spec = yaml.safe_load(Path(config_file).read_text(encoding="utf-8"))
    for section in spec["sections"]:
        api.sections.append({"title": section["title"], "summary": section["summary"], "areas": []})
        for a in section["areas"]:
            area = Area(
                page=a["page"],
                title=a["title"],
                guide=a["guide"],
                intro=a["intro"],
                patterns=a["headers"],
                section=section["title"],
            )
            api.areas.append(area)
            api.sections[-1]["areas"].append(area)
    return api


def order(area, header):
    stem = header.removesuffix(".h")
    for i, pattern in enumerate(area.patterns):
        if fnmatch(stem, pattern):
            return (i, stem)
    return (len(area.patterns), stem)


def area_of(api, header):
    stem = header.removesuffix(".h")
    found = [a for a in api.areas if any(fnmatch(stem, p) for p in a.patterns)]
    if len(found) != 1:
        where = " and ".join(a.page for a in found) or "no area"
        api.problems.append(f"{header} is in {where} of docs/theme/api.yml, where it needs one")
        return found[0] if found else None
    return found[0]


def read(api, xml):
    """Each documented entry, under its header, in its area."""
    index = ET.parse(xml / "index.xml").getroot()
    entries = {}  # Its id, to what it is, for the classes' members and nested classes.

    def place(entry):
        area = area_of(api, entry.header)
        if area is not None:
            area.headers.setdefault(entry.header, []).append(entry)

    seen = set()
    for compound in index:
        kind = compound.get("kind")
        if kind not in KINDS | {"namespace", "file"}:
            continue
        root = ET.parse(xml / f"{compound.get('refid')}.xml").getroot().find("compounddef")
        name = short(text_of(root, "compoundname"))
        if "@" in name or name.startswith("std::"):
            continue
        if kind in KINDS:
            location = root.find("location")
            header = location.get("file")
            if not header.endswith(".h"):
                continue
            members = []
            for section in root.findall("sectiondef"):
                for member in section.findall("memberdef"):
                    if member.get("kind") in MEMBERS and (documented(member) or enum_documented(member)):
                        members.append(member)
            if not documented(root) and not members:
                continue
            # In the order of the header, whatever each member's access.
            members.sort(key=lambda member: int(member.find("location").get("line")))
            meta = []
            template = root.find("templateparamlist")
            if template is not None:
                params = ", ".join(
                    short(text_of(p, "type") + " " + text_of(p, "declname")).strip()
                    for p in template.findall("param")
                )
                meta.append(f"template &lt;{plain(params)}&gt;")
            bases = [short("".join(b.itertext()).strip()) for b in root.findall("basecompoundref") if b.get("prot") == "public"]
            entry = Entry(
                kind=kind,
                name=name,
                header=header,
                line=int(location.get("line")),
                signature=f"{kind} {name}",
                text="",
                members=members,
                meta=" ".join(meta),
            )
            entry.node = root
            entry.bases = bases
            entries[compound.get("refid")] = entry
            place(entry)
        else:
            for section in root.findall("sectiondef"):
                for member in section.findall("memberdef"):
                    if member.get("id") in seen or member.get("kind") not in MEMBERS:
                        continue
                    seen.add(member.get("id"))
                    location = member.find("location")
                    header = location.get("file")
                    if not header.endswith(".h") or not (documented(member) or enum_documented(member)):
                        continue
                    if member.get("kind") == "define":
                        continue
                    scope = name if kind == "namespace" and name != NAMESPACE else ""
                    entry = Entry(
                        kind=member.get("kind"),
                        name=(scope + "::" if scope else "") + text_of(member, "name"),
                        header=header,
                        line=int(location.get("line")),
                        signature=signature(member),
                        text="",
                    )
                    entry.node = member
                    place(entry)
    return entries


def enum_documented(member):
    return member.get("kind") == "enum" and any(documented(v) for v in member.findall("enumvalue"))


def anchors(api):
    """An anchor for each entry and member, unique on its page, and the names that lead to them."""
    names = {}
    for area in api.areas:
        used = set()
        area.headers = dict(sorted(area.headers.items(), key=lambda item: order(area, item[0])))
        for header in area.headers:
            area.headers[header].sort(key=lambda e: e.line)
            used.add(slug(header))
            for entry in area.headers[header]:
                entry.anchor = unique(slug(entry.name), used)
                for name in aliases(entry.name):
                    names.setdefault(name, []).append((area.page, entry.anchor, header))
                entry.member_anchors = []
                for member in entry.members:
                    full = f"{entry.name}::{text_of(member, 'name')}"
                    anchor = unique(slug(full), used)
                    entry.member_anchors.append(anchor)
                    for name in aliases(full):
                        names.setdefault(name, []).append((area.page, anchor, header))
            names.setdefault(header, []).append((area.page, slug(header), header))
    api.symbols = names


def aliases(name):
    """Server::Broadcast, from protocol::Server::Broadcast too, then Broadcast."""
    parts = name.split("::")
    return ["::".join(parts[i:]) for i in range(len(parts))]


def unique(anchor, used):
    base, n = anchor or "entry", 2
    while anchor in used or not anchor:
        anchor = f"{base}-{n}"
        n += 1
    used.add(anchor)
    return anchor


def finder(api):
    def find(name, page=None):
        """Where a name's entry is, relative to an API page, if one entry has it."""
        found = api.symbols.get(re.sub(rf"^{NAMESPACE}::", "", name.strip()))
        if not found:
            return None
        if len({(p, a) for p, a, _ in found}) > 1:
            here = [f for f in found if f[0] == page]
            if len({(p, a) for p, a, _ in here}) != 1:
                return None
            found = here
        target_page, anchor, _ = found[0]
        return (f"#{anchor}" if target_page == page else f"{target_page}.md#{anchor}") if page else (target_page, anchor)

    return find


def area_page(api, area):
    writer = Writer(api, area.page)
    lines = [
        f"# {area.title}",
        "",
        area.intro,
        "",
        f"How it works is in [{guide_title(api, area.guide)}](../{area.guide}). Each entry here is "
        "from the comments in its header, with a link to its line on GitHub.",
        "",
    ]
    for header in area.headers:
        lines += [f"## {header} {{#{slug(header)}}}", "", f"[{header} on GitHub]({GITHUB}{header})", ""]
        for entry in area.headers[header]:
            source = f"[line {entry.line}]({GITHUB}{entry.header}#L{entry.line})"
            if entry.kind in KINDS:
                lines += [f"### {plain(entry.name)} {{#{entry.anchor}}}", ""]
                about = [f"`{entry.kind}`"]
                if entry.meta:
                    about.append(entry.meta)
                if entry.bases:
                    about.append("from " + ", ".join(writer.code(b) for b in entry.bases))
                lines += [f"{' '.join(about)} · {source}", "{: .api-meta }", ""]
                text = writer.describe(entry.node)
                if text:
                    lines += [text, ""]
                for member, anchor in zip(entry.members, entry.member_anchors):
                    lines += member_lines(writer, member, anchor, entry.header)
            else:
                lines += member_lines(writer, entry.node, entry.anchor, entry.header, scope=entry.name)
    return "\n".join(lines) + "\n"


def member_lines(writer, member, anchor, header, scope=""):
    line = member.find("location").get("line")
    sig = signature(member)
    # A function in a namespace inside the library's, with that namespace's name.
    if "::" in scope:
        outer = scope.rsplit("::", 1)[0]
        sig = re.sub(rf"\b{re.escape(text_of(member, 'name'))}\b", f"{outer}::{text_of(member, 'name')}", sig, count=1)
    term = f"<code>{plain(sig)}</code>" if "`" in sig else f"`{sig}`"
    if member.get("prot") in ("private", "protected"):
        term += f' <span class="api-private">{member.get("prot")}</span>'
    term += f' <a class="api-line" href="{GITHUB}{header}#L{line}">line {line}</a> {{#{anchor}}}'
    text = writer.describe(member) or "&nbsp;"
    body = text.replace("\n", "\n    ")
    out = [term, f":   {body}", ""]
    if member.get("kind") == "enum":
        values = [v for v in member.findall("enumvalue")]
        rows = []
        for v in values:
            vtext = writer.describe(v).replace("\n\n", " ")
            rows.append(f"    - `{text_of(v, 'name')}`" + (f" {vtext}" if vtext else ""))
        if rows:
            out[-2] = out[-2] + "\n\n" + "\n".join(rows)
    return out


def guide_title(api, guide):
    return api.titles.get(guide, guide)


def index_page(api):
    lines = [
        "# API reference",
        "",
        "The C++ API of the library and the server that sg runs, made from the comments in their headers "
        "each time the docs are built, with what each header declares and a link to its line on GitHub. "
        "It covers what has a comment, while the guide pages explain how the parts fit together, and "
        "a guide page's In the code section links back to the headers here.",
        "",
    ]
    for section in api.sections:
        lines += [f"## {section['title']}", "", section["summary"], "", "| Area | Headers | Guide |", "|---|---|---|"]
        for area in section["areas"]:
            count = len(area.headers)
            lines.append(
                f"| [{area.title}]({area.page}.md) | {count} | "
                f"[{guide_title(api, area.guide)}](../{area.guide}) |"
            )
        lines.append("")
    return "\n".join(lines) + "\n"


def nav(api):
    out = [{"Index": "api/index.md"}]
    for section in api.sections:
        out.append({section["title"]: [{a.title: f"api/{a.page}.md"} for a in section["areas"]]})
    return out


def titles_from_nav(items, out):
    for item in items:
        if isinstance(item, dict):
            for title, value in item.items():
                if isinstance(value, str):
                    out[value] = title
                else:
                    titles_from_nav(value, out)
    return out


def make(root, config_file, site_nav):
    """Runs Doxygen over the code and makes the pages, as {path: Markdown}, or raises."""
    if shutil.which("doxygen") is None:
        raise RuntimeError("the API reference needs Doxygen, which isn't on the PATH")
    api = load(config_file)
    api.titles = titles_from_nav(site_nav, {})
    docs = Path(config_file).parent.parent
    for area in api.areas:
        if area.guide in api.titles:
            continue
        page = docs / area.guide
        if not page.exists():
            api.problems.append(f"the guide page {area.guide} of {area.page} isn't in the docs")
            continue
        first = page.read_text(encoding="utf-8").split("\n", 1)[0]
        api.titles[area.guide] = first.lstrip("# ").replace("\\.", ".") if first.startswith("# ") else area.guide
    with tempfile.TemporaryDirectory() as out:
        xml = run_doxygen(Path(root), out)
        read(api, xml)
    anchors(api)
    api.find = finder(api)
    pages = {"api/index.md": index_page(api)}
    for area in api.areas:
        if not area.headers:
            api.problems.append(f"{area.page} in docs/theme/api.yml has no documented header")
        pages[f"api/{area.page}.md"] = area_page(api, area)
    return api, pages


# [text](api:Name), [text](api:server/world/world.h) or [text](api:server/world/world.h#Name)
API_LINK = re.compile(r"\]\(api:([^)\s]+)\)")


def link(api, markdown, page_uri):
    """The page with its api: links pointed at the entries, and what didn't resolve."""
    missing = []
    folder = posixpath.dirname(page_uri)

    def resolve(match):
        name = match.group(1)
        header, _, inside = name.partition("#") if name.endswith(".h") or ".h#" in name else ("", "", name)
        found = None
        if header and not inside:
            found = api.find(header)
        elif header:
            candidates = [f for f in api.symbols.get(inside, []) if f[2] == header]
            found = (candidates[0][0], candidates[0][1]) if candidates else None
        else:
            found = api.find(inside)
        if not found:
            missing.append(name)
            return match.group(0)
        target = posixpath.relpath(f"api/{found[0]}.md", folder or ".")
        return f"]({target}#{found[1]})"

    return outside_code(markdown, lambda text: API_LINK.sub(resolve, text)), missing


def outside_code(markdown, change):
    """The Markdown with change applied to its text outside code blocks and code spans."""
    out, inside = [], False
    for part in re.split(r"(^\s*(?:```|~~~).*$)", markdown, flags=re.M):
        if FENCE.match(part):
            inside = not inside
            out.append(part)
        elif inside:
            out.append(part)
        else:
            pieces = re.split(r"(`[^`\n]*`)", part)
            out.append("".join(p if p.startswith("`") else change(p) for p in pieces))
    return "".join(out)


def in_the_code(api, page_uri):
    """The In the code section for a guide page that areas name, or an empty string."""
    areas = [a for a in api.areas if a.guide == page_uri and a.headers]
    if not areas:
        return ""
    folder = posixpath.dirname(page_uri)
    lines = [
        "",
        "## In the code",
        "",
        "The headers behind this page, with what each declares, are in the API reference.",
        "",
        "| Header | Declares |",
        "|---|---|",
    ]
    for area in areas:
        base = posixpath.relpath(f"api/{area.page}.md", folder or ".")
        for header in area.headers:
            entries = area.headers[header]
            main = [e for e in entries if e.kind in KINDS and "::" not in e.name][:5]
            if not main:
                main = list({e.name: e for e in reversed(entries)}.values())[::-1][:3]
            names = [f"[`{e.name}`]({base}#{e.anchor})" for e in main]
            lines.append(f"| [{header}]({base}#{slug(header)}) | {', '.join(names)} |")
    return "\n".join(lines) + "\n"


# A qualified name in backticks, such as `World::Hurt` or `Players::Save()`, that isn't a link already.
QUALIFIED = re.compile(r"(?<!\[)`((?:[A-Za-z_]\w*::)+[A-Za-z_]\w*)(\(\))?`(?!\]|\()")
FENCE = re.compile(r"^(\s*)(```|~~~)", re.M)


def autolink(api, markdown, page_uri):
    """A guide page with each qualified name in backticks that names one entry linked to it, outside
    its code blocks."""
    folder = posixpath.dirname(page_uri)

    def resolve(match):
        found = api.find(match.group(1))
        if not found:
            return match.group(0)
        target = posixpath.relpath(f"api/{found[0]}.md", folder or ".")
        return f"[{match.group(0)}]({target}#{found[1]})"

    out, inside = [], False
    for part in re.split(r"(^\s*(?:```|~~~).*$)", markdown, flags=re.M):
        if FENCE.match(part):
            inside = not inside
            out.append(part)
        else:
            out.append(part if inside else QUALIFIED.sub(resolve, part))
    return "".join(out)
