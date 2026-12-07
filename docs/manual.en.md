# RG² crystal structure search

**Xiangtan University · RG2 2.1.0-rc5**

Suppose every B atom must have three N neighbors. How many distinct periodic networks can satisfy that rule? RG² takes local bonding requirements as input, samples structures under crystallographic symmetry and exports candidates for further calculation.

[Choose parameters by task](#choosing-parameters-for-a-research-task) · [Complete input reference](#complete-input-parameter-reference) · [Command-line options](#command-line-options)

## Install and check your first structure

Choose the x86-64 archive for your operating system. Use the ZIP on Windows 10 (1903 or later) or Windows 11. Use the tar.gz on x86-64 Linux. Extract the entire archive to a short, writable path. Portable installation requires no administrator privileges. The search engine runs offline. Install updates in a new directory so your existing runs remain accessible.

| Environment | Installation check | Random BN search | List examples |
|---|---|---|---|
| Windows Explorer or CMD | Double-click First-run.cmd | Run-example.cmd bn-212 | Run-example.cmd --list |
| Windows PowerShell | .\\First-run.cmd | .\\Run-example.cmd bn-212 | .\\Run-example.cmd --list |
| Linux terminal | ./first-run.sh | ./run-example.sh bn-212 | ./run-example.sh --list |

From your Linux download directory:

```sh
tar -xzf RG2-2.1.0-rc5-Linux-x86_64-en.tar.gz
cd RG2-2.1.0-rc5-Linux-x86_64-en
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

## Choosing parameters for a research task

### Search for a crystal with one coordination environment

Copy the packaged `examples/bn-212` directory for a 3D BN search. Translate the chemical hypothesis into four decisions.

| Question | BN input | What to inspect after changing it |
|---|---|---|
| Which elements, in what proportion? | `AELE = B N` and `ANUMRAT = 1 1` | Count all B and N atoms in the output cell. AELENUM separately controls independent-site counts. |
| Which atoms can bond? | `BONDS B = N N N` and `BONDS N = B B B` | Each B should have three N neighbors, and each N should have three B neighbors. |
| What geometry is plausible? | `BONDLEN B N = 1.45` and `BONDANG` of 120 for both centers | Inspect lengths and angles in the CIF before adjusting an individual or aggregate tolerance. |
| Where and how long should I search? | `GID = 212` and `--limit 3000` for a trial | Compare attempts, networks, found and new in run.json. Record the seed and starting library. |

For diamond-like carbon, use four carbon neighbors, 1.54447 Å and 109.4712°. Changing only the element symbols would still request a three-coordinate network. The packaged `diamond` example supplies a complete input.

### Give the same element two different coordinations

Start from `mixed-23`. Its two populations of carbon sites have an expanded-cell sp²:sp³ ratio of 2:3. Read the neighborhood rules together with the composition.

```ini
TYPE C_sp2 = 1
TYPE C_sp3 = 2
MAPELE C C_sp2 C_sp3
AELE = C_sp2 C_sp3
ANUMRAT = 2 3
BONDS C_sp2 = C_sp3 C_sp3 C_sp3
BONDS C_sp3 = C_sp3 C_sp3 C_sp2 C_sp2
BONDANG C_sp2 = 120
BONDANG C_sp3 = 109.4712206
```

Cross-type bonds must balance. Two sp² sites supply six bond ends directed toward sp³. Three sp³ sites supply six ends directed toward sp². A 1:1 composition with the same rules would demand different counts at the two ends of the same set of bonds. Longer runs cannot resolve that mismatch. The numeric IDs distinguish the input environments. Both types export as carbon. Calibrate the cross-type length for the intended chemistry.

### Search flat, buckled or finite-thickness layers

- **Graphene**. Start from `graphene`. Use `DIMENSION = 2` for layer groups. Put zero in the third LCPARA field for coplanar initial sites, then set the image separation with VACUSIZE.
- **Phosphorene**. Start from `phosphorene`. Give the third LCPARA field a finite thickness, which allows initial out-of-plane coordinates. Specify the three-coordinate phosphorus environment. Use `OUTDIMENSION = 2` to require an actual two-dimensional connected network.
- **MoSi₂N₄**. Start from `mosi2n4`. Separate three-coordinate N3 from four-coordinate N4. A Mo center has six N4 neighbors and can support several distinct angles. The input −50 sets a soft lower angular bound. Check the final cell size and stoichiometry separately. A case name does not impose composition.

### Process existing structures and remove duplicates

Copy the entire `batch` example. Put **working copies** of input structures in LOADDIR. Use `RANDMOD = 6` and `ISWATCHING = 0` to consume a finite queue. Each file moves to OUTORIGDIR immediately after successful reading, before screening. The input copy remains there even if a later check rejects the candidate. The supplied workflow calls `relax`. To compare original coordinates, remove that command from your own workflow copy while retaining the required linking, validation and export steps.

Reuse LIBDIR to recognize structures from an earlier run on the same target. To compare parameter sets, give each its own empty library, identical input copies and the same stopping budget. OUTDIR holds exported candidates and LIBDIR stores duplicate records.

### Diagnose the stage that rejects a candidate

| Observation | First settings to inspect | How to distinguish causes |
|---|---|---|
| Many attempts, few networks | Both ends of BONDS rules, ANUMRAT, AELENUM, cell size, GID, BONDLENMAX | Balance bond ends first. Try one symmetry group known to work. Use ISHOWDETAIL for specific rejection messages. |
| Networks form but few candidates reach found | Signed BONDLEN and BONDANG targets, ERRMAX, TOLER, ESECNEARMIN | Check the reference geometry first. Distinguish a single extreme outlier from many moderate distortions using individual and aggregate limits. |
| found increases but new stays low | LIBDIR, REPEATCHECK, symmetry and coordinate matching precision | Run a known structure twice in a clean library. It should be new once and then a duplicate. Inspect the atom mapping for suspected false matches. |
| A mode-6 batch ends immediately or keeps waiting | LOADDIR, OUTORIGDIR, ISWATCHING | Check for remaining input copies and already moved files. Zero exits when the queue is empty, one waits for additional files. |

## Complete input parameter reference

Each entry gives an input line, the fresh-process engine default and what uses it. The **131 configuration names** include aliases, reserved fields and rejected legacy spellings. The rows are individual examples. Combine them with compatible dimensions, type declarations, bonding rules and input files. Use your browser’s Find command to look up a name.

- Write one uppercase setting per line. Use a decimal point, inclusive ranges such as `1-3`, usually `1` or `0` for switches, and double quotes around paths with spaces. A dash denotes no setting. Cases can override engine defaults.
- Ordinary systems can use element symbols directly. To give one element distinct angle targets or neighborhoods, declare aliases with `TYPE` and map them back with `MAPELE`. Multiple `BONDS` lines for one center specify alternative complete neighborhoods.
- Explicit relative paths for `OUTDIR`, `OUTORIGDIR`, `LIBDIR`, `LOADDIR`, `SPOINTFILENAME`, `INCLUDE`, `WORKFLOW` and `CUSTOMSEARCHBATPATH` start at the declaring file. `STRUCTLIBPATH` and external symmetry data files use the working directory.
- The main configuration reader accepts `ELESUB`, `GRIDRANDPARA`, `NAMEFMT` and `TITLEFMT`. Current workflow preflight does not recognize them as workflow `set` commands. The individual entries identify legacy cutting, naming and per-type angle settings with limited or no runtime effect.

[Elements, sites and bonding rules](#rg2-group-1) · [Symmetry, cell and dimensionality](#rg2-group-2) · [Bond geometry and acceptance](#rg2-group-3) · [Search modes, workflows and stopping](#rg2-group-4) · [Seed structures, grids and perturbations](#rg2-group-5) · [Geometry relaxation](#rg2-group-6) · [Deduplication and symmetry precision](#rg2-group-7) · [Files, batch processing and output](#rg2-group-8) · [Diagnostics and legacy inputs](#rg2-group-9)

### Reading the sign and tolerances in MoSi₂N₄

In the packaged `examples/mosi2n4/para.ini`, `BONDS Mo = N4 N4 N4 N4 N4 N4` gives Mo six neighbors of the four-coordinate N type. That makes 15 N–Mo–N angles around one Mo. With `BONDANG Mo = -50`, acute angles below 50° contribute to the penalty while different angles such as 60°, 90° and 120° can coexist freely in this term. A positive target of 50° would drive all 15 toward 50°. The lower-bound convention also suits searches where only an angular exclusion is known.

| Measured angle | Relative error for +50° | Relative error for −50° |
|---|---:|---:|
| 45° | 10% | 10% |
| 50° | 0 | 0 |
| 90° | 80% | 0 |

For positive A use `abs(θ/A − 1)`. For input −A (A>0) use `max(0, 1 − θ/A)`. Thus 45° incurs a 10% error against −50°. Acceptance depends on the individual ceiling and the RMS limit across the cell. Default relaxation pushes undersized angles upward and gives larger angles zero contribution in that term. Where a definite geometry is intended, planar three-coordinate carbon and tetrahedral four-coordinate carbon can use positive targets of 120° and 109.4712°.

In the same case, `BONDLEN N3 Mo = -2.5` and the neighbor rules designate N3–Mo as a forbidden bond. To require an actual 2.5 Å nonbonded clearance as well, add `ESECNEARMIN N3 Mo = 2.5`. The active fallback for nonbonded clearance multiplies the signed reference length by SECNEARMIN. A negative reference therefore supplies no positive clearance by itself. This illustrates a stricter variant of the website input.

For bonded atoms the active global length test uses **mean absolute relative error**. The global angle test uses **root-mean-square relative error**. The per-pair length settings `EBONDLENERRMAX` and `EBONDLENTOLER` are in Å. Per-type angle tolerance fields are parsed, but angular acceptance uses the two global limits.

In this release a type present on several inequivalent sites can appear repeatedly in the length aggregation list. In mixed systems this can affect the relative weight of different bond types. Use pair-specific ceilings and inspect exported coordinates when one bond type is decisive.

<a id="rg2-group-1"></a>

### Elements, sites and bonding rules

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `AELE = B N` | — | At the start of a new search, list exactly the physical or virtual types to generate. | Types to generate. Their order determines the entries in AELENUM and ANUMRAT. Use chemical symbols for ordinary elements. |
| `TYPE C_sp2 = 111` | — | When three- and four-coordinate carbon need independent geometry targets, give each population a name. | Name an internal type ID (1–111) before using it. Separate types can give one element distinct angle targets and allowed neighbors. |
| `MAPELE C C_sp2 C_sp3` | identity | When the search distinguishes C_sp2 and C_sp3 but exported and compared structures should contain carbon. | Physical output element followed by the virtual types to map before deduplication. A destination of 0 removes the listed types. |
| `AELENUM = 1-2 1-2` | 0 per type | Narrow the allowed independent-site counts for a small first search. Widen them if the target needs more inequivalent sites. | Number of inequivalent sites to add per type, as integers or inclusive ranges. Symmetry can expand one site into several atoms. |
| `ANUMRAT = 1 1` | 0 per type | Set 1 1 for equiatomic BN. Omit it when several stoichiometries are of interest. | Required composition of the expanded cell. All zeros skip the ratio check. Growth also uses these weights when choosing a type. |
| `BONDS B = N N N` | — | Use when neighbor identities are known. For BN specify both B with three N neighbors and N with three B neighbors. | One complete neighborhood per line. Repeated symbols count individual neighbors. Repeat the center on another line to allow an alternative. Supply 1–12 neighbors per rule. |
| `ADDBONDLIST B = N N N` | — | Keep it when reproducing a legacy input. New inputs can use the shorter BONDS spelling. | Older spelling of BONDS. Choose one spelling per rule. |
| `LINKMAX C = 4` | 12 | Use when only the coordination limit is known and neighbor species need not be specified. | Coordination limit (0–12) for a type without explicit neighborhoods. Use BONDS for neighbor identities or alternative complete coordinations. |
| `ALLOWUNSAT C = 1` | 0 | Revisit older LINKMAX-only inputs with undercoordination. For new systems enumerate allowed complete neighborhoods. | Allowed missing neighbors in the legacy LINKMAX mode. Zero requests saturation, positive values allow a deficit, negative means unrestricted by intent. One final check indexes by atom number. Use explicit BONDS alternatives for mixed systems. |

<a id="rg2-group-2"></a>

### Symmetry, cell and dimensionality

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `DIMENSION = 2` | 3 | Use 2 for graphene or phosphorene layer searches and 3 for bulk networks. | 2 selects layer-group generation with vacuum along c. 3 uses space groups. The parser also accepts 1, but the random cell and site generators have no dedicated 1D branch. |
| `GID = 75-230` | 1 | Start with one group for a known parent symmetry. Widen the range to explore polymorphs. | Group numbers to sample. Mix single IDs and inclusive ranges. Built-in 3D groups are 1–230 and 2D groups are 1–80. |
| `LCMATFILE = $layergroup` | auto | Supply this when selecting a particular built-in symmetry family or using custom symmetry operations. | Select $spacegroup, $layergroup or a symmetry-operations data file. Omission selects the built-in family by dimension. |
| `LCPARA = 3-8 3-8 0 90 90 120` | 10 10 10 90 90 90 | Choose trial cell dimensions compatible with the bonding lengths and atom budget. Set zero thickness for a flat layer and a finite thickness for buckling. | Initial a, b, c (Å), α, β, γ (degrees), each fixed or an inclusive range. In 2D, c is material thickness. Use zero for a flat sheet. |
| `VACUSIZE = 20` | 12 | Set the image separation for a slab search independently of the material thickness. | Total vacuum separation in Å added to the layer thickness during 2D generation. |
| `SURFSIZE = 1` | 1 (low-D) | Use in a finite-thickness sheet to keep highly coordinated initial sites away from the two surfaces. | Nonpositive or omitted selects 1 Å in low dimensions. In 2D, sites with maximum coordination above three are sampled inside the two surface margins. |
| `ISALIGNVACU = 1` | 1 | Enable for 2D primitive-cell exports that should keep the vacuum along c. | Reorder a 2D primitive output cell so the layer lies in ab and vacuum follows c. |
| `OUTDIMENSION = 2` | -1 | Set 2 when only bonded sheets should survive, even if the starting cell already uses a layer group. | Filter the periodic rank of the bonded graph. 0/1/2/3 select clusters, chains, layers or 3D nets. −1 skips this filter. |
| `ATOMNUM = 4-48` | 1-300 | Use to limit the cost of follow-up calculations by capping the size of the expanded candidate cell. | Inclusive filter on the total number of atoms in the expanded cell. |
| `ATOMDENS = 5-9` | -1 | Use a reference per-atom volume to exclude implausibly dense or open bulk networks. | Cell volume per atom (Å³/atom), including vacuum in slab cells. Negative endpoints disable the corresponding bounds. |
| `LCMERGETOL = 0.8` | 0.8 | Revisit when random positions merge into special sites too frequently or symmetry copies remain too close. | Distance threshold (Å) for merging nearby symmetry-equivalent positions and testing proximity during random placement. |
| `ISP1SEARCH = 1` | 0 | Use when starting from a symmetric parent but allowing symmetry breaking during linking and relaxation. | In the built-in route, reduce to P1 after generation and before linking and relaxation. A custom workflow can request makep1 explicitly. |
| `ISBONDSYMM = 1` | 1 | Keep enabled when equivalent bonds should occur across an orbit. Change it for a deliberate comparison of linking policies. | In a non-P1 group, construct and check symmetry-related bonds together. |

<a id="rg2-group-3"></a>

### Bond geometry and acceptance

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `BONDLEN B N = 1.45` | auto | Replace radius-based estimates with reference distances. Mark forbidden pairs here as well and check that the neighbor lists agree. | Reference distance in Å. Positive allows this type pair to bond, negative designates a forbidden pair. Explicit BONDS rules must agree. Zero or omission selects twice the built-in radius for like types and a mean of the self references for unlike types. See ESECNEARMIN for nonbonded clearance. |
| `BONDANG Mo = -50` | -1 | Use a positive value for a known ideal geometry and a negative one to penalize only acute angles below a chosen bound. | Central-type angle in degrees. A positive target penalizes deviations on both sides. A negative target penalizes angles below its magnitude. Range −180 to 180. Avoid zero because relative errors divide by its magnitude. |
| `BONDLENMAX = 1.3` | 5 / 1.2 | Inspect this multiplier and the starting cell when few neighbors can be linked or very distant pairs enter the candidate list. | Positive cutoff multiplier on reference lengths for candidate links. Defaults to 1.2 in RANDMOD=6 and 5 otherwise. It controls which neighbors are considered. |
| `ISCHECKBOND = 1` | 1 | Keep on for prediction. Disable only for tasks such as topology comparison where skipping geometry screening is intended. | Enable length, angle and nonbonded-distance screening in checkbond/accept. Zero skips that set of tests. Coordination, composition and duplicate checks are separate. |
| `BONDLENERRMAX = 0.18` | 0.30 | Tighten to reject a single severely distorted bond even if the overall average looks reasonable. | Maximum relative deviation per bond. With 1.45 Å and 0.18 the allowed absolute deviation is 0.261 Å. A pair-specific EBONDLENERRMAX overrides this bound. |
| `BONDLENTOLER = 0.12` | 0.15 | Tune when many moderately distorted bonds produce an unacceptable overall average. | Maximum mean absolute relative length error in the active acceptance check, counting site multiplicities. A value of 0.12 means 12% average deviation. |
| `BONDANGERRMAX = 0.30` | 0.30 | Use when one extreme angle should reject the candidate even if all other angles look reasonable. | Largest allowed relative error for any one neighbor-pair angle. Two-sided for positive targets and one-sided for negative targets. |
| `BONDANGTOLER = 0.15` | 0.15 | Use when many moderately distorted angles together make the angular geometry unacceptable. | Upper bound on the root-mean-square relative angular error over tested angles, weighted by site multiplicities. |
| `EBONDLENERRMAX B N = 0.12` | -1 | Override one pair when its allowed worst-bond deviation is known in Å. | Pair-specific maximum absolute error per bond (Å). A nonnegative value overrides the global per-bond ceiling. A negative value uses the global conversion. |
| `EBONDLENTOLER B N = 0.08` | -1 | Use when distortions of a minority bond type could be diluted by numerous other bonds. | Additional upper bound on the mean absolute length error for this pair (Å). The global relative mean is still checked. |
| `EBONDANGERRMAX Mo = 5` | -1 | Identify it when porting older files. To tighten actual individual-angle screening, change BONDANGERRMAX. | Reserved per-type angular ceiling. The parser reads it. The active checkbond uses BONDANGERRMAX. |
| `EBONDANGTOLER Mo = 3` | -1 | Recognize it in old files. Use BONDANGTOLER for the implemented aggregate angular test. | Reserved per-type average angular tolerance. The active screen uses global BONDANGTOLER. |
| `SECNEARMIN = 1.2` | 1.2 | Inspect when coordination is correct but unbonded atoms sit implausibly close. | Default minimum nonbonded distance multiplier. checkbond multiplies the signed BONDLEN, so supply a positive ESECNEARMIN for a positive clearance on a forbidden pair. |
| `ESECNEARMIN N N = 2.5` | -1 | Set a definite minimum separation for a forbidden pair or enforce a stricter clearance for one pair only. | Absolute nonbonded clearance (Å) for a type pair. A negative value inherits SECNEARMIN. Zero disables that pair’s clearance floor. |
| `BONDRINGMIN = 4` | 0 | Use 4 to rule out triangles while permitting rings of size four or greater. | Smallest allowed ring length, counted in edges. Nonpositive disables the minimum. |
| `BONDRINGINC = 5 6` | — | Use 5 6 when both pentagons and hexagons must occur in a candidate. | Require every listed ring size to occur. Integers or inclusive ranges, at most ten entries after expansion. |
| `BONDRINGEXC = 3 4` | — | Exclude selected ring sizes without excluding every smaller ring. | Reject structures containing any listed ring size. At most ten expanded entries. Sizes must not overlap the required list. |

<a id="rg2-group-4"></a>

### Search modes, workflows and stopping

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `RANDMOD = 0` | 0 | Choose 0 for random sites, 3 for growth and 6 to process existing structure files. | 0 places sites randomly, 3 grows a network layer by layer, 6 reads structures from LOADDIR. Commands determine the operations in a custom workflow. |
| `RUNLIMIT = 3000` | 0 | Start with a short search to inspect the hit rate and raise the count for a longer production run. | Stop after the counter chosen by RUNLIMITMOD reaches this value. Zero disables the count limit. |
| `RUNLIMITMOD = 0` | 0 | Use 0 to compare efficiency at equal attempt budgets. Use 3 with a time cap to collect a target number of new structures. | Count attempts (0), networks (1), accepted candidates including duplicates (2), or new structures (3). Use 0 to budget attempts. |
| `RUNTIME = 60` | 0 | Use for a timed demonstration or as a wall-clock backstop when stopping by new-structure count. | Elapsed-time limit in seconds. Zero disables it. A count limit can be active at the same time. |
| `STARTRNDSEED = 12345` | 0 | Fix for paired comparisons or reproduction of a recorded run. Omit to explore new samples. | Zero chooses an automatic seed. Omit for ordinary searches. Fix the seed, platform, workflow and initial library for repeatable comparisons. |
| `ISDETECTPRNDPERIOD = 1` | 1 | Keep the default for long built-in random searches. Change only to investigate random-stream behavior. | Detect repeated pseudorandom states in built-in random searches. A fixed seed stops on a cycle, an automatic seed can be renewed. Skipped for custom workflows and mode 6. |
| `INCLUDE = types.ini` | — | Factor out a shared type definition or bond-length table used by several cases. | Read settings from a file relative to the declaring configuration. Up to 16 nested files. Cycles are rejected. |
| `WORKFLOW = search.rgflow` | built-in | Use to change stage order or add a topology operation, as in the graphyne example. | Select a staged workflow with [init] once, [search] per attempt and [finalize] once. If used, accept must be the final [search] command. |
| `CUSTOMSEARCHBATPATH = legacy.rg` | — | Use an existing legacy command file before migrating it to a staged workflow. | Load a legacy search command file relative to the declaring file. Select one external workflow definition. |
| `INITCMD = info` | — | Use for one-time preparation such as loading a reference or displaying input information. | Engine commands to run once at startup. Separate multiple commands with semicolons. New workflows can use [init]. |
| `SRCHCMD = randnet` | — | Maintain a legacy project with its per-attempt search commands embedded in para.ini. | Legacy per-attempt commands. Repeat lines for multiple steps. Incompatible with a staged WORKFLOW. |
| `RANDPOSTRYMAX = 20` | 20 | Raise after checking the cell and site counts if placement often fails through overlaps. | Attempt budget for placing a random site when positions coincide or are too close. |
| `MAXGROWLAYER = 5` | 5 | Adjust when mode-3 growth stops too shallowly or one attempt is too costly. | Maximum number of growth layers in mode 3. |
| `MAXGROWC0 = 3` | 3 | Adjust to shift the trial budget at every growth layer. | Constant term in the mode-3 attempt budget C0+C1×i+C2×i² for layer i. |
| `MAXGROWC1 = 0.6` | 0.6 | Use for a trial budget that grows linearly with layer index. | Linear coefficient of the per-layer growth budget. |
| `MAXGROWC2 = 0.1` | 0 | Consider a nonzero value when deep layers need disproportionately more trials. | Quadratic coefficient of the per-layer growth budget. |
| `SPOINTPROB = 0.25` | -1 | Use to draw part of the site samples from a supplied set of special coordinates. | Probability of sampling a special point. Supply a positive probability up to one and a coordinate file to enable it. |
| `SPOINTFILENAME = points.txt` | samples/sp.txt | Supply when enabling special-point sampling from your fractional-coordinate file. | Special points file. Each row is fractional x y z with an optional relative weight (default 1). Maximum 300 points. |

<a id="rg2-group-5"></a>

### Seed structures, grids and perturbations

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `ISLOADFILE = 1` | 0 | Start from a known cluster, framework or substrate and generate around it. | Preload seed structures from STRUCTLIBPATH for random generation from a sample and its eligible subgroups. Mode 6 uses a separate input queue. |
| `STRUCTLIBPATH = structs` | structs | Select a nondefault seed directory or compare separate seed collections. | Seed structure directory for ISLOADFILE. Relative paths use the engine working directory. |
| `ISFIXLOADATOM = 1` | 0 | Use when the seed substrate should stay fixed while added sites can change. | Mark loaded sample atoms as fixed and skip randomizing their positions. Useful for retaining a substrate. |
| `ISCALCLOADNET = 1` | 1 | Enable when a coordinates-only seed needs a graph or substitutions require relinking. | Calculate bonds for loaded or substituted samples. Initial linking can also be requested by ISMARKCLUSTER. |
| `ISMARKCLUSTER = 1` | 1 | Use when existing molecules or clusters should be recognized as connected units for subsequent linking. | Mark connected sample atoms with a cluster ID for subsequent linking. |
| `ELESUB = 6 14 0.25` | — | Use to sample substitutions in a parent, optionally restricted to sites with one coordination environment. | For seed structures, substitute old numeric type with new at a probability from 0 to 1 (here C to Si). Optional neighbor IDs select a previously defined neighborhood. |
| `RANDRANGE = 0.4` | -1 | Use to perturb sample coordinates and allow the bonding network to be rebuilt. | Displacement scale (Å) before relinking an unfixed sample. A positive value clears bonds and moves sites. ISCALCLOADNET controls relinking. |
| `PERTUBRANGE = 0.8` | 0.8 | Use to explore local geometric variants of a known topology while retaining its connections. | Post-link displacement scale (Å) for an unfixed sample, keeping the existing connectivity. Nonpositive disables. Use the spelling PERTUBRANGE. |
| `PERTRATE = 0.5` | 1 | Use for sparse perturbations that move only a subset of independent sites. | How many inequivalent sites to move. Positive gives a fraction, negative an absolute count. An enabled perturbation selects at least one eligible site if available. |
| `PERTNORM = 1` | 0 | Use for directional trials with a normalized displacement before anisotropic scaling. | Normalize the random displacement direction and reapply the perturbation matrix to sample its surface. |
| `PMAT = 1 0 0 0 1 0 0 0 0` | identity | Use for planar, axial or anisotropic perturbations across the seed structure. | Global displacement matrix, entered as nine numbers. The example permits xy-plane perturbations. |
| `EPMAT 6 = 0 0 0 0 0 0 0 0 0` | PMAT | Override the perturbation direction or suppress motion for one type while retaining PMAT for the others. | Override PMAT for a numeric type ID. The example suppresses sample perturbations for carbon. |
| `TMAT = 1 0 0 0 1 0 0 0 0` | identity | Constrain coordinate relaxation, for example to suppress out-of-plane moves. | Transform coordinate relaxation moves. This example suppresses z motion in the default method. |
| `ETMAT 6 = 0 0 0 0 0 0 0 0 0` | TMAT | Constrain relaxation for one type while leaving other species free. | Per-type relaxation movement matrix indexed by numeric type. Freeze or constrain a selected type. |
| `CMAT = 1.02 0 0 0 1 0 0 0 1` | — | Prepare starting seeds under a specified stretch, compression or shear. | Left-multiply the loaded sample cell matrix. The example stretches Cartesian x by 2%. |
| `RMAT = 2 0 0 0 1 0 0 0 1` | — | Create a starting supercell or re-express a seed in a different cell basis. | Redefine a loaded sample cell, including supercells. RMAT precedes CMAT if both are set. |
| `ISGENRANDGRID = 1` | 0 | Exclude occupied parts of a seed substrate or cluster before adding new sites. | Build an exclusion grid around sample atoms when placing new sites. |
| `GRIDRANDITV = 0.2` | 0.1 | Adjust when narrow allowed regions contain no sample points or fine-grid preparation is costly. | Grid spacing in Å. Smaller spacing increases the number of grid points. |
| `GRIDRANDREPRAD C = 1.2` | radius | Adjust when a species’ default radius permits overlaps or leaves too little space. | Exclusion radius (Å) around an existing sample atom of this type. Defaults to the built-in element radius. |
| `GRIDRANDPARA = sphere 0.5 0.5 0.5 0 2` | — | Confine sampling to a shell, slab, cylinder or a prescribed region outside a substrate. | Permitted grid region. The example is a 2 Å sphere at the cell center. Shapes are anywhere, range, sphere, cylind and layer. Prefix outof to exclude a region. |

<a id="rg2-group-6"></a>

### Geometry relaxation

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `AN_STEP_METHOD = 2` | 2 | Start with 2. Change to reproduce a historical run or compare the coordinate-update algorithms. | Choose only 0, 1 or 2. Method 0 uses distance adjustments, 1 explicitly moves angle vertices and neighbors, 2 descends a numerical gradient of length and angle error. |
| `RELAX_REP = 1` | 0 | Try with method 0/1 when nearby atoms crowd one another. | Enable the repulsion step in position methods 0 and 1. |
| `RELAX_LEN = 1` | 1 | Use in methods 0/1 to isolate the contribution of length updates. | Enable length moves in position methods 0 and 1. Method 2 weights the length objective using AN_STEP_LEN. |
| `RELAX_ANG = 1` | 1 | Use in methods 0/1 to isolate the effect of angle moves. | Enable angle moves in position methods 0 and 1. Method 2 weights angles using AN_STEP_ANG. |
| `AN_STEP_REP = 0.003` | 0.003 | Tune after enabling repulsion in method 0/1 if the corresponding moves are too large or small. | Repulsive step coefficient when the repulsion step is enabled in methods 0/1. |
| `AN_STEP_LEN = 0.3` | 0.3 | Adjust the balance between correcting bond lengths and correcting angles. | Length step coefficient, also the weight of squared length deviations in the default geometric objective. |
| `AN_STEP_ANG = 0.1` | 0.1 | Revisit when lengths improve but angular deviations remain large after checking the intended angle target. | Angle step coefficient and weight of squared angular deviations in the default objective (internally in radians). |
| `AN_STEP_CELL = 50` | 50 | Adjust if the cell changes too aggressively or remains nearly unchanged during relaxation. | Scale the cell update derived from changes in the geometric objective under trial cell distortions. |
| `AN_STEP_INTV = 0.001` | 0.001 | Use for cell finite-difference sensitivity trials or reproduction of an older optimization. | Trial increment of a cell-matrix component used to calculate the numerical response of the objective. |
| `AN_STEP_POS_DIFF = 0.00001` | 0.00001 | Revisit when the optimizer switches to cell updates too early or rarely reaches them. | When the change in the position-step measure falls below this threshold, relax attempts a cell step. |
| `AN_STEP_CELL_DIFF = 0.0001` | 0.0001 | Test sensitivity of the final geometry to the cell convergence criterion. | Once the position criterion holds, relax converges if the cell-step measure also changes by less than this value. |
| `AN_STEP_MAX = 1500` | 1500 | Inspect when many candidates exhaust their step budget. Try a longer run on one representative structure. | Maximum iterations in a relax call per candidate, at least one. |

<a id="rg2-group-7"></a>

### Deduplication and symmetry precision

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `REPEATCHECK = 3` | 3 | Inspect apparent duplicates or compare outputs with and without duplicate filtering. | Bit mask 0–7. Zero disables comparison. Add 1 for symmetry matching, 2 for point-set matching and 4 for basic properties. The default 3 combines 1 and 2. |
| `SYMPREC = 0.3` | 0.3 | Assess sensitivity when small distortions change the detected group or primitive cell. | Tolerance passed to symmetry finding and primitive/conventional cell detection. Input must lie strictly between 0 and 1. |
| `COORDSORTPREC = 0.1` | 0.1 | Adjust when nearly equal coordinates reorder inequivalent sites during symmetry comparison. | Coordinate sorting tolerance (Å) when ordering inequivalent sites for comparison. |
| `COORDCMPPREC = 0.2` | 0.2 | Use when residual offsets after sorting may represent numerical noise or real displacements. | Distance tolerance (Å) for comparing sorted coordinates during symmetry matching. |
| `COORDMATCHPREC = 0.3` | 0.3 | Tune when slight distortions prevent point-set matches or distinct structures seem to merge. | Distance tolerance (Å) for matching sites in the point-set comparison. |
| `SETGIDPREC = 0.001` | 0.001 | Use for explicit setgid operations or subgroup assignment of a seed with near-equivalent positions. | Coordinate tolerance (Å) for subgroup assignment through setgid. |
| `ISCMPSKIPBASE = 1` | 0 | Use for candidates sharing a marked substrate when comparing the added structure. | Skip marked substrate atoms in applicable comparison steps for structures built on a base. |

<a id="rg2-group-8"></a>

### Files, batch processing and output

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `LOADDIR = input` | input | Point a mode-6 batch at working copies of existing structures to relax, screen and deduplicate. | Input queue for mode 6. The oldest file is read first and moved after reading. Put working copies here. |
| `OUTORIGDIR = processed` | outorig | Use a separate processed-input directory to track which queued files were consumed. | Destination of successfully read queue files. The move occurs before screening. |
| `ISWATCHING = 1` | 0 | Enable to consume files delivered over time. Use zero for a fixed dataset. | Wait for more files when the queue empties. With zero, an empty queue ends batch input. |
| `WATCHINTV = 0.5` | 0.5 | Balance responsiveness to new files against polling frequency. | Polling interval in seconds while waiting for queued structures. |
| `OUTDIR = out` | out | Keep candidate structures from different parameter choices in separate output directories. | Directory for exported structures after screening and comparison. |
| `LIBDIR = slib` | slib | Reuse to continue duplicate tracking. Use fresh separate libraries for independent comparisons. | Persistent duplicate library. Reusing it takes previously stored structures into account. |
| `OUTPUTRES = 1` | 1 | Enable for RES-based workflows or exchange with an existing RES collection. | Write RES structures. Multiple format switches may be enabled together. |
| `OUTPUTCIF = 1` | 0 | Enable for inspection and exchange in crystallographic viewers. | Write CIF for crystallographic visualization and exchange. |
| `OUTPUTVASP = 1` | 0 | Enable for downstream VASP or other POSCAR-compatible tools. | Write VASP/POSCAR coordinates. |
| `OUTPUTCELL = 1` | 0 | Enable when the downstream tool imports the CELL format. | Write lattice vectors and atomic positions in CELL format. |
| `OUTPUTORIGCELL = 1` | 1 | Use to inspect coordinates in the same cell used during the search. | Write the search cell (orig suffix). Enable at least one cell type and one format. |
| `OUTPUTPRIMCELL = 1` | 0 | Export a smaller primitive cell for downstream calculations such as band structures. | Write a primitive cell (prim). See ISALIGNVACU for 2D output. |
| `OUTPUTCONVCELL = 1` | 0 | Use for crystallographic presentation or comparison against experimental conventional cells. | Write a symmetry-derived conventional cell (conv). |
| `NAMEFMT = sample` | — | Recognize it when importing a project that attempted custom export naming. | Legacy filename template accepted by the parser. Normal exports use the built-in naming routine and retain its filenames. |
| `TITLEFMT = sample` | — | Recognize the limitation when migrating a file with a custom title template. | Legacy title template accepted by the parser. The ordinary export path generates its own title. |

<a id="rg2-group-9"></a>

### Diagnostics and legacy inputs

| Input example | Default | When to use it | Effect and scope |
|---|---|---|---|
| `ISHOWDETAIL = 1` | 0 | Enable for a short diagnostic run when many attempts yield few networks or accepted structures. | Print detailed diagnostics, including candidate rejections. Useful when a search yields no structures. |
| `ISHOWGUI = 1` | 1 | Consult when migrating a legacy GUI preference. New scripts can select the mode on the command line. | Legacy display flag. Use --gui or --no-gui to select the interface in the current Windows executable. |
| `DEBUG_CALCNET_METHOD = 0` | 0 | Compare which graphs arise from the two nearest-neighbor link orderings. | Bond construction order. Zero prioritizes nearest pairs globally, one works locally. |
| `DEBUG_LOG_SEARCH_STAT_INFO = 10` | 10 | Set the reporting cadence for long searches or shorter diagnostic runs. | Interval in seconds for periodic search statistics. |
| `DEBUG_LOG_RANDSEQ = 100` | 0 | Use to locate divergence between runs that start from the same seed. | Log the random sequence at intervals of N attempts. Zero disables. |
| `DEBUG_SAVE_BADBONDSYM = 1` | 0 | Capture a failing structure to inspect an inconsistent orbit of bonds. | Save diagnostic structures when bond symmetry fails. |
| `DEBUG_SAVE_BEFORE_RAND = 1` | 0 | Compare a seed against its randomized version. | Save a snapshot of the initial sample before randomization. |
| `DEBUG_SAVE_BEFORE_RELAX = 1` | 0 | Compare the initial connected candidate with its relaxed geometry. | Save the trial structure before relaxation. |
| `DEBUG_SAVE_REDUP = 1` | 0 | Examine the actual candidates flagged as duplicates. | 0 outputs new structures, 1 also saves duplicates, 2 outputs only duplicates. |
| `DEBUG_SAVE_REDUP_BEFORE_RELAX = 1` | 0 | Trace different starting geometries that end up as one duplicate class. | Save pre-relaxation snapshots of candidates later marked as duplicates. |
| `DEBUG_SAVE_RELAX_SNAPSHOTS = 2` | 0 | Visualize the trajectory or locate the iteration where geometry changes sharply. | Relaxation trajectory bit mask. 1 gives separate CIF frames, 2 one combined CIF, 4 a combined ARC. Add flags to combine formats. |
| `DEBUG_SAVE_RELAX_SNAPSHOTS_PREC = 0.02` | 0.02 | Adjust frame density when snapshots are excessive or small displacements matter. | Coordinate-change threshold (Å) for a new snapshot. A negative value requests a frame every step. |
| `DEBUG_CMP_SHOW_MATCH_LIST = 1` | 0 | Inspect the atom-to-atom mapping behind a successful comparison. | Print atom correspondences for a successful point-set match. |
| `DEBUG_CMP_DIFFER = 1` | 0 | Recognize it in older diagnostics. Use the match-list output when inspecting actual correspondences. | Legacy disagreement diagnostic. An earlier return in the current matching path prevents the intended dump. |
| `DEBUG_SLIB_CHECKDUP = 1` | 0 | Check a previously used, copied or merged library for duplicates at load time. | Check for existing duplicates while loading the structure library. |
| `ISCUT = 1` | 0 | Check this when porting an older cutting recipe. Use DIMENSION, LCPARA and VACUSIZE to generate a 2D starting cell. | Legacy cutting switch. Parsed and stored. Current search does not implement this cut. |
| `CUTRANG = 0-1 0-1 0.25-0.75` | 0-1 × 3 | Read it to understand the intended region of an older input. Inspect the exported geometry for the actual cell. | Three fractional coordinate intervals for the legacy cut feature. Parsed only in this release. |
| `ISLCREPU = 1` | — | Remove this line when an old configuration reports the deprecation warning. | Obsolete. A warning is issued and the value is ignored. Omit in new inputs. |
| `LCREPRANGE = 1` | — | Remove this retired range setting when migrating a legacy configuration. | Obsolete. Accepted with a warning and ignored. |
| `CMPPREC = 0.2` | — | If an older file immediately fails on this line, choose the replacement for sorting, comparison or point matching. | Removed. Produces an input error. Use COORDSORTPREC, COORDCMPPREC or COORDMATCHPREC according to purpose. |

## Enumerate inequivalent supercells

Extract all files. On Windows x64, double-click Run-supercells.cmd. On Linux x86-64 run `./run-supercells.sh`. The sample writes 181 distinct supercells of two-atom graphene for area indices 2–30, with one VASP file per orbit and one cells.tsv manifest.

To process your own structure, copy parent.vasp next to the binary and run

```sh
./rg2 -c "load parent.vasp; fscell -unique -2d 3 -cmin 2 -cmax 100 -o my-cells"
```

In PowerShell use `.\rg2.exe --no-gui` in place of `./rg2`. For bulk crystals omit `-2d 3`. For the supplied eight-atom diamond conventional cell try `load examples/diamond/diamond.vasp; fscell -unique -cmin 1 -cmax 8 -o cubic`. Use a new directory for each run. In the Windows viewer, load the parent and press F2 to enter the same fscell command.

The method enumerates column Hermite normal forms by index. Matrices related by M₂ = R M₁ U generate the same orbit. R is an integer operation of the decorated parent’s point group and U is unimodular. In 2D only rotations preserving both the chosen plane and the fixed vacuum axis are used. This counts distinct translation sublattices for later decorations or defects. A repeated, undecorated parent has the same underlying infinite structure in every cell. All indices refer to the provided input cell, including when it is a conventional cell.

- `-cmin` defaults to 1. `-cmax` is required, inclusive. `-2d 1/2/3` fixes a/b/c, respectively.
- `-tol` selects the spglib parent-symmetry tolerance (default 0.0001). Inspect the detected group and rotation count, especially for distorted structures. With `-g 0`, only changes of supercell basis are removed.
- `-l 1` writes the manifest only. Otherwise every representative is exported to VASP. `-o` must be a new directory under an existing parent. Completion renames partial.tsv to cells.tsv. This mode supports the options listed in `fscell -unique -h`. Legacy shape/depth filters remain in the original command.
- The manifest lists index, class, orbit size, atom count, filename and H/M matrices in row-major order. H gives the enumeration basis in the original parent axis order. M is the exported basis, with A_super = A_parent M for lattice vectors as columns. 2D outputs use a shortened in-plane basis. 3D uses HNF. VASP output carries geometry and species. Apply desired selective-dynamics constraints separately.
- For graphene, index 3 yields two orbits. N3-id2.vasp is the √3×√3 cell, with a=b=4.26085 Å and γ=120°. Restricting output to hexagonal cells would miss the other orbit.

Graphene at area indices 2–100 gives 1,627 orbits covering 8,298 sublattices, including 37 hexagonal representatives. Conventional eight-atom diamond at 3D indices 1–8 gives 65 orbits covering 390 sublattices. Use the existing `scell 3 2 1` to specify repeat counts along individual axes.

## Command-line options

At the `rg2>` prompt, type `help` for the command reference. Use `fscell -h`, `fscell -help` or `fscell --help` for the legacy supercell search. Use `fscell -unique -h` for symmetry-distinct supercells by index.

| Option | Effect |
|---|---|
| `-p, --config FILE` | Configuration file, default para.ini for a search. |
| `-w, --workflow FILE` | Override the workflow. |
| `--set "KEY VALUE"` | Override a setting. Repeat for more. |
| `--seed N` | Set a fixed seed, 1–2147483647. |
| `--limit N` | Limit attempts to N≥1 and set the count mode to 0. |
| `--validate` | Read and validate input without running workflow commands. |
| `--plan` | Validate and display the workflow, destinations and limits. |
| `--report FILE` | Write a JSON report, relative to the working directory. |
| `--trace` | Trace workflow commands with file and line. |
| `--cwd DIR` | Change directory before reading input. |
| `-c "COMMANDS"` | Execute semicolon-separated engine commands and stop on failure. |
| `-t` | Interactive command console. Enter help to list commands. |
| `-g, --gui` | Open the Windows native viewer. |
| `--open FILE` | Open a structure in the Windows viewer. |
| `-ng, --no-gui` | Run without a viewer. |
| `-s, --quiet` | Suppress normal output and keep errors. |
| `-v, --version` | Show engine version and author declaration. |
| `-h, --help` | Display command-line help. |

Inspect the actual stages with `rg2 -p para.ini --plan`. The reference follows the release sources in `src/frontend/Input.cpp`, `src/AtomNet/AtomNet_Settings.cpp`, `AtomNet_DatStruct.cpp`, `AtomNet_Optimize.cpp` and the corresponding modules. [Versioned engine source](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-v2.1.0-rc5-source.zip) · [Website MoSi₂N₄ input](https://www.crystal-rg2.cn/11.html)

## Native viewer and workflow tools

**Type a command on Windows.** Double-click `rg2.exe` and click its companion console. At `rg2>`, enter `info` and press Enter to inspect the current structure. You can also press **F2** in the viewer, type a command and press Enter. Both inputs act on the same structure. Try the first line in the console and the second in the F2 field to export four-atom graphene.

```text
load examples/graphyne/graphene.vasp
scell 2 1 1; save graphene-2x1.vasp
```

For a console-only session, double-click `Command-prompt.cmd` or run `.\rg2.exe -t -p para.ini` in PowerShell. Type `exit` to end the current RG² session. `First-run.cmd` runs the installation check. Its final “Press any key to close this window” prompt closes that launcher.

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
