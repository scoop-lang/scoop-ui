# scoop.icons.lucide

选定 Lucide SVG 图标的静态资产库。每个 lowerCamelCase 入口返回不可变 SvgAsset，适合 UI 图标、原生桌面图像或独立矢量绘图。读取资产不创建 native 对象。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 取得图标 | `search`、`x`、`clock` 等具名资产 |
| 独立绘制 | `SvgDocument.parse(asset.source)` |
| 控件内容 | `icon`、ActionContentStyle 中的 icon |
| 资产范围 | `icons.txt` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.icons.lucide" = "0.1.0"
"scoop:scoop.ui.component" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.icons.lucide.search
import scoop.ui.component.*

val view = icon(search) {
    size = 32.0
    absoluteStrokeWidth = true
}
```

## 使用约定

图标库只依赖 graphics.svg，UI 使用者另行声明 scoop.ui.component。组件按来源管理解析文档，颜色、尺寸和描边变化复用资源，来源变化或卸载时释放。

静态具名引用允许最终链接裁剪未使用资产；显式构造全量数组或运行时索引则保留其引用内容。资产取自 lucide-static 1.70，当前选入清单以 icons.txt 为准，包含 clock 时间入口。

图标遵循原 SVG 网格与描边，absoluteStrokeWidth 由 UI 绘制入口明确控制。原始 ISC 与适用 Feather MIT 许可随资产保留。

## 示例与参考

- [图标清单](icons.txt)
- [资产许可](LICENSE)
- [SVG 图形库](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics.svg/README.md)
- [组件外观](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/README.md)
