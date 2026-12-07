"""Check the archive people download, including the first-run and example launchers."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import zipfile


def run(command, cwd, **kwargs):
    return subprocess.run(command, cwd=cwd, check=True, timeout=90, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, **kwargs)


def check_supercells(root, exe, win, dataset):
    from archive_graphene import archive_graphene

    verifier = Path(__file__).resolve().parents[1] / "engine-updates/tests/verify_supercells.py"
    launcher = ["cmd", "/d", "/c", "Run-supercells.cmd", "--no-pause"] if win else ["./run-supercells.sh"]
    run(launcher, root)
    graphene = root / "examples/graphyne/graphene.vasp"
    diamond = root / "examples/diamond/diamond.vasp"
    for kind, parent, folder, expected, raw in [
        ("graphene", graphene, "graphene-run-1", 181, 761),
        ("graphene", graphene, "graphene-100", 1627, 8298),
        ("cubic", diamond, "cubic-8", 65, 390),
    ]:
        if folder != "graphene-run-1":
            options = "-2d 3 -cmin 2 -cmax 100" if kind == "graphene" else "-cmin 1 -cmax 8"
            args = f"load {parent.relative_to(root).as_posix()}; fscell -unique {options} -o {folder}"
            run([exe, "--no-gui", "-c", args], root)
        cells = root / folder
        with (cells / "cells.tsv").open() as stream:
            rows = list(csv.DictReader(stream, delimiter="\t"))
        assert len(rows) == expected == len(list(cells.glob("*.vasp")))
        assert sum(int(row["orbit"]) for row in rows) == raw
        result = run([sys.executable, verifier, kind, cells, parent], root)
        print(result.stdout.decode("ascii").strip())
        if dataset is not None and folder == "graphene-100":
            archive_graphene(cells, parent, verifier, dataset)


def check(archive, tmp, dataset=None):
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as z:
            z.extractall(tmp)
    else:
        with tarfile.open(archive) as t:
            t.extractall(tmp,filter="data")
    root, = tmp.iterdir()
    win = os.name == "nt"
    exe = root/("rg2.exe" if win else "rg2")
    manifest = json.loads((root/"manifest.json").read_text(encoding="utf-8"))
    for path, digest in manifest["sha256"].items():
        assert hashlib.sha256((root/path).read_bytes()).hexdigest()==digest,path
    assert manifest["engine"] == manifest["distribution"] == "2.1.0-rc4"
    assert manifest["engine"].encode() in run([exe,"--version"],root).stdout
    session = run([exe, "-t", "-p", "para.ini"], root,
                  input=b"info\nsave interactive-check.vasp\nexit\n")
    assert b"rg2> " in session.stdout and (root/"interactive-check.vasp").is_file()
    check_supercells(root, exe, win, dataset)
    samples = sorted((root/"examples").glob("*/para.ini"))
    assert len(samples) == 15
    for config in samples:
        run([exe,"-p","para.ini","--plan"],config.parent)
        if config.parent.name != "batch":
            with tempfile.TemporaryDirectory(dir=root) as isolated:
                shutil.copytree(config.parent,isolated,dirs_exist_ok=True)
                run([exe,"-p","para.ini","--limit","1","--report","quick.json"],isolated)
    for name in ("replay","replay","bn-212","graphyne","batch"):
        cmd = ["cmd","/d","/c","Run-example.cmd",name] if win else ["./run-example.sh",name]
        before = set((root/"runs").glob("*"))
        run(cmd,root)
        folder, = set((root/"runs").glob("*"))-before
        result=json.loads((folder/"run.json").read_text(encoding="utf-8"))
        assert result["exit_code"] == 0
        if name=="replay":
            assert (result["attempts"],result["found"],result["new"])==(2,2,1),result
            assert list((folder/"out").glob("*.cif")) and list((folder/"out").glob("*.vasp"))
        if name=="graphyne": assert result["new"]==1,result
        if name=="batch": assert (folder/"processed/diamond.vasp").is_file()
        if name=="bn-212": assert result["attempts"]==3000 or result["attempts"]>0
    if win:
        run([exe,"--gui","--gui-smoke","viewer.json"],root)
        report=json.loads((root/"viewer.json").read_text(encoding="utf-8"))
        assert report["window_created"] and report["passed"] and report["atoms"]==8 and report["opengl"],report
        assert (root/"viewer.json.png").read_bytes().startswith(b"\x89PNG\r\n\x1a\n")
        print("Native window:",report)
        keyboard_test = Path(__file__).resolve().parents[1] / "engine-updates/tests/test_windows_input.py"
        try:
            result = run([sys.executable, "-X", "utf8", keyboard_test, exe], root)
        except subprocess.CalledProcessError as failure:
            print(failure.stdout.decode("utf-8", errors="replace"), flush=True)
            raise
        print(result.stdout.decode("utf-8", errors="replace").strip())
        result = run(["cmd", "/d", "/c", "Command-prompt.cmd"], root,
                     input=b"save terminal-only.vasp\r\nexit\r\n")
        assert b"rg2> " in result.stdout and (root/"terminal-only.vasp").is_file()
    print(f"PASS {archive.name}: checksums, 15 case plans, isolated runs, CIF/VASP, graphyne and batch")


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--graphene-archive", type=Path)
    parser.add_argument("archives", nargs="+", type=Path)
    options = parser.parse_args()
    for index, entry in enumerate(options.archives):
        with tempfile.TemporaryDirectory(prefix="RG2 test ") as directory:
            check(entry, Path(directory), options.graphene_archive if index == 0 else None)
