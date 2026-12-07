## 中文

Windows 和 Linux 英文包均已更新。总帮助、命令参数、图形窗口、轨迹与视角帮助、诊断、启动提示和随包声明均已英文化。输入 `fscell -h`、`fscell -help` 或 `fscell --help` 均可查看说明。

本版修复 Windows 原生窗口的命令输入。双击 **rg2.exe** 后，可在黑色控制台的 **rg2>** 输入命令，按回车执行，并在图形窗口查看同一结构。图形窗口按 **F2** 可立即键入。双击 **Command-prompt.cmd** 可开启纯命令行。

可用 `fscell -unique`。指定倍率后，程序按母结构对称性枚举二维或三维非等价超胞，每类写出一个 VASP 文件和对应的整数扩胞矩阵。Windows 双击 **Run-supercells.cmd**，Linux 运行 **./run-supercells.sh**，即可生成石墨烯 2–30 倍的 181 个超胞。另附 2–100 倍的全部 1,627 个结构，可直接用于后续计算。

新版手册由 BN、混合配位碳、二维层和批处理带读。131 个配置名分别给出写法、默认值、使用场景和实际作用，并提供按拒绝阶段排查的方法。单独下载 RG2-Manual-zh-CN.html 即可离线阅读。MoSi₂N₄ 案例解释负键角、负键长和非键距。

下载与你的系统和语言匹配的运行包，完整解压。Windows 双击 **First-run.cmd**，Linux 运行 **./first-run.sh**。自检连续读取同一金刚石两次，预期有 1 个新结构。随后可运行 **Run-example.cmd bn-212** 或 **./run-example.sh bn-212**，按官网的 BN 成键条件做一次随机搜索。

每包有 15 个可运行案例和同语言的离线手册 **Manual.html**。官网 8 个案例页全部收录，Si–P、Ge–P 分别提供输入。Windows 版含原生结构窗口，Linux x86-64 版为静态命令行程序。SHA256SUMS.txt 提供完整下载包的校验值。

## English

Both English portable editions now use an English engine. Console help, supercell options, viewer and trajectory controls, diagnostics, launcher prompts and package notices are in English. Enter `fscell -h`, `fscell -help` or `fscell --help`; use `fscell -unique -h` for the symmetry-based enumerator.

The Windows viewer now accepts commands in its companion console. Double-click **rg2.exe**, type **info** at **rg2>**, and press Enter. The **F2** editor focuses the command field immediately. Both inputs act on the displayed structure. Use **Command-prompt.cmd** for a console-only session.

Use `fscell -unique` for symmetry-distinct 2D or 3D supercells of a given parent. Each class has a VASP file and an integer transformation matrix. **Run-supercells.cmd** (Windows) and **./run-supercells.sh** (Linux) generate 181 graphene supercells at indices 2–30. The separate graphene dataset contains all 1,627 representatives at indices 2–100.

The rewritten manual walks through BN, mixed carbon, layers and batch processing. Each of 131 configuration names has an input example, default, use case and runtime effect. A diagnostic table follows the screening stages. Download RG2-Manual-en.html to read the illustrated manual offline. The MoSi₂N₄ example explains signed angle targets, forbidden bonds and nonbonded clearance.

Extract the archive matching your OS and language. Run **First-run.cmd** on Windows or **./first-run.sh** on Linux. The installation check reads diamond twice and should export one distinct structure. Then try **Run-example.cmd bn-212** or **./run-example.sh bn-212** for a random BN search.

Each archive includes **Manual.html** and 15 runnable examples. All eight website tutorials are represented, with separate Si–P and Ge–P inputs. Windows includes the native structure viewer. Linux ships a static x86-64 CLI. Check your archive against SHA256SUMS.txt.
