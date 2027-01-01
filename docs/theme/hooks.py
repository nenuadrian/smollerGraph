"""Hooks for the website, named in mkdocs.yml.

- Fill the decisions into the menu, in their index's groups, and add the C++ API reference that api.py makes
  from the headers.
- Replace <!-- diagram: name --> with the SVG from diagrams.py, and draw the one that a page's front matter names.
- Point links that leave docs/ at GitHub, and link the paths in the text to their files there.
- Mark the tables with the shape they take on a phone (tables.py)."""

import logging
import posixpath
import re
import subprocess
import sys
from html import unescape
from pathlib import Path, PurePosixPath
from urllib.parse import quote

from mkdocs.structure.files import File

sys.path.insert(0, str(Path(__file__).parent))
import api as reference  # noqa: E402
import diagrams as drawings  # noqa: E402
import tables  # noqa: E402

REPOSITORY = "https://github.com/smollerGraph/smollerGraph/"
GITHUB = REPOSITORY + "blob/main/"
# Files of the repository for a build without git, one per line, written by git ls-files.
LISTED = Path(__file__).parent / "files.txt"
log = logging.getLogger("mkdocs.hooks.api")
# The API reference, as api.py made it as the build started, and the paths of the repository.
API = None
PATHS = set()

# A Markdown link or image's target, up to its closing bracket or its title.
LINK = re.compile(r"(\]\()([^)\s]+)")
# A row of the decisions' index, which starts with the record's number as a link to it.
RECORD = re.compile(r"^\|\s*\[\d+\]\(([^)]+\.md)\)")
DIAGRAM = re.compile(r"<!--\s*diagram:\s*([a-z]+)\s*-->")
# Parts of a page whose code stays as it is, or a path on its own.
CODE = re.compile(r"<(a|pre|h[1-6])\b.*?</\1>|<code>([^<\s]+/[^<\s]*)</code>", re.S)
TO_GITHUB = re.compile(rf'<a (?![^>]*\btarget=)(?=[^>]*\bhref="{re.escape(REPOSITORY)}(?:blob|tree)/)')
# (page of the diagram, linked page, heading), checked in on_post_build.
HEADINGS = []


def decisions(docs):
    """The index, then each group of records under its heading."""
    index = docs / "decisions" / "README.md"
    groups = []
    for line in index.read_text(encoding="utf-8").splitlines():
        if line.startswith("### "):
            groups.append({line[4:].strip(): []})
        elif groups and (row := RECORD.match(line)):
            next(iter(groups[-1].values())).append("decisions/" + row.group(1))
    return [{"Index": "decisions/README.md"}, *groups]


def listed(root):
    """The files of the repository, and their folders."""
    try:
        found = subprocess.run(["git", "-C", str(root), "ls-files"], check=True, capture_output=True, text=True).stdout
        files = found.splitlines()
    except (OSError, subprocess.CalledProcessError):
        if LISTED.exists():
            files = LISTED.read_text(encoding="utf-8").splitlines()
        else:
            files = [p.relative_to(root).as_posix() for p in root.rglob("*") if p.is_file()]
    return set(files) | {f"{folder}/" for file in files for folder in PurePosixPath(file).parents if folder.name}


def link_code(html):
    """Links the paths in <code>, such as src/plan.cc, to GitHub, and has the links to files there open in a new tab."""

    def link(match):
        path = unescape(match.group(2) or "").removeprefix("./")
        if f"{path}/" in PATHS:
            path += "/"
        if path not in PATHS:
            return match.group(0)
        kind = "tree" if path.endswith("/") else "blob"
        return f'<a href="{REPOSITORY}{kind}/main/{quote(path.rstrip("/"))}">{match.group(0)}</a>'

    return TO_GITHUB.sub('<a target="_blank" rel="noopener" ', CODE.sub(link, html))


def on_config(config):
    global API, PATHS
    docs = Path(config["docs_dir"])
    for section in config["nav"]:
        if isinstance(section, dict):
            for title, pages in section.items():
                if pages == "decisions/README.md":
                    section[title] = decisions(docs)
    root = Path(config["config_file_path"]).parent
    PATHS = listed(root)
    try:
        API, pages = reference.make(root, docs / "theme" / "api.yml", config["nav"])
    except Exception as error:  # Doxygen missing or failing: the rest of the docs still build.
        log.warning("The API reference wasn't made: %s", error)
        API = None
        return config
    for problem in API.problems:
        log.warning("API reference: %s", problem)
    API.pages = pages
    config["nav"].append({"API": reference.nav(API)})
    return config


def on_pre_build(config):
    HEADINGS.clear()


def on_files(files, config):
    if API is not None:
        for path, content in API.pages.items():
            files.append(File.generated(config, path, content=content))
    return files


def on_page_markdown(markdown, page, config, files):
    folder = posixpath.dirname(page.file.src_uri)
    if API is not None:
        markdown, missing = reference.link(API, markdown, page.file.src_uri)
        for name in missing:
            log.warning("%s links to api:%s, which the API reference doesn't have", page.file.src_uri, name)
        if not page.is_homepage and not page.file.src_uri.startswith(("api/", "decisions/")):
            markdown = reference.autolink(API, markdown, page.file.src_uri)
            markdown += reference.in_the_code(API, page.file.src_uri)

    def outside(match):
        target = match.group(2)
        if re.match(r"[a-z]+:|#|/", target):
            return match.group(0)
        path, hash_, anchor = target.partition("#")
        inside = posixpath.normpath(posixpath.join(folder, path))
        file = None if inside.startswith("../") else files.get_file_from_path(inside)
        if file is not None and not file.inclusion.is_excluded():
            return match.group(0)
        repository = posixpath.normpath(posixpath.join("docs", inside))
        return match.group(1) + GITHUB + repository + hash_ + anchor

    return LINK.sub(outside, markdown)


def on_page_content(html, page, config, files):
    def link(target):
        path, _, heading = target.partition("#")
        file = files.get_file_from_path(path)
        if file is None:
            log.warning("%s: a diagram links to %s, which isn't a page of the docs", page.file.src_uri, path)
            return target
        if heading:
            HEADINGS.append((page.file.src_uri, file, heading))
        return file.url_relative_to(page.file) + ("#" + heading if heading else "")

    if "diagram" in page.meta:
        page.meta["drawing"] = drawings.html(page.meta["diagram"], link)

    def draw(match):
        name = match.group(1)
        if name not in drawings.DIAGRAMS and name not in drawings.FLOWS:
            log.warning("%s asks for the diagram %s, which diagrams.py doesn't have", page.file.src_uri, name)
            return match.group(0)
        return drawings.html(name, link)

    return DIAGRAM.sub(draw, tables.mark(link_code(html)))


def on_post_build(config):
    for source, file, heading in HEADINGS:
        written = (Path(config["site_dir"]) / file.dest_uri).read_text(encoding="utf-8")
        if f'id="{heading}"' not in written:
            log.warning("%s: a diagram links to %s#%s, a heading the page doesn't have", source, file.src_uri, heading)
