"""Hooks for the docs site, named in mkdocs.yml. They fill the decisions into the menu, in their index's
groups, add the C++ API reference that api.py makes from the headers, and point links that leave docs/ at
GitHub."""

import logging
import posixpath
import re
import sys
from pathlib import Path

from mkdocs.structure.files import File

sys.path.insert(0, str(Path(__file__).parent))
import api as reference  # noqa: E402

GITHUB = "https://github.com/nenuadrian/smollerGraph/blob/main/"
log = logging.getLogger("mkdocs.hooks.api")
# The API reference, as api.py made it as the build started.
API = None

# A Markdown link or image's target, up to its closing bracket or its title.
LINK = re.compile(r"(\]\()([^)\s]+)")
# A row of the decisions' index, which starts with the record's number as a link to it.
RECORD = re.compile(r"^\|\s*\[\d+\]\(([^)]+\.md)\)")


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


def on_config(config):
    global API
    docs = Path(config["docs_dir"])
    for section in config["nav"]:
        if isinstance(section, dict):
            for title, pages in section.items():
                if pages == "decisions/README.md":
                    section[title] = decisions(docs)
    root = Path(config["config_file_path"]).parent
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
        if not page.file.src_uri.startswith(("api/", "decisions/")):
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
