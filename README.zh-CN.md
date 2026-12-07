[English](README.md) · **简体中文**

<img src="docs/assets/rg2-logo.png" alt="RG²" width="94">

# RG² · 按成键规则搜索晶体结构

给每个碳指定三个或四个近邻，会得到哪些不同的周期网络？RG² 从元素、配位、键长、键角和对称性出发，生成满足条件的候选晶体，自动查重，输出 CIF 和 VASP 等结构文件。

![Graphene, diamond and a generated BN candidate](docs/assets/rg2-structures.png)

前两幅为石墨烯、金刚石参照结构，右图是 RG² 在 212 号空间群中实际搜索到的 B₁₂N₁₂ 候选。可以直接下载它的晶胞，查看产生它的输入和报告。 [CIF](docs/gallery/bn-212/candidate.cif) · [VASP](docs/gallery/bn-212/candidate.vasp) · [run.json](docs/gallery/bn-212/reference.json)

## 下载安装

每个下载包都含可执行程序、对应语言手册和案例。Windows 和 Linux 的英文包均提供英文命令帮助与运行提示。完整解压到可写目录即可使用。

| 平台 | 简体中文 | English | 首次运行 |
|---|---|---|---|
| Windows x64 | [中文.zip](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Windows-x64-zh-CN.zip) | [English .zip](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Windows-x64-en.zip) | `First-run.cmd` |
| Linux x86-64 | [中文.tar.gz](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Linux-x86_64-zh-CN.tar.gz) | [English .tar.gz](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-2.1.0-rc5-Linux-x86_64-en.tar.gz) | `./first-run.sh` |

金刚石自检会尝试两次、通过两次、只输出一个新结构。Windows 用户还可以双击 `rg2.exe`，按 **J** 开始或停止搜索，用鼠标旋转结构。Linux 版是静态命令行程序，可离线运行。

Windows 输入命令时，双击 `rg2.exe`，点黑色窗口，在 `rg2>` 后输入 `info` 并回车。图形窗口内也可按 **F2** 操作同一结构。双击 `Command-prompt.cmd` 可只打开命令行。

[完整参数表（含 131 个配置名）](docs/manual.zh-CN.md#完整输入参数表) · [中文使用手册](docs/manual.zh-CN.md) · [English manual](docs/manual.en.md) · [版本说明和校验值](https://github.com/chaoyuHe-1987/crystal-rg2/releases/tag/v2.1.0-rc5)

在选参数前，可先看 [按研究任务选参数](docs/manual.zh-CN.md#按研究任务选择参数)。只想读手册时可单独下载 [中文离线手册](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-Manual-zh-CN.html)。

## 一键生成非等价超胞

双击 Windows 的 `Run-supercells.cmd`，或在 Linux 运行 `./run-supercells.sh`。双原子石墨烯从 2 倍扩到 30 倍，按母结构对称性得到 181 类。打开 `graphene-run-1/` 可查看各类的 VASP 文件和记录矩阵、原子数的 `cells.tsv`。将上限改为 100 可得到 1,627 类，其中 37 类可取六角胞。 [参数与等价判据](docs/manual.zh-CN.md#枚举非等价超胞) · [下载全部 1,627 个石墨烯超胞](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/Graphene-2-100-inequivalent-VASP.zip)

## 试一次真正的 BN 随机搜索

B 的三个近邻均为 N，N 的三个近邻均为 B，目标键长 1.45 Å，目标键角 120°。从解压目录执行与你系统对应的一行。

```powershell
.\Run-example.cmd bn-212
```

```sh
./run-example.sh bn-212
```

打开新的 `runs/bn-212-…/out/` 查看候选，打开同目录上一级的 `run.json` 查看每一步淘汰了多少结构。一次固定种子 12345 的 Linux 对照运行得到 3,000 次尝试、20 次成网、7 个通过筛选、2 个新结构。默认使用自动种子。 [Input & results](docs/gallery/bn-212)

## 官网案例

8 个官网案例页对应 9 套材料输入。运行包另有金刚石自检、金刚石随机搜索、BN 快速演示、混合碳、键上插碳和批量读入，共 15 个可运行案例。

| 体系 | 输入目录 | 官网 |
|---|---|---|
| 石墨相氮化碳 | [carbon-nitride](examples/catalog/carbon-nitride/para.ini) | [案例 23](https://www.crystal-rg2.cn/23.html) |
| 层状 Si–P | [silicon-phosphorus](examples/catalog/silicon-phosphorus/para.ini) | [案例 22](https://www.crystal-rg2.cn/22.html) |
| 层状 Ge–P（类推参数） | [germanium-phosphorus](examples/catalog/germanium-phosphorus/para.ini) | [案例 22](https://www.crystal-rg2.cn/22.html) |
| 石墨烯异构体 | [graphene](examples/catalog/graphene/para.ini) | [案例 21](https://www.crystal-rg2.cn/21.html) |
| 三维全 sp² BN | [boron-nitride](examples/catalog/boron-nitride/para.ini) | [案例 20](https://www.crystal-rg2.cn/20.html) |
| 层状磷烯 | [phosphorene](examples/catalog/phosphorene/para.ini) | [案例 24](https://www.crystal-rg2.cn/24.html) |
| 三维全 sp³ 碳 | [carbon-sp3](examples/catalog/carbon-sp3/para.ini) | [案例 19](https://www.crystal-rg2.cn/19.html) |
| 三维全 sp² 碳 | [carbon-sp2](examples/catalog/carbon-sp2/para.ini) | [案例 12](https://www.crystal-rg2.cn/12.html) |
| MA₂Z₄ 家族的 MoSi₂N₄ | [mosi2n4](examples/catalog/mosi2n4/para.ini) | [案例 11](https://www.crystal-rg2.cn/11.html) |

## 方法、引用和反馈

RG² 将群论、图论与随机搜索结合起来。空间群或层群限定初始采样，带有晶胞平移标记的商图记录周期连接，几何整理和筛选保留符合目标的候选。热力学、动力学稳定性需用后续计算检验。

X. Shi, C. He, C. J. Pickard, C. Tang and J. Zhong, “Stochastic generation of complex crystal structures combining group and graph theory with application to carbon,” *Phys. Rev. B* **97**, 014104 (2018). [DOI](https://doi.org/10.1103/PhysRevB.97.014104)

软件作者为何朝宇、师习之，湘潭大学。反馈问题时请附系统、版本、输入和运行报告。 [LICENSE](LICENSE) · [Issues](https://github.com/chaoyuHe-1987/crystal-rg2/issues) · [RG² website](https://www.crystal-rg2.cn/)

编译者可下载并解压 [RG2-v2.1.0-rc5-source.zip](https://github.com/chaoyuHe-1987/crystal-rg2/releases/download/v2.1.0-rc5/RG2-v2.1.0-rc5-source.zip)，按包内 docs/BUILD.md 操作。本次发行的语言文件与构建脚本位于 [distribution](distribution)。
