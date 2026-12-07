"""Write both offline manuals as single files for the release downloads."""
import base64
from pathlib import Path
import sys


def write_manuals(output):
    dist = Path(__file__).resolve().parent
    image = (dist.parent / "docs/assets/rg2-structures.png").read_bytes()
    embedded = "data:image/png;base64," + base64.b64encode(image).decode("ascii")
    output.mkdir(parents=True, exist_ok=True)
    for lang in ("en", "zh-CN"):
        html = (dist / lang / "manual.html").read_text(encoding="utf-8")
        asset = 'src="docs/assets/rg2-structures.png"'
        if html.count(asset) != 1:
            raise ValueError(f"Expected one structure illustration in {lang}")
        path = output / f"RG2-Manual-{lang}.html"
        path.write_text(html.replace(asset, f'src="{embedded}"'), encoding="utf-8")


if __name__ == "__main__":
    write_manuals(Path(sys.argv[1]))
