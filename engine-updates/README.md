# RG2 2.1.0-rc5

**基于群论、图论与随机策略的晶体结构搜索程序。** 本工程以 RG2 v2.0.1#fesub（250603_addb 源码包）为基线，保留原有研究方法、作者和授权声明，整理为可独立构建的 Linux / Windows 工程。

作者：ChaoYu He（何朝宇）、XiZhi Shi（师习之），湘潭大学。联系方式及原声明见 [LICENSE](LICENSE)。内置 spglib 的声明见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。

本版新增二维与三维非等价超胞枚举。在 RG² 中载入母结构，用 `fscell -unique` 按输入母结构的点群去重，每类可输出一份 VASP 文件。中英文手册提供可运行的石墨烯和金刚石示例。[中文使用手册](docs/manual.zh-CN.md) · [English manual](docs/manual.en.md)

```sh
./rg2 -c "load examples/structures/graphene.vasp; fscell -unique -2d 3 -cmin 2 -cmax 30 -o cells"
python tests/verify_supercells.py graphene cells examples/structures/graphene.vasp
```


For an English build from the full source ZIP, open a terminal at the extracted source root and run `git apply cmake/english/windows-en.patch cmake/english/engine-en.patch` before configuring CMake.

## 直接运行

**Windows：完整解压运行包，双击根目录的 `rg2.exe`，打开原生结构窗口和日志控制台。** 默认显示金刚石示例，按 J 开始/停止搜索，H 查看鼠标及快捷键，F2 输入命令。窗口的“文件”“搜索”“视图”“流程与工具”菜单可直接操作。详见 [Windows 图形窗口](docs/WINDOWS_GUI.md)。

原生窗口和计算核心不需要 Python。下列带 `-p` 的命令仍按批处理运行；加 `--gui` 可显式打开窗口。

```bash
./rg2 --version
./rg2 -p examples/replay/para.ini --plan
./rg2 -p examples/replay/para.ini --report replay.json
```

Windows CMD 把 `./rg2` 改为 `rg2.exe`；PowerShell 使用 `.\rg2.exe`。首次在空结构库中运行 replay 示例，应执行两轮，输出 1 个新结构，第二轮识别为重复。再次运行会复用已有结构库，不会再次把同一结构当成新结构。

```bash
./rg2 -p examples/diamond/para.ini --limit 1000 --seed 12345 --report run.json
```

每个示例目录另有 `run.bat` / `run.sh`：Windows 可双击启动，Linux 可执行 `bash run.sh`。脚本先预检，再运行并保存本目录的 `run.json`。

`--plan` / `--validate` 只读入和检查配置，不执行初始化、系统命令、结构搜索或输出。`--report` 保存实际输入、随机数状态、搜索计数和自定义步骤耗时。

## 准备输入

- 双击 [tools/workflow-builder.html](tools/workflow-builder.html)：离线设计自定义流程，支持步骤增删、排序、自动恢复、20 步撤销、导入参数和导出输入 ZIP。
- 运行 `tools/bond-studio/run.bat` 或 `bash tools/bond-studio/run.sh`：导入参照结构，旋转、扩胞观察、调整成键范围，按元素、配位或非等价位点分类，求完整成键组合的并集。此可选工具需要 Python 3.11+；首次安装依赖需要网络，之后可离线使用。
- 在成键工作台顶部点击“流程设计器”，将导出的 `para.ini` 导入，继续设计运行步骤。

## 自定义流程

在 `para.ini` 中写入 `WORKFLOW = search.rgflow`：

```ini
[init]
# 只执行一次

[search]
@stage 生成与关联
randnet
checkcell
link
checknet
@stage 几何优化
relax
@stage 验收
accept

[finalize]
# 正常结束后执行一次
```

`accept` 重新检查当前结构，在副本中执行元素映射、查重和输出。筛选未通过只淘汰当前候选；命令、文件或输出错误停止运行并返回非零退出码。`accept` 必须是每轮搜索的最后一步。

## 示例

| 目录 | 内容 |
|---|---|
| `examples/replay` | 安装检查：同一金刚石读取两次，检查输出与查重 |
| `examples/diamond` | 三维碳随机搜索，使用内置流程 |
| `examples/graphene` | 二维层群搜索，使用自定义流程 |
| `examples/mixed` | sp² / sp³ 两类碳分别设置几何目标 |
| `examples/graphyne` | 石墨烯 → 插入原子 → 更换规则 → 优化 → 输出的完整变换示例 |
| `examples/batch` | 批量读入已有结构；已读文件移动到 `processed` |

示例是可修改的起点。特别是 mixed 的交叉类型键长与允许的配位组合属于演示设定，需要用实际参照结构校准。

## 构建与开发

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

需要 CMake 3.20+、支持 GNU C++17 扩展的 GCC / Clang，以及 C 编译器。Windows 使用 MSYS2 UCRT64。构建不下载 spglib；原版本源码已随工程保留。详见 [构建与发布](docs/BUILD.md)。

- [完整使用说明](docs/USER_GUIDE_zh.md)
- [旧工程迁移](docs/MIGRATION.md)
- [架构与算法](docs/ARCHITECTURE.md)
- [性能与验证](docs/PERFORMANCE.md)
- [改动记录](CHANGELOG.md)
- [命令与参数索引](docs/REFERENCE.md)

`.github/workflows/build.yml` 在 GitHub 上构建 Linux / Windows，运行测试并上传发布文件到 Actions artifacts；不会自动创建 Release。Windows 构建默认包含原 WinGL/OpenGL 结构窗口；成键工作台作为参照输入工具保留。计算核心目前为单线程；多个进程应使用独立工作目录及结构库。
