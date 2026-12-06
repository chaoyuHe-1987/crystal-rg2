# RG2 工作台算例

在 RG2 工作台选择算例并点击“载入算例”。命令行也可直接使用各目录的 para.ini。新算例使用系统时间种子；CIF 和 VASP 文件输出到 out。

| 算例 | 来源 |
|---|---|
| 二维石墨相 C₃N₄ | https://www.crystal-rg2.cn/23.html |
| 二维 SiₓPᵧ | https://www.crystal-rg2.cn/22.html |
| 二维石墨烯异构体 | https://www.crystal-rg2.cn/21.html |
| 三维全 sp² BN | https://www.crystal-rg2.cn/20.html |
| 二维层状磷烯 | https://www.crystal-rg2.cn/24.html |
| 三维全 sp³ 碳 | https://www.crystal-rg2.cn/19.html |
| 三维全 sp² 碳 | https://www.crystal-rg2.cn/12.html |
| 二维 MoSi₂N₄ | https://www.crystal-rg2.cn/11.html |

以官网参数行作为数值依据。三维 sp² 碳取 1.46 Å，BN 取 1.45 Å，磷烯取 109°。C₃N₄ 官网页主要演示 N 的二、三配位并集，未固定组分，可启用 ANUMRAT = 3 4。

Si–P 页虽也介绍 Ge–P，原输入仅给 Si/P 参数。Ge–P 作为单独扩展示例，沿用配位规则并使用内核默认 Ge 相关键长，定量搜索前应校准。

MoSi₂N₄ 按官网成键表设置 Si 四配位、Mo 六配位，并把两类 N 映射回 N；使用元素符号 Mo，以免原示例中的编号 73 被输出为 Ta。映射后查重以 1.75 Å 为统一 Si–N 参考值，搜索阶段分别使用 1.75、1.78 Å。

另附指定配位的混合碳算例。sp² 中心只连三个 sp³；sp³ 中心连两个 sp² 和两个 sp³。交叉键长 1.50 Å 为示例参照值。

三维 BN 快速演示选择 212 号空间群、1∶1 组分和三维连通网络。它保留官网键长、键角、容差和最小环设置，缩小晶格和规模范围；广域搜索仍用“三维全 sp² BN”。
