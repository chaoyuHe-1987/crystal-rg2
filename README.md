**English** · [简体中文](README.zh-CN.md)

<img src="docs/assets/rg2-logo.png" alt="RG²" width="94">

# RG² · Crystal structure search with bonding rules

Which periodic networks can carbon form if each site has three or four neighbors? RG² takes elements, coordination rules, bond geometry and symmetry as inputs, searches for compatible crystals, removes duplicates and writes candidates in formats including CIF and VASP.

![Graphene, diamond and a generated BN candidate](docs/assets/rg2-structures.png)

Graphene and diamond are reference structures. The right panel shows a B₁₂N₁₂ candidate from an RG² search in space group 212. Inspect its unit cell and the run that generated it. [CIF](docs/gallery/bn-212/candidate.cif) · [VASP](docs/gallery/bn-212/candidate.vasp) · [run.json](docs/gallery/bn-212/reference.json)

## Download and run

Each archive contains the executable, manual and examples in the selected language. The English editions include English console and viewer help. Type `help` for the command reference or `fscell -unique -h` for supercell options. Extract the complete archive into a writable folder.

| Platform | 简体中文 | English | First run |
|---|---|---|---|
| Windows x64 | [中文.zip](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Windows-x64-zh-CN.zip) | [English .zip](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Windows-x64-en.zip) | `First-run.cmd` |
| Linux x86-64 | [中文.tar.gz](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Linux-x86_64-zh-CN.tar.gz) | [English .tar.gz](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Linux-x86_64-en.tar.gz) | `./first-run.sh` |

The diamond check reads the same structure twice and exports one new crystal. On Windows, double-click `rg2.exe` and press **J** to start or stop a search. Right-drag to rotate. Linux uses a static CLI that runs offline.

On Windows, double-click `rg2.exe`, click its console, type `info` at `rg2>` and press Enter. Press **F2** in the viewer to operate on the same structure. Double-click `Command-prompt.cmd` for a console-only session.

[Full reference for 131 configuration names](docs/manual.en.md#complete-input-parameter-reference) · [Chinese manual](docs/manual.zh-CN.md) · [English manual](docs/manual.en.md) · [Release notes and checksums](https://github.com/chaoyuHe-1987/crystal-rg2/releases/tag/v2.1.0-rc5)

Start with [choosing parameters by research task](docs/manual.en.md#choosing-parameters-for-a-research-task), or download the [standalone English manual](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-Manual-en.html) for offline reading.

## Generate inequivalent supercells

Double-click `Run-supercells.cmd` on Windows or run `./run-supercells.sh` on Linux. Two-atom graphene at area indices 2–30 gives 181 classes under the parent symmetry. Open `graphene-run-1/` for one VASP file per class and a `cells.tsv` matrix and atom-count index. Raising the upper index to 100 gives 1,627 classes, including 37 hexagonal cells. [Options and equivalence criterion](docs/manual.en.md#enumerate-inequivalent-supercells) · [Download all 1,627 graphene supercells](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/Graphene-2-100-inequivalent-VASP.zip)

## Try a random BN search

Give each B three N neighbors and each N three B neighbors, with a 1.45 Å target length and a 120° angle. Run the line for your system from the extracted folder.

```powershell
.\Run-example.cmd bn-212
```

```sh
./run-example.sh bn-212
```

Open the new `runs/bn-212-…/out/` folder for candidates and the adjacent `run.json` for per-stage counts. A Linux reference run with seed 12345 produced 20 networks from 3,000 attempts. Seven passed screening and two were distinct. The default search draws an automatic seed. [Input & results](docs/gallery/bn-212)

## Website tutorials

The eight website tutorials map to nine material inputs. Six companion runs cover the diamond check, a diamond search, focused BN sampling, mixed carbon, atom insertion and batch input, for 15 runnable examples.

| System | Input | Website |
|---|---|---|
| Graphitic carbon nitrides | [carbon-nitride](examples/catalog/carbon-nitride/para.ini) | [Tutorial 23](https://www.crystal-rg2.cn/23.html) |
| Si–P layers | [silicon-phosphorus](examples/catalog/silicon-phosphorus/para.ini) | [Tutorial 22](https://www.crystal-rg2.cn/22.html) |
| Ge–P layers (derived inputs) | [germanium-phosphorus](examples/catalog/germanium-phosphorus/para.ini) | [Tutorial 22](https://www.crystal-rg2.cn/22.html) |
| Graphene allotropes | [graphene](examples/catalog/graphene/para.ini) | [Tutorial 21](https://www.crystal-rg2.cn/21.html) |
| 3D sp² BN | [boron-nitride](examples/catalog/boron-nitride/para.ini) | [Tutorial 20](https://www.crystal-rg2.cn/20.html) |
| Phosphorene | [phosphorene](examples/catalog/phosphorene/para.ini) | [Tutorial 24](https://www.crystal-rg2.cn/24.html) |
| 3D sp³ carbon | [carbon-sp3](examples/catalog/carbon-sp3/para.ini) | [Tutorial 19](https://www.crystal-rg2.cn/19.html) |
| 3D sp² carbon | [carbon-sp2](examples/catalog/carbon-sp2/para.ini) | [Tutorial 12](https://www.crystal-rg2.cn/12.html) |
| MoSi₂N₄ in the MA₂Z₄ family | [mosi2n4](examples/catalog/mosi2n4/para.ini) | [Tutorial 11](https://www.crystal-rg2.cn/11.html) |

## Method, citation and feedback

RG² combines random sampling with group and graph theory. Space or layer groups constrain initial structures. Quotient graphs encode connectivity across periodic images, and geometric relaxation and screening select candidates. Energetic and dynamical stability require follow-up calculations.

X. Shi, C. He, C. J. Pickard, C. Tang and J. Zhong, “Stochastic generation of complex crystal structures combining group and graph theory with application to carbon,” *Phys. Rev. B* **97**, 014104 (2018). [DOI](https://doi.org/10.1103/PhysRevB.97.014104)

Software by Chaoyu He and Xizhi Shi, Xiangtan University. When reporting an issue, include your OS, RG2 version, input and run report. [LICENSE](LICENSE) · [Issues](https://github.com/chaoyuHe-1987/crystal-rg2/issues) · [RG² website](https://www.crystal-rg2.cn/)

For source builds, extract [RG2-v2.1.0-rc5-source.zip](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-v2.1.0-rc5-source.zip) and follow docs/BUILD.md inside. Localized packaging sources live in [distribution](distribution).
