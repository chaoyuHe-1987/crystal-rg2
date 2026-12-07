"""Archive the verified index 2–100 graphene cells and tabulate the hexagonal subset."""
import csv
from collections import Counter
from pathlib import Path
import zipfile


def archive_graphene(folder, parent, verifier, archive):
    with (folder / "cells.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    counts, hex_counts, sublattices = Counter(), Counter(), Counter()
    hex_table = ["index\tclass\tfile"]
    for row in rows:
        index = int(row["index"])
        counts[index] += 1
        sublattices[index] += int(row["orbit"])
        x, y, u, v = (int(row[key]) for key in ("m11", "m21", "m12", "m22"))
        # Gram matrix of the two supercell vectors in the 120-degree parent basis.
        aa, bb = x*x - x*y + y*y, u*u - u*v + v*v
        twice_ab = 2*x*u - x*v - y*u + 2*y*v
        if aa == bb and abs(twice_ab) == aa:
            hex_counts[index] += 1
            hex_table.append(f"{index}\t{row['class']}\t{row['file']}")
    assert (sum(counts.values()), sum(sublattices.values()), sum(hex_counts.values())) == (1627, 8298, 37)
    count_table = ["index\tall_sublattices\tinequivalent\thexagonal_classes"]
    for index in sorted(counts):
        count_table.append(f"{index}\t{sublattices[index]}\t{counts[index]}\t{hex_counts[index]}")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as output:
        for path in sorted(folder.iterdir()):
            output.write(path, "cells/" + path.name)
        output.write(parent, "graphene.vasp")
        output.write(verifier, "verify_supercells.py")
        output.writestr("counts.tsv", "\n".join(count_table) + "\n")
        output.writestr("hexagonal.tsv", "\n".join(hex_table) + "\n")
        output.writestr("README.txt", "Two-atom graphene | 双原子石墨烯\n"
                        "2–100 倍的 1627 个非等价超胞，含 37 个六角胞。文件名相对于 cells/。\n"
                        "1,627 inequivalent supercells at indices 2–100, including 37 hexagonal cells.\n"
                        "Verify: python verify_supercells.py graphene cells graphene.vasp\n")
