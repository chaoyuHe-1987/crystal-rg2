# RG² crystal structure search

**Xiangtan University · RG2 2.1.0-rc2 · Bilingual distribution revision 1**

Suppose every B atom must have three N neighbors. How many distinct periodic networks can satisfy that rule? RG² takes local bonding requirements as input, samples structures under crystallographic symmetry and exports candidates for further calculation.

## Install and check your first structure

Choose the x86-64 archive for your operating system. Use the ZIP on Windows 10 (1903 or later) or Windows 11. Use the tar.gz on x86-64 Linux. Extract the entire archive to a short, writable path. Portable installation requires no administrator privileges. The search engine runs offline. Install updates in a new directory so your existing runs remain accessible.

| Environment | Installation check | Random BN search | List examples |
|---|---|---|---|
| Windows Explorer or CMD | Double-click First-run.cmd | Run-example.cmd bn-212 | Run-example.cmd --list |
| Windows PowerShell | .\\First-run.cmd | .\\Run-example.cmd bn-212 | .\\Run-example.cmd --list |
| Linux terminal | ./first-run.sh | ./run-example.sh bn-212 | ./run-example.sh --list |

From your Linux download directory:

```sh
tar -xzf RG2-2.1.0-rc2.1-Linux-x86_64-en.tar.gz
cd RG2-2.1.0-rc2.1-Linux-x86_64-en
./first-run.sh
```

The check reads the same eight-atom diamond twice. The final line should contain `attempts=2, … found=2, new=1`. Open the CIF or VASP file in the new `runs/replay-…/out/` folder. Each launcher invocation copies the input into a new run folder, which keeps previous results available.

## From a bonding rule to a BN candidate

The `bn-212` example samples space group 212 with equal numbers of B and N atoms. Each B has three N neighbors, and each N has three B neighbors. Both angle targets are 120° and the B–N length target is 1.45 Å. RG² first generates sites under symmetry. It attempts nearby connections that fit the allowed neighbor environments. In a quotient graph, edges carry cell translations, so a finite graph describes an infinite periodic network. RG² screens the graph, adjusts coordinates and cell geometry while seeking to preserve connectivity, then checks and deduplicates the resulting structures.

```ini
AELE = B N
ANUMRAT = 1 1
BONDS B = N N N
BONDS N = B B B
BONDLEN B N = 1.45
BONDANG B = 120
BONDANG N = 120
```

This excerpt comes from the runnable `examples/bn-212/para.ini`. Normal random searches use an automatic seed. In the supplied reference run, seed 12345 and an empty library gave 20 networks in 3,000 attempts. Seven candidates passed screening and two entered the library. Open `reference/bn-212/candidate.cif` to inspect one 12 B + 12 N cell. The directory also contains its VASP coordinates, the input, workflow and original JSON report. Counts can vary with the seed, platform and starting library.

![Graphene and diamond references, alongside a generated BN candidate.](assets/rg2-structures.png)

The relaxation targets bond geometry and topology. Assess relative energies, dynamical stability or mechanical stability with subsequent energy relaxations, phonon calculations or elastic calculations as appropriate.

## Run your own system

1. Copy a complete example into a new project. For instance, keep both para.ini and search.rgflow from bn-212. Edit elements, allowed neighbors, composition and geometry targets.
2. Open a terminal in that project. Use the full path to your executable, or copy it into the project for the commands below. In PowerShell use `.\\rg2.exe` in place of `./rg2`.
3. Inspect the planned workflow and paths, then run the search. Omit the seed for routine sampling. Add `--seed 12345` for a fixed-seed comparison.

```sh
./rg2 -p para.ini --plan
./rg2 -p para.ini --limit 3000 --report run.json
```

Rerunning in one directory reuses its slib/ library and replaces a report with the same name. Use separate working directories for independent comparisons. Each engine is single-threaded. Give independent processes their own work folders and structure libraries.

## Parameter reference

| Parameter | Example or unit | Effect |
|---|---|---|
| DIMENSION / GID | 3D space groups 1–230, 2D layer groups 1–80 | Select sampling symmetry. OUTDIMENSION independently filters the dimension of the connected network |
| LCPARA / VACUSIZE | a, b, c in Å and α, β, γ in degrees, with optional ranges | In 2D, c is the starting layer thickness. Set vacuum separately. For a flat sheet use c=0 |
| AELE / AELENUM | B N and 1-2 1-2 | Set inequivalent site counts by type. ATOMNUM limits the total after symmetry expansion |
| ANUMRAT | 1 1 or 3 4 | Composition ratio in AELE order |
| BONDS | BONDS N = C C or BONDS N = C C C | One complete local environment per line. Multiple lines allow alternatives |
| BONDLEN / BONDANG | Type-pair length in Å, central-type angle in degrees | For diamond a starting target is 1.54447 Å and 109.4712°. Calibrate targets against relevant reference structures |
| BONDLENMAX / BONDRINGMIN | Bond search multiplier / minimum ring size | Control the distance relative to target length and the shortest allowed rings |
| BONDLENTOLER / BONDANGTOLER and matching ERRMAX | Start with a reference case | These thresholds act on internal geometric error measures. Their numerical values cannot all be read directly as Å or degrees |
| TYPE / MAPELE | Distinguish C_sp2 from C_sp3 and map both to C | Types can have separate geometry. The small integers in the mixed template are identifiers. Use element symbols directly for ordinary C or BN |
| RUNLIMIT / RUNLIMITMOD | Modes 0/1/2/3 count attempts/networks/accepted/new | --limit N explicitly bounds attempts. RUNTIME is in seconds, with 0 for no time cap |
| WORKFLOW / INCLUDE | A workflow or subordinate configuration | Relative paths are resolved from the declaring file. A workflow load path is relative to the workflow |
| OUTPUTCIF / OUTPUTVASP / OUTPUTRES | 1 enables, 0 disables | Candidates go to out/, the duplicate library to slib/. The --report path is relative to the working directory |

## Native viewer and workflow tools

On Windows double-click `rg2.exe` to see diamond. Right-drag to rotate, scroll to zoom, press Space to reset, J to start or stop, S for one search step, H for help and F2 for a command. Use File to load a structure or open a parameter set in its own window. Linux provides the same search method through the command line. Any viewer that supports CIF or VASP can display the results.

Open `tools/workflow-builder.html` offline. Load a preset and edit the initialize-once, per-attempt and finalize-once sections. A typical search runs `randnet → checkcell → link → checknet → relax → accept`. A filter rejection advances to the next candidate. An input or file error stops the run. Put accept last in the search phase. Export the inputs and run them with RG2.

For learning bonding rules from a reference, start `tools/bond-studio/run.bat` or `bash tools/bond-studio/run.sh`. This optional tool needs Python 3.11+ and network access for first-time dependency installation. Import CIF, VASP or RES, classify by element, coordination or inequivalent site, inspect the proposed rules and targets, then export para.ini.

## Website examples and practice runs

| Case ID | What to run and inspect | Website source |
|---|---|---|
| `replay` · Diamond installation check | Load the same eight-atom diamond twice. In a fresh run, look for attempts=2, found=2 and new=1. The second pass tests duplicate detection. | Companion exercise |
| `bn-212` · BN in space group 212 | Generate a three-dimensional equiatomic B/N network. Each B has three N neighbors and each N has three B neighbors. Inspect the CIF or VASP files in out/. | Companion exercise |
| `diamond` · Search tetrahedral carbon | Start with four neighbors, a 109.4712° target and a 1.54447 Å bond length. Compare a generated network with the supplied diamond reference. | Companion exercise |
| `graphene` · Planar carbon networks | Search the 80 layer groups with three neighbors, a 120° target and a planar layer. Reduce GID to explore a smaller symmetry range. | [21](https://www.crystal-rg2.cn/21.html) |
| `carbon-sp2` · Three-coordinate carbon, 3D | The project example uses three C neighbors, 120° and 1.46 Å. Compare with the planar graphene case at 1.426 Å. | [12](https://www.crystal-rg2.cn/12.html) |
| `carbon-sp3` · Four-coordinate carbon, 3D | Use four neighbors, 109° and 1.54 Å in groups 75–230. Compare its wider cell and group range with the small diamond example. | [19](https://www.crystal-rg2.cn/19.html) |
| `mixed-23` · Mixed sp²/sp³ carbon | Use two carbon types in a 2:3 ratio. Every sp² site has three sp³ neighbors. Every sp³ site has two of each type. Calibrate the illustrative 1.50 Å cross-type length. | Companion exercise |
| `boron-nitride` · BN across space groups | Keep alternating B/N three-coordinate environments and explore groups 75–230. Compare the acceptance counts with the narrower bn-212 example. | [20](https://www.crystal-rg2.cn/20.html) |
| `carbon-nitride` · Graphitic carbon nitrides | Allow two- and three-coordinate N with three-coordinate C. Enable ANUMRAT = 3 4 to select only C₃N₄ compositions. | [23](https://www.crystal-rg2.cn/23.html) |
| `phosphorene` · Phosphorene layers | Allow a finite layer thickness. Use three P neighbors, 109° and 2.2 Å, and examine out-of-plane displacements in accepted structures. | [24](https://www.crystal-rg2.cn/24.html) |
| `silicon-phosphorus` · Silicon phosphides | Each allowed BONDS line names a complete Si or P environment. Change one rule at a time and compare the networks count. | [22](https://www.crystal-rg2.cn/22.html) |
| `germanium-phosphorus` · Germanium phosphides | This extension uses the Si–P coordination patterns and default Ge-related bond lengths. Calibrate the Ge–Ge and Ge–P lengths for quantitative work. | [22](https://www.crystal-rg2.cn/22.html) |
| `mosi2n4` · Mo–Si–N layers | Use four- and three-coordinate nitrogen labels, four-coordinate Si and six-coordinate Mo. Check the physical elements after mapping N4 and N3 back to N. | [11](https://www.crystal-rg2.cn/11.html) |
| `graphyne` · Insert atoms on graphene bonds | Load graphene, expand its lattice, insert carbon along each bond, switch rules, relax and export. Read graphyne.rgflow to see the operation order. | Companion exercise |
| `batch` · Process a folder of structures | Process the supplied diamond file from input/. RG2 moves consumed inputs into processed/. Use copies when adding your own structures. | Companion exercise |

The table includes the eight tutorial pages on the project website. Si–P and Ge–P share one page and have separate runnable cases here. The Ge variant uses default Ge-related lengths pending calibration. The MoSi₂N₄ input identifies Mo by symbol and follows the published bond table for four-coordinate Si and six-coordinate Mo. Where narrative and parameter lines differ, the distributed inputs follow the parameter lines for BN (1.45 Å), 3D sp² carbon (1.46 Å) and phosphorene (109°). The carbon nitride template allows variable composition by default. The website currently lists phase-transition paths and edge/surface/interface reconstruction as awaiting examples.

## Interpret a run

| Observation | What to check |
|---|---|
| attempts grows while new stays at zero | Compare networks, found, new and each stage’s rejected count in run.json. Check reciprocal bond permissions, symmetry, stoichiometry and cell ranges before increasing the budget |
| found exceeds new | Several accepted geometries may represent the same structure. Retain slib/ to build a cumulative library, or use an empty directory for an independent run |
| A reference or workflow cannot be found | Keep the complete example folder. Check relative INCLUDE, WORKFLOW and load paths and the spelling and case of filenames |
| The Windows window closes immediately | Extract the complete ZIP to a writable directory and run First-run.cmd from CMD. If CLI checks pass and the viewer fails, check the OpenGL driver |
| Linux reports permission denied or an invalid executable | Run chmod +x rg2 *.sh in the extracted folder. uname -m should return x86_64. ARM requires a separate source build |

## Cite and contact

Method paper: X. Shi, C. He, C. J. Pickard, C. Tang and J. Zhong, *Physical Review B* **97**, 014104 (2018). [DOI](https://doi.org/10.1103/PhysRevB.97.014104)

Software authors: Chaoyu He and Xizhi Shi, Xiangtan University. The original terms and third-party notices are included as LICENSE and THIRD_PARTY_NOTICES.md. For a bug report include your operating system, RG2 version, input and run.json. [Repository](https://github.com/chaoyuHe-1987/crystal-rg2) · [Project website](https://www.crystal-rg2.cn/) · [Issues](https://github.com/chaoyuHe-1987/crystal-rg2/issues)
