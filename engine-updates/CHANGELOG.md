# 改动记录

## 2.1.0-rc5

- Build separate English Windows and Linux engines. Localize the built-in help, diagnostics, viewer controls, terminal prompts and distribution notices.
- Accept -h, -help and --help on commands with option help, including both supercell modes.


## 2.1.0-rc4

- Enabled interactive keyboard input in the Windows console attached to the native viewer. Both entry points share the displayed structure.
- Focus and select the command field when opening the F2 dialog. Windows packages include a separate console-only launcher.


## 2.1.0-rc3

- Added 2D and 3D inequivalent supercell enumeration and POSCAR export with `fscell -unique`.
- Added an independent verifier for the two-atom graphene and conventional diamond fixtures.


## 2.1.0-rc2 · 2026-12-01

- 恢复原生 Windows / OpenGL 结构窗口，双击 rg2.exe 启动，默认显示金刚石。
- 保留鼠标旋转、缩放、原子选择拖动及原搜索快捷键；新增菜单和 F2 命令输入。
- 接入新版参数、三阶段流程、报告与输入工具入口；保留 rc1 批处理调用方式。
- 修复 64 位窗口指针截断、源文件路径与常量表达式等移植问题。
- 将主界面与引擎改为单线程协作，在搜索和优化检查点处理窗口消息，避免并发修改结构；渲染不消耗搜索随机数。
- 增加 UI 回调对计算一致性和中断的核心测试，提供 Windows GUI 冒烟测试；实际 Windows 界面验收尚未执行。

## 2.1.0-rc1 · 2026-12-01

以提供的 RG2 v2.0.1#fesub / 250603_addb 为基线，保持原作者、原声明、研究方法及第三方声明。原历史见 `docs/HISTORY_LEGACY.txt`。

### 输入与自定义流程

- CMake 统一 Linux / Windows 构建，提供原生 CLI 和可选共享库。
- 新增 INCLUDE、TYPE、元素符号、BONDS 别名；BONDLEN 按无向元素对同步。
- 新增 WORKFLOW 的 init / search / finalize 三阶段、阶段标签、只读预检、源行号错误和 JSON 报告。
- 新增 accept：最终检查当前类型，再在副本中映射、查重、输出；普通 save 也保留工作类型。
- 新增 clearbonds，支持变换后更换成键规则；提供实际跑通的石墨烯插入原子示例。
- 离线流程设计器支持编辑、排序、自动恢复、20 步撤销和导出；整合参照结构成键工作台。
- 保留可兼容的 INITCMD / SRCHCMD / CUSTOMSEARCHBATPATH；严格模式禁止递归启动和未经最终验收的 output。

### 性能

- 全局成键预计算 27 个晶格平移，缓冲按实际候选增长并复用。
- 保留原成键排序结果，限制排序递归栈深度。
- 一轮查重只准备一次候选结构，避免重复对称化和成键。
- 随包给出可复现参考内核、固定种子指纹和局部性能测试；不把局部加速当成全流程加速。

### 可靠性

- 修复饱和配位的负下标访问、局部成键满数组越界、部分临时结构释放问题。
- 修复读取种子时对错误宽度指针写入、错误信息被吞掉、stdin EOF 空转。
- 修复 POSCAR 倍率 / Cartesian 坐标处理、标题额外换行；要求明确元素行和完整有效数据。
- 使用文件系统 API 替代查找目录的外部 shell 命令；输入读取不再要求写权限。
- 批量文件成功读取后才移动，空目录正常结束；输出失败不作为成功新增。
- 修改晶格后刷新键矢量；同类原子添加只遍历原有原子；替换邻居列表增加长度和类型检查。
- 增加 Windows UTF-8 manifest，保留原有数值精度与随机策略。

### 发布边界

- 这是发布候选版。原 GUI/OpenGL 未迁移；同进程多线程、断点续跑、全新图同构算法不在本版中。
- 计算核心仍为原有单精度与 27 邻胞成键边界；旧特殊命令和多种读写格式没有进行全覆盖验证。
- Windows 文件已交叉编译，发布环境没有运行 Windows；原生 Windows 验证由随附 CI 和实际运行完成。
