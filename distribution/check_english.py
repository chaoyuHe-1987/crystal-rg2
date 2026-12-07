"""Check the English package and application-owned strings in its build input."""
import html
import re
import sys
from pathlib import Path

HAN = re.compile(r"[\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff]")
CPP_TOKEN = re.compile(
    r'//[^\n]*|/\*.*?\*/|(?:u8|[uUL])?R"(?P<delimiter>[^\s()\\]{0,16})\(.*?\)(?P=delimiter)"'
    r'|(?:u8|[LuU])?"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'', re.S)
UNICODE_ESCAPE = re.compile(r"\\u([\da-fA-F]{4})")


def english(text, label):
    readable = UNICODE_ESCAPE.sub(lambda match: chr(int(match[1], 16)), html.unescape(text))
    found = HAN.search(readable)
    if found:
        start = max(0, found.start()-18)
        raise ValueError(f"Untranslated text in {label}: {readable[start:found.end()+45]!r}")


def check_source(root):
    for folder in ("src", "resources"):
        for path in (root/folder).rglob("*"):
            if path.suffix not in {".h", ".cpp", ".c", ".inc", ".rc"}:
                continue
            source = path.read_text(encoding="utf-8").replace("\\\n", "")
            for match in CPP_TOKEN.finditer(source):
                if not match[0].startswith("/"):
                    english(match[0], path.relative_to(root))
    print("English source strings and viewer resources verified.")


def check_assets(root):
    for path in root.rglob("*"):
        english(path.relative_to(root).as_posix(), "package filenames")
        if path.is_file() and path.name not in {"rg2", "rg2.exe"} and path.suffix != ".png":
            english(path.read_text(encoding="utf-8-sig"), path.relative_to(root))
    print("English filenames, launchers, notices, manuals, examples and bundled web tools verified.")


if __name__ == "__main__":
    check_source(Path(sys.argv[1]))
