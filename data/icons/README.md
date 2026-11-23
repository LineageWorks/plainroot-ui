# Bundled Material Symbols subset

`MaterialSymbolsOutlined-plainroot.ttf` is a subset of Google's Material
Symbols Outlined variable font. It contains only the glyphs registered in
`src/widget_icons.cpp`; applications select them through the public semantic
`plainroot_ui_icon_v1` identifiers and never use these private-use codepoints
directly.

The font is licensed under Apache 2.0. The full license is in
`LICENSE-Material-Symbols-Apache-2.0`.

Upstream: `google/material-design-icons`,
`variablefont/MaterialSymbolsOutlined[FILL,GRAD,opsz,wght].ttf`.
The source font downloaded for this subset had SHA-256
`f7837ba8573d9a7a74931618ced8307bc81f96d49af296bf6c8052c772ed5282`.
The checked-in subset has SHA-256
`f6f9934338d1a1e13bbd1c8edbcb560cec796bca9b786779edd0dca60a41b34e`.
It was produced with HarfBuzz `hb-subset`, retaining the font's default
Outlined style and variable axes.
