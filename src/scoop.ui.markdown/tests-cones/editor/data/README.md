# 固定性能语料

本目录保存 Scoop 提交 [`5611938b4419ee3502145b8f8ca65e8d13d7b530`](https://github.com/scoop-lang/scoop/commit/5611938b4419ee3502145b8f8ca65e8d13d7b530) 中以下文件的原始字节：

| 文件 | 原位置 | UTF-8 字节数 |
| --- | --- | ---: |
| `SCOOP-IMPL-SPEC.md` | `docs/specs/SCOOP-IMPL-SPEC.md` | 641,186 |
| `SCOOP-SPEC.md` | `docs/specs/SCOOP-SPEC.md` | 546,814 |

这些文件用于保留真实大型文档的块分布、嵌套、表格、代码和中英文内容。它们是测试数据；内部链接及表述保持原样，当前语言规范以 [Scoop 主仓库](https://github.com/scoop-lang/scoop/tree/main/docs/specs)为准。许可沿用根目录的 MIT／Apache-2.0。

原生性能程序默认用 includeStr 嵌入这两份真实测试文件，不依赖 app 的工作目录。显式设置 `SCOOP_MARKDOWN_PERF_CORPUS` 时，从指定目录读取同名文件；缺失或读取失败照常报告。语料读取／加载不计入首个可编辑视口。指标与复现见[性能记录](../../../../../../docs/ui/markdown/PERFORMANCE.md)。
