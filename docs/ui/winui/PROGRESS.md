# WinUI 组件实施记录

范围见 [DESIGN.md](DESIGN.md)，用法见 [API.md](API.md)。工作目录 E:/scoop，分支 codex/winui-components-fluent，日期 2026-12-04。

| 组件 | 实现与验证 |
| --- | --- |
| NumberBox | 编辑草稿、空值、边界、步进、按住重复、拒绝绑定；Gallery 已接入。7 项公开模型测试通过，实际步进 10→11 只通知一次。 |
| TimePicker | 12／24 小时、秒、步进、文字编辑、并排滚动列与确认／取消；Gallery 已接入。5 项公开模型测试及 4 项选择列值测试通过。最终窗口确认小时／分钟／秒的循环邻值、秒 59→00、AM／PM 首尾不循环，取消保留原值。实窗确认初始小时焦点、方向键确认 09:07:11→10:07:11、重新打开后确认 11:07:11、Escape 保留原值及整个窗口关闭收尾。居中请求不再被惰性焦点显露覆盖，退休输入通知不读取已卸载 Props。 |
| CommandBar | 自适应溢出、独立内容、共享 Toggle／Menu Binding、Toolbar 导航；Gallery 已接入。3 项公开模型测试和 5 项内部规划测试通过；窄宽度溢出、勾选状态移回栏内、绑定拒绝和菜单关闭 veto 的实际操作通过。隐藏命令同步禁用并标记语义隐藏，无溢出入口退出导航；最终产物中的窄栏仍保留过滤输入和 More，菜单勾选移回栏内保持同一值。移除两个内容组内部裁剪后，窄栏和隐藏标签的 Copy 实际键盘焦点四边完整，外侧 padding 与按钮输入范围不变。 |
| DocumentTabs | 选择、独立关闭／添加、拖动重排、正文保留及键盘／语义；Gallery 已接入。6 项公开模型测试通过；RTL 标题／关闭尺寸、未保存关闭 veto、关闭背景文档及添加实际操作通过。最终窗口编辑 Document 1、增加局部计数后切换 2 再回 1，草稿和计数保留；独立关闭背景 Document 2 仅移除该文档。真实标题拖放使物理顺序 1／3／4→3／1／4，reordered 0→1，草稿、Local count 1 与 mounted 2 均保持。最终 Fluent Light 窗口确认实体选中面、未选中分隔线、增强悬停层及标题正文前景；选中页体在悬停其他标签时保持原样。 |
| ListView | CollectionState 的 None／Single／Multiple／Extended 选择、范围锚点、当前项调用与 VirtualList 虚拟化；Gallery 已加入 5000 项示例。与 GridView 共用的 10 项公开选择／边界测试通过。最终窗口 Single 模式下聚焦第 4001 项并按 Space，实际四边焦点框与选中短条完整；Down 前进一项，窄宽、RTL 和禁用后保留第 4002 项选择，禁用短条呈弱中性色。完整外框位于项边界内，装饰勾选不重复绘制焦点环。 |
| GridView | 同一集合模型，按卡片 key 直接虚拟化、换列、RTL、离屏焦点与显露；Gallery 已加入 5000 项示例。3 项几何测试通过；最终窗口点击标题选择 Item 2、说明选择 Item 3，Item 2 内嵌按钮只增加自身局部计数，不改变 Item 3 选择。窄宽、RTL 与禁用后保留计数和选择，禁用边框与标记呈弱中性色。5000 项四列实现 16 张卡片、两列实现 8 张；第 4001 项聚焦后实现 10 张且真实四边焦点完整，后续 Down 前进一行。 |
| ColorPicker | sRGB／HSV、透明度、Hex 草稿、色谱与通道编辑；Gallery 已接入。6 项公开模型测试通过；最终窗口的 Light／Dark 中性圆心与固定内径、禁用弱中性色和普通 Slider 蓝心通过。真实色谱拖动、Hue／Opacity 键盘改变与 HSV 显示一致，色谱改变 RGB 并保留透明度。 |

Fluent 已按 WinUI 3 的资源与几何调整：浅／深色 alpha、Segoe 字体及字重、32 高按钮／输入、输入焦点底线、20 大小勾选与单选标记、40×20 开关及 17×14 按压滑块、20 外径 Slider。当前 38 项内部回归覆盖精确背景状态、中性中心与内径、禁用轨道／选择标记、集合填充／偏好及网格几何；Gallery 的配色与风格独立性模型测试通过。亮色中性层提高至 18／12 alpha，文档页体为 #F9F9F9／#282828，未选中按压使用独立原生背景，ColorPicker 使用 #171717／#F2F2F2 中性悬停中心。最终窗口重放 Skeleton 离屏 Search 后真实键盘输入 Toast，搜索和窗口存活，未复现旧退出。Sky UIA set_value 两次返回 Busy，未计为成功；实际键盘路径通过。NumberBox／TimePicker／ColorPicker 的 Checkbox 与 FieldLabel 选项行改为垂直居中，保留原标签点击关联。

参考为 microsoft/microsoft-ui-xaml 的 5f128f13297aa01ffbc1e9f6fc5d6692ce0aa4a7，源文件位于 E:/scoop-dep/downloads/winui3-reference；并使用本机 WinUI Gallery 核对。实现采用 Scoop 原有绘制／交互合同，像素测试覆盖明确的颜色和局部几何，不承诺与系统材质及字体栅格的每个像素相同。

当前工具链为 0.0.0-dev.local.20261203-winui，编译器 revision d9653adb502f63de2e81806ee1ec9981b27081aa，目标 x86_64-pc-windows-msvc-ucrt。27 个基础库、4 个运行时变体和全部 19 个 GUI Cone 已完成更新；使用 E:/scoop-dep 的 LLVM／SDK／OpenSSL／nghttp2／unwind 资源，未重新下载外部依赖。组件生产及 Windows 测试入口、Gallery 测试入口检查通过。37 项公开模型与 1 项 Windows 组合回归、38 项内部／几何／同步回归通过。安装源码、示例、编程材料与 API 站点同步，保留原 46 个索引库；DocumentTabsColors、colorPickerThumb、GridView 查询通过。原始日志留在 E:/scoop-dep/validation/winui，不提交逐次报告。

顶部 Motion 实际按 System→On→Off→System 切换，On／Off 分别覆盖根 reduceMotion=false／true，System 清除覆盖并显示当前实际状态。Windows 初次查询动画关闭，最终查询已经开启，均未修改系统设置。三种加载动画的实际像素变化、停止、Material Dark 恢复及 System 恢复回归通过；此前过密采样与进度条外采样造成的失败已通过 8 点、4 高轨道内部采样闭合。Gallery 的 6 项模型测试与 1 项动画窗口测试通过；没有更改底层帧时钟。

按完整大项格式化并进行必要源码检查，再执行定向测试及 Gallery 操作；没有每个小改动重复全量 fixture。组件规范、主题规范、库 README、Gallery 示例和编程材料同步。安装源码与 API 文档同步更新，复用现有 LLVM／LLDB 22.1.8、Skia 和 Windows SDK。

已先行修复并按独立分支、PR 合并、更新 main、合回工作分支和更新工具链的流程处理以下实际基础缺口：

| PR | 基础修复 | 验证 |
| --- | --- | --- |
| [#304](https://github.com/scoop-lang/scoop/pull/304) | Lucide clock，沿用 lucide-static 1.70.0 | 32 个图标解析／像素测试，生成模板与 Ruff 检查 |
| [#307](https://github.com/scoop-lang/scoop/pull/307) | 输入表面覆盖、共享 InteractionStyles、Slider 默认覆盖、Toolbar 原生角色 | 3 项样式消费和 3 项 Windows UIA 测试 |
| [#308](https://github.com/scoop-lang/scoop/pull/308) | SwitchAppearance、帽端几何与 Radio 状态内缩 | 6 项主题消费及 6 项组件回归 |
| [#309](https://github.com/scoop-lang/scoop/pull/309) | 实际焦点与焦点提示分开，Slider track／range 独立状态 | 8 项公开消费及 17 项组件回归 |
| [#310](https://github.com/scoop-lang/scoop/pull/310) | 开关滑块两轴 Size 缩放、稳定端点中心 | 10 项公开状态／几何测试，相关共享库及组件构建 |
| [#315](https://github.com/scoop-lang/scoop/pull/315) | 第三层文字色与 ColorPicker 中性状态色描述 | 2 项状态消费通过，后续组合中再次覆盖 |
| [#316](https://github.com/scoop-lang/scoop/pull/316) | DocumentTabs 独立 strip／page／header 状态色 | 4 项颜色状态／复制／根偏好消费通过 |

本地 main 包含 #316 的 19d579b45d2c5339b7ebb84443078957f8981b9a，工作分支已合回该提交。组件改动保留在 codex/winui-components-fluent。

追加修正 CommandBar 悬停反馈：通用 Ghost／Toggle 的 muted 填充接近 Fluent Light 画布，未使用已增强的 accent 层。普通命令、切换命令和 More 现在共享主题 accent 悬停层（Light 黑 18／255、Dark 白 15／255），按压在该层上加深；减少透明度先合成，高对比度保留原配对前景与填充。两项新增外观回归通过真实按钮几何检查悬停差异、按压、禁用、减少透明度和高对比度；连同原五项 CommandBar 回归，本次定向执行 7 项全部通过。格式化及含测试的源码检查通过，安装组件库、源码、示例说明与编程材料已同步。新版实窗确认 Light Add／Copy／More 有清楚的灰色悬停填充，Dark Copy 高亮可辨，两主题 Copy 键盘焦点四边完整；窄栏与隐藏标签保留图标，Mark 移入 More 后保留勾选及切换行为。最终窗口恢复 Fluent Light／LTR／Motion System。
