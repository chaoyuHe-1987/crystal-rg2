"""Check the configuration index in both the online and packaged manuals."""
from html.parser import HTMLParser
from pathlib import Path
import re
import sys


class ManualHTML(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids = set()
        self.links = set()
        self.examples = []
        self.code = None

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if "id" in attrs:
            self.ids.add(attrs["id"])
        if tag == "a" and attrs.get("href", "").startswith("#"):
            self.links.add(attrs["href"][1:])
        if tag == "code":
            self.code = []

    def handle_endtag(self, tag):
        if tag == "code" and self.code is not None:
            self.examples.append("".join(self.code))
            self.code = None

    def handle_data(self, data):
        if self.code is not None:
            self.code.append(data)


def check(source):
    repo = Path(__file__).resolve().parents[1]
    schema = (source / "src/frontend/Schema.inc").read_text(encoding="utf-8")
    setting_line = next(line for line in schema.splitlines() if " knownSettings=" in line)
    keys = set(re.findall(r'"([A-Z][A-Z_0-9]*)"', setting_line))
    # The main configuration reader and legacy native handlers add these names.
    keys.update({"TYPE", "MAPELE", "BONDS", "INCLUDE", "WORKFLOW", "ELESUB",
                 "GRIDRANDPARA", "NAMEFMT", "TITLEFMT"})
    previous = None
    for lang in ("en", "zh-CN"):
        markdown = (repo / "docs" / f"manual.{lang}.md").read_text(encoding="utf-8")
        rows = re.findall(r"^\| `([A-Z][A-Z0-9_]* [^`]*?)` \|", markdown, re.MULTILINE)
        names = [row.split()[0] for row in rows]
        if len(names) != len(keys) or set(names) != keys:
            raise ValueError(f"{lang}: check missing, duplicate or extra keys {set(names) ^ keys}")
        html = ManualHTML()
        html.feed((repo / "distribution" / lang / "manual.html").read_text(encoding="utf-8"))
        missing = set(rows) - set(html.examples)
        if missing or (html.links - html.ids):
            raise ValueError(f"{lang}: missing offline rows {missing} or anchors {html.links - html.ids}")
        if previous is not None and rows != previous:
            raise ValueError("English and Chinese parameter examples differ")
        previous = rows
        print(f"{lang}: {len(rows)} configuration entries in both manuals")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
