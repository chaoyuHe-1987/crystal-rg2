"""Assemble the versioned engine from the original archive and the tracked updates."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]


def prepare(target, language="zh-CN"):
    target.mkdir(parents=True, exist_ok=True)
    if any(target.iterdir()):
        raise ValueError(f"Choose an empty source directory: {target}")
    with zipfile.ZipFile(ROOT / "RG2-v2.1.0-rc2-GitHub-source.zip") as archive:
        archive.extractall(target)
    shutil.copytree(ROOT / "engine-updates", target, dirs_exist_ok=True)
    patch_dir = target / "cmake/english"
    patch_dir.mkdir(parents=True, exist_ok=True)
    for filename in ("windows-en.patch", "engine-en.patch"):
        shutil.copyfile(ROOT / "distribution" / filename, patch_dir / filename)
    if language == "en":
        # Apply to this source tree even when it is nested in a larger Git checkout.
        with tempfile.TemporaryDirectory() as work:
            subprocess.run(["git", "apply", "--unsafe-paths", "--directory=" + str(target.resolve()),
                            *(str((patch_dir / name).resolve()) for name in ("windows-en.patch", "engine-en.patch"))],
                           cwd=work, check=True)
    for lang in ("en", "zh-CN"):
        shutil.copyfile(ROOT / f"docs/manual.{lang}.md", target / f"docs/manual.{lang}.md")
    shutil.copyfile(ROOT / "docs/assets/rg2-structures.png", target / "docs/assets/rg2-structures.png")
    for path in [target / "build.sh", *(target / "cmake").glob("zig-*")]:
        path.chmod(0o755)
    manifest = target / "release-manifest.json"
    hashes = {path.relative_to(target).as_posix(): hashlib.sha256(path.read_bytes()).hexdigest()
              for path in sorted(target.rglob("*")) if path.is_file() and path != manifest}
    manifest.write_text(json.dumps({"version": "2.1.0-rc5", "platform": "source", "sha256": hashes},
                                   ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path)
    parser.add_argument("--language", choices=("zh-CN", "en"), default="zh-CN")
    args = parser.parse_args()
    prepare(args.target, args.language)
