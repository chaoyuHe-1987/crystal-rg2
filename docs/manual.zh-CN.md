# RG² 晶体结构搜索使用手册

**湘潭大学 · RG2 2.1.0-rc2 · 双语发行修订 1**

如果已知每个 B 周围应有三个 N，那么有多少种不同的周期连接方式能满足这个条件？RG² 把这类局域成键要求作为搜索输入，用对称性缩小采样范围，给出可进一步计算的晶体结构。

## 安装与第一次运行

选与系统匹配的 x86-64 运行包。Windows 10（1903 及以后）或 Windows 11 使用 ZIP；Linux x86-64 使用 tar.gz。把整个包解压到自己可以写入的短路径。便携安装不需要管理员权限，核心搜索可离线运行。更新版本时解压到新目录，已有研究结果保存在原来的 runs 文件夹。

| 环境 | 金刚石自检 | 随机搜索 BN | 查看全部案例 |
|---|---|---|---|
| Windows 双击或 CMD | 双击 First-run.cmd | Run-example.cmd bn-212 | Run-example.cmd --list |
| Windows PowerShell | .\\First-run.cmd | .\\Run-example.cmd bn-212 | .\\Run-example.cmd --list |
| Linux 终端 | ./first-run.sh | ./run-example.sh bn-212 | ./run-example.sh --list |

Linux 解压示例（在下载目录执行）：

```sh
tar -xzf RG2-2.1.0-rc2.1-Linux-x86_64-zh-CN.tar.gz
cd RG2-2.1.0-rc2.1-Linux-x86_64-zh-CN
./first-run.sh
```

安装自检会两次读取同一个八原子金刚石。末尾应有 `attempts=2, … found=2, new=1`。打开本次 `runs/replay-…/out/` 的 CIF 或 VASP 即可查看晶胞。每次启动器都会复制输入到新的工作目录，已有计算的结果可以保留。

## 从成键设想到第一个候选

以 `bn-212` 为例。三维空间群设为 212，B 和 N 的比例为 1∶1。两条规则分别给出 B 和 N 的完整第一近邻环境。目标 B–N 距离为 1.45 Å，两种中心的键角都取 120°。程序在群对称性下生成原子位置，再按允许的邻居组合，从近到远尝试关联。周期边具有跨胞平移信息，一个有限的商图因此能描述无限周期网络。通过成网条件后，程序以保持连接关系为目标调整坐标和晶格，再检查几何条件、进行查重，写出新结构。

```ini
AELE = B N
ANUMRAT = 1 1
BONDS B = N N N
BONDS N = B B B
BONDLEN B N = 1.45
BONDANG B = 120
BONDANG N = 120
```

以上是参数节选；可运行的完整输入在 `examples/bn-212/para.ini`。默认随机搜索采用自动种子。随包有一次独立的对照计算，固定种子 12345，在空结构库中尝试 3,000 次，20 次成网、7 个通过筛选、2 个入库。打开 `reference/bn-212/candidate.cif` 可以看到其中一个含 12 个 B、12 个 N 的晶胞。同目录有该次输入、流程、VASP 坐标及原始 JSON 报告。不同种子、平台或已有结构库会改变计数。

![石墨烯与金刚石参照结构，以及 RG2 搜索产生的 BN 候选。](assets/rg2-structures.png)

RG² 的几何整理围绕设定的键长、键角和拓扑进行。若要判断候选的相对能量、动力学稳定性或力学稳定性，还需另行做总能量优化、声子或弹性计算。

## 跑自己的体系

1. 选最接近的模板，将整个案例目录复制成自己的项目。例如复制 `examples/bn-212`，保留 `para.ini` 与 `search.rgflow`。在参数文件中更换元素、配位、组分和几何目标。
2. 在新项目中打开终端，用 RG2 可执行文件的完整路径运行下面命令。示例假设可执行文件已复制到项目中。Windows PowerShell 将 `./rg2` 换为 `.\\rg2.exe`。
3. 阅读预检列出的流程和路径，再执行搜索。普通随机搜索不用设置种子。重做一项固定对照时才加 `--seed 12345`。

```sh
./rg2 -p para.ini --plan
./rg2 -p para.ini --limit 3000 --report run.json
```

在同一个工作目录再次运行会沿用 `slib/`，同一报告文件名也会被重写。对比不同参数时，复制输入到新目录。单个核心为单线程；多个独立进程应分别使用自己的工作目录和结构库。

## 参数速查

| 参数 | 怎样设 | 对搜索的影响 |
|---|---|---|
| DIMENSION / GID | 三维 3，空间群 1–230；二维 2，层群 1–80 | 指定采样的对称性。OUTDIMENSION 可单独限制成网后的连通维数 |
| LCPARA / VACUSIZE | a、b、c（Å）与 α、β、γ（度）可给范围 | 二维 c 表示起始层厚，真空单独设置。平面模板取 c=0 |
| AELE / AELENUM | 例如 B N 与 1-2 1-2 | 每类的非等价原子数范围；对称展开后总数由 ATOMNUM 限制 |
| ANUMRAT | 如 1 1 或 3 4 | 按 AELE 顺序指定组分比例 |
| BONDS | 如 BONDS N = C C 或 BONDS N = C C C | 一行是一种完整环境。两行表示 N 可以采用这两种配位之一 |
| BONDLEN / BONDANG | 类型对键长（Å），中心类型键角（度） | 四配位碳可从 1.54447 Å、109.4712° 起步；目标应与参照体系一致 |
| BONDLENMAX / BONDRINGMIN | 成键距离倍率 / 最小环长 | 前者相对目标键长，后者限制网络中的小环 |
| BONDLENTOLER / BONDANGTOLER、对应 ERRMAX | 参照同类案例逐步调整 | 用于内核几何误差判据。不能把这些数都直接解读成 Å 或角度 |
| TYPE / MAPELE | 混合碳使用 C_sp2、C_sp3，输出均映射为 C | 分类后可分别给目标。沿用模板的小整数是类型标识；普通单元素或 BN 输入直接用元素符号 |
| RUNLIMIT / RUNLIMITMOD | 默认教学案例按尝试计数；0/1/2/3 模式依次按尝试/成网/通过/新增计数 | 命令行 --limit N 明确限制尝试次数。RUNTIME 单位秒，0 为不限时 |
| WORKFLOW / INCLUDE | .rgflow 或子参数文件路径 | 相对路径以声明它的文件为基准。工作流的 load 同样以流程文件为基准 |
| OUTPUTCIF / OUTPUTVASP / OUTPUTRES | 1 启用，0 关闭 | out/ 写候选，slib/ 存查重库。--report 文件名相对进程工作目录 |

## 原生窗口与自定义流程

Windows 双击 `rg2.exe` 看金刚石。右键拖动旋转，滚轮缩放，空格复位，J 开始或停止搜索，S 搜索一步，H 显示帮助，F2 输入命令。在“文件”菜单中可以载入结构或另开一个参数项目。Linux 版提供同一搜索方法的命令行入口，结果可用支持 CIF/VASP 的晶体查看器打开。

离线打开 `tools/workflow-builder.html`，载入算例，编辑 `[init]`、`[search]`、`[finalize]`。可依次设置 `randnet → checkcell → link → checknet → relax → accept`。阶段筛选失败会跳到下一个候选；输入或文件错误会中止运行。把 accept 放在每轮的最后。导出的输入包用于 RG2 命令行。

如需从已有晶体提取每类中心的邻居组合，可启动 `tools/bond-studio/run.bat`（Linux 用 `bash tools/bond-studio/run.sh`）。这个可选工具需要 Python 3.11+，首次安装依赖需联网。导入 CIF、VASP 或 RES，选择按元素、配位或非等价位点分类，核对目标值后导出 para.ini。

## 官网算例与配套练习

| 案例名 | 操作与观察 | 官网原页 |
|---|---|---|
| `replay` · 金刚石安装自检 | 连续读取同一份八原子金刚石。新目录应得到 attempts=2、found=2、new=1，第二次读取检验查重。 | 配套练习 |
| `bn-212` · 212 号空间群 BN 随机搜索 | 要求 B∶N 为 1∶1，B 周围有三个 N，N 周围有三个 B。查看 out/ 中通过筛选的 CIF 或 VASP 结构。 | 配套练习 |
| `diamond` · 四配位碳随机搜索 | 每个 C 连接四个 C，目标角 109.4712°、键长 1.54447 Å。将搜索所得网络与附带的金刚石参照比较。 | 配套练习 |
| `graphene` · 二维石墨烯网络 | 在 80 个层群中搜索平面三配位碳网络，目标角 120°。可缩小 GID 观察群范围对采样的影响。 | [21](https://www.crystal-rg2.cn/21.html) |
| `carbon-sp2` · 三维全 sp² 碳 | 官网算例取三配位、120°、1.46 Å；可与目标键长 1.426 Å 的平面石墨烯案例对照。 | [12](https://www.crystal-rg2.cn/12.html) |
| `carbon-sp3` · 三维全 sp³ 碳 | 在第 75–230 号空间群用四配位、109°、1.54 Å 搜索。可与较小的金刚石搜索范围对照。 | [19](https://www.crystal-rg2.cn/19.html) |
| `mixed-23` · 三四配位混合碳 | 两类碳比例为 2∶3。sp² 位点连接三个 sp³，sp³ 位点各连两个 sp² 和 sp³。交叉键长 1.50 Å 为示例值，可按参照结构校准。 | 配套练习 |
| `boron-nitride` · 广域三维 BN | 保留 B/N 交替三配位，在第 75–230 号空间群搜索，与限制在 212 号群时的筛选计数比较。 | [20](https://www.crystal-rg2.cn/20.html) |
| `carbon-nitride` · 二维石墨相氮化碳 | 允许 N 有两配位、三配位两种环境，C 为三配位。若只研究 C₃N₄，可启用 ANUMRAT = 3 4。 | [23](https://www.crystal-rg2.cn/23.html) |
| `phosphorene` · 二维层状磷烯 | 允许有限层厚，设置三个 P 近邻、109°、2.2 Å，可检查候选结构中的面外起伏。 | [24](https://www.crystal-rg2.cn/24.html) |
| `silicon-phosphorus` · 二维硅磷网络 | 每条 BONDS 给出一种完整的 Si 或 P 局域环境。一次只调整一条规则，比较 networks 计数。 | [22](https://www.crystal-rg2.cn/22.html) |
| `germanium-phosphorus` · 二维锗磷网络 | 由 Si–P 配位模式扩展而来，Ge 相关键长使用内核默认值。定量研究应先校准 Ge–Ge 与 Ge–P 目标。 | [22](https://www.crystal-rg2.cn/22.html) |
| `mosi2n4` · 二维 Mo–Si–N 层 | 将两类氮分别标记为 N4、N3，设置四配位 Si、六配位 Mo，检查导出后两类氮是否均映射为 N。 | [11](https://www.crystal-rg2.cn/11.html) |
| `graphyne` · 石墨烯键上插入原子 | 载入石墨烯，放大晶格、沿键插入碳原子，再切换成键规则、优化并输出。可在 graphyne.rgflow 中逐步查看。 | 配套练习 |
| `batch` · 批量处理已有结构 | 从 input/ 读取随包的金刚石。已读取的文件会移到 processed/；加入自己的结构时请使用副本。 | 配套练习 |

官网的 8 个案例页在下表全部列出。Si/Ge–P 同页介绍两种体系，这里各有一个入口。Ge 相关键长采用默认值，定量研究前应校准。MoSi₂N₄ 使用元素符号 Mo，按官网成键表设置 Si 四配位、Mo 六配位。参数行与网页叙述有差异时，BN（1.45 Å）、三维 sp² 碳（1.46 Å）、磷烯（109°）沿用网页参数行。C–N 模板默认允许组分变化。官网“结构相变及路径”和“边缘-表面-界面重构”两栏目前标为等待更新。

## 如何判断一次搜索

| 看到的现象 | 检查办法 |
|---|---|
| attempts 增加，new 仍为 0 | 打开 run.json，比较 networks、found、new 以及各阶段 rejected。先核对两端的配位许可、空间群、组分与晶胞大小，再决定是否扩大尝试预算 |
| found 大于 0，new 较少 | 通过筛选的结构可能重复。用 slib/ 继续积累结果；需要独立对照时另建空工作目录 |
| 找不到流程或参照结构 | 保持整个案例目录；检查 INCLUDE、WORKFLOW、load 的相对路径及文件名大小写 |
| Windows 窗口一闪而过 | 完整解压到可写目录，在 CMD 运行 First-run.cmd 读取错误。若自检通过但图形窗口无法打开，检查 OpenGL 驱动，仍可使用命令行 |
| Linux 提示权限或格式错误 | 在解压目录执行 chmod +x rg2 *.sh；uname -m 应为 x86_64。ARM 主机需从源码另行编译 |

## 引用与反馈

方法论文：X. Shi, C. He, C. J. Pickard, C. Tang, J. Zhong, *Physical Review B* **97**, 014104 (2018). [DOI](https://doi.org/10.1103/PhysRevB.97.014104)

程序作者为何朝宇、师习之，湘潭大学。沿用 RG2 原版权声明，见 LICENSE 与 THIRD_PARTY_NOTICES.md。反馈时附操作系统、RG2 版本、输入文件及 run.json。[项目主页](https://github.com/chaoyuHe-1987/crystal-rg2) · [官网](https://www.crystal-rg2.cn/) · [报告问题](https://github.com/chaoyuHe-1987/crystal-rg2/issues)
