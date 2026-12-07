"""Check the archive people download, including the first-run and example launchers."""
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


def check(archive, tmp):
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
    run([exe,"--version"],root)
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
    print(f"PASS {archive.name}: checksums, 15 case plans, isolated runs, CIF/VASP, graphyne and batch")


if __name__=="__main__":
    for entry in sys.argv[1:]:
        with tempfile.TemporaryDirectory(prefix="RG2 test ") as directory:
            check(Path(entry),Path(directory))
