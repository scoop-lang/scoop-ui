# CPU PNG decode inputs

Generated in the [original terminal repository](https://github.com/scoop-lang/scoop-terminal/blob/712f9345cb9491f75777f6af5c62e1258f18cf96/tools/generate_image_fixtures.py) with `python3 tools/generate_image_fixtures.py`.
`--check` verifies the checked-in bytes. `.pixels` files contain expected straight-alpha
RGBA8, including partial alpha and zero-alpha pixels. The suite includes palette conversion,
16-bit grayscale and every Adam7 pass without opening a window.

`truncated-deflate.png`, `short-pixels.png` and `bad-filter.png` have valid headers, chunk CRCs
and IEND. Their pixel streams respectively lack compressed bytes, lack a scanline or contain
an invalid filter. They must fail in the actual codec; header validation alone cannot reject
them. The underlying complete-image fix is Scoop PR #226.

`metadata-text.png` has eight compressed 7 MiB text values plus EXIF. The complete Kitty path
removes these before the codec and displays the original RGBA pixels within a 4 MiB CPU policy.
`icc.png` contains a locally generated ICC v4 RGB matrix profile; `icc-text.png` combines it
with compressed text. The protocol output must match direct decoding of the color-only PNG.

`uhd.png` 是基准使用的 3840×2160 纯绿色 RGBA8 PNG，解码像素为 33,177,600 字节；由同一脚本按行压缩生成，不依赖外部图片。普通测试不执行 4K 基准。
