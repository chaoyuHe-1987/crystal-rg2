"""Assemble localized RG2 runtimes from the repository source and compiled engines."""
import argparse
import csv
import hashlib
import json
import re
import shutil
import tarfile
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "distribution"
VERSION = "2.1.0-rc5"
CORE = VERSION


def write(path, text, executable=False):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.suffix.lower() == ".cmd":
        text = text.replace("\r\n", "\n").replace("\n", "\r\n")
    path.write_bytes(text.encode("utf-8"))
    if executable:
        path.chmod(0o755)


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dst)


def read(path):
    return path.read_text(encoding="utf-8")


def examples(stage, src, zh):
    with (DIST / "website-cases.tsv").open(encoding="utf-8") as f:
        sources = dict(csv.reader(f, delimiter="\t"))
    index = []
    stages = {"Generate": "生成", "Connect": "关联", "Optimize": "优化", "Validate and export": "验收与输出",
              "Reference structure": "载入参照", "Restore source rules": "恢复成键规则", "Insert two atoms per bond": "每键插入两个原子",
              "Replace topology rules": "替换连接规则", "Optimize and validate": "优化与验收", "Read next file": "读取下一个结构"}
    comment_translations = {
        "如只保留 C₃N₄ 化学计量，启用下一行。": "Uncomment the next line to require C3N4 stoichiometry.",
        "官网给出 Si–P 数值；此变体的 Ge–Ge、Ge–P 采用 RG2 默认参考键长。": "This Si-P analogue uses default Ge-related lengths.",
        "N4 为四配位氮，N3 为三配位氮。": "N4 and N3 are four- and three-coordinate nitrogen.",
        "映射为 N 后，按真实元素重建网络用于查重。": "Rebuild the mapped network for comparison.",
        "输出统一为 C，查重时允许三配位和四配位。": "Compare physical carbon with both allowed coordinations."}
    with (DIST / "examples.tsv").open(encoding="utf-8") as f:
        for case, en_name, zh_name, en_note, zh_note in csv.reader(f, delimiter="\t"):
            name, note = (zh_name, zh_note) if zh else (en_name, en_note)
            base = stage / "examples" / case
            upstream = src / "examples"
            catalog = ROOT / "examples/catalog" / case
            flow = ""
            if catalog.is_dir():
                ini = read(catalog / "para.ini")
                flow = "search.rgflow"
                ini += "\nWORKFLOW = search.rgflow\n"
                flow_text = read(upstream / "graphene" / flow)
                budget = 3000 if case == "bn-212" else 1000
                ini += f"RUNLIMIT = {budget}\nRUNTIME = 60\n"
            else:
                ini = read(upstream / case / "para.ini")
                if case in ("replay", "batch"):
                    ini = ini.replace("INCLUDE = ../diamond/para.ini", "INCLUDE = carbon.ini")
                    diamond = read(upstream / "diamond/para.ini")
                    write(base / "carbon.ini", "\n".join(x for x in diamond.splitlines() if not x.startswith(("#","STARTRNDSEED"))) + "\n")
                found = re.search(r'^WORKFLOW\s*=?\s*([\w.-]+)', ini, re.M)
                if found:
                    flow = found[1]
                    flow_text = read(upstream / case / flow)
                if case in ("diamond", "replay"):
                    copy(upstream / "structures/diamond.vasp", base / "diamond.vasp")
                if case == "batch":
                    copy(upstream / "structures/diamond.vasp", base / "input/diamond.vasp")
                if case == "graphyne":
                    copy(upstream / "structures/graphene.vasp", base / "graphene.vasp")
                ini = "\n".join(x for x in ini.splitlines() if not x.startswith(("#","STARTRNDSEED"))) + "\n"
            if flow:
                flow_text = "\n".join(x for x in flow_text.splitlines() if not x.startswith("#")).replace("../structures/", "") + "\n"
                if zh:
                    flow_text = re.sub(r"^@stage (.+)$",lambda m: "@stage "+stages.get(m[1],m[1]),flow_text,flags=re.M)
                write(base / flow,flow_text)
            if not zh:
                for a,b in comment_translations.items():
                    ini = ini.replace(a,b)
            for key,value in (("OUTDIR","out"),("LIBDIR","slib"),("OUTPUTCIF","1"),("OUTPUTVASP","1")):
                if not re.search(r"^"+key+r"\b",ini,re.M):
                    ini += f"{key} = {value}\n"
            write(base / "para.ini",f"# {name}\n# {note}\n\n"+ini.strip()+"\n")
            cmd = ("Run-example.cmd " if (stage/"rg2.exe").exists() else "./run-example.sh ") + case
            how = ("在软件包根目录执行" if zh else "Run from the package root")
            if case in sources:
                note += f"\nhttps://www.crystal-rg2.cn/{sources[case]}.html"
            write(base/"README.txt",f"{name}\n\n{note}\n\n{how}\n  {cmd}\n")
            index.append(f"{case:22s} {name}")
    write(stage/"examples/INDEX.txt","\n".join(index)+"\n")


def build(src, binary, platform, lang, out):
    zh = lang == "zh-CN"
    win = platform == "Windows-x64"
    stem = f"RG2-{VERSION}-{platform}-{lang}"
    with tempfile.TemporaryDirectory() as tmp:
        stage = Path(tmp)/stem
        exe = stage/("rg2.exe" if win else "rg2")
        copy(binary,exe)
        exe.chmod(0o755)
        for name in ["LICENSE","THIRD_PARTY_NOTICES.md"]:
            copy((src if zh else DIST/"en")/name,stage/name)
        shutil.copytree(src/"licenses",stage/"licenses")
        examples(stage,src,zh)
        write(stage/"para.ini","INCLUDE = examples/diamond/para.ini\nINITCMD load \"examples/diamond/diamond.vasp\"; linknear\nOUTDIR = out\nLIBDIR = slib\n")
        data = DIST/lang
        editor = ROOT/"tools/workflow-builder.html" if zh else data/"workflow-builder.html"
        copy(editor,stage/"tools/workflow-builder.html")
        studio = stage/"tools/bond-studio"
        base = src/"tools/bond-studio"
        for name in ["requirements.txt","app.py","core.py","rg2_radii.json","static/index.html","static/style.css","static/app.js","static/viewer.js"]:
            localized = data/"bond-studio"/name
            copy(localized if localized.is_file() else base/name,studio/name)
        copy(editor,studio/"static/workflow.html")
        shutil.copytree(base/"examples",studio/"examples")
        script = "run.bat" if win else "run.sh"
        localized_script = data/"bond-studio"/script
        copy(localized_script if localized_script.is_file() else base/script,studio/script)
        (studio/script).chmod(0o755)
        copy(data/"manual.html",stage/"Manual.html")
        copy(ROOT/"docs/assets/rg2-structures.png",stage/"docs/assets/rg2-structures.png")
        for f in ["candidate.cif","candidate.vasp","reference.json","para.ini","search.rgflow"]:
            copy(ROOT/"docs/gallery/bn-212"/f,stage/"reference/bn-212"/f)
        for name in (["First-run.cmd","Run-example.cmd"] if win else ["first-run.sh","run-example.sh"]):
            write(stage/name,read(data/name),True)
        launcher = "Run-supercells.cmd" if win else "run-supercells.sh"
        write(stage/launcher,read(data/launcher if (data/launcher).is_file() else DIST/launcher),True)
        if win:
            write(stage/"Command-prompt.cmd", read(DIST/"Command-prompt.cmd"), True)
        write(stage/"START-HERE.txt",read(data/("start-windows.txt" if win else "start-linux.txt")))
        hashes = {p.relative_to(stage).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(stage.rglob("*")) if p.is_file()}
        write(stage/"manifest.json",json.dumps({"distribution":VERSION,"engine":CORE,"platform":platform,"language":lang,"sha256":hashes},indent=2)+"\n")
        out.mkdir(parents=True,exist_ok=True)
        if win:
            with zipfile.ZipFile(out/(stem+".zip"),"w",zipfile.ZIP_DEFLATED,compresslevel=9) as z:
                for p in sorted(stage.rglob("*")):
                    if p.is_file(): z.write(p,p.relative_to(stage.parent))
        else:
            with tarfile.open(out/(stem+".tar.gz"),"w:gz",compresslevel=9) as t:
                t.add(stage,arcname=stem)
    print(stem)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source",type=Path,required=True)
    parser.add_argument("--binary",type=Path,required=True)
    parser.add_argument("--platform",choices=["Windows-x64","Linux-x86_64"],required=True)
    parser.add_argument("--lang",choices=["en","zh-CN"],required=True)
    parser.add_argument("--output",type=Path,default=Path("dist"))
    args=parser.parse_args()
    build(args.source,args.binary,args.platform,args.lang,args.output)
