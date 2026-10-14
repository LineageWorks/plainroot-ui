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
`77ff1c20896afc6f1abf7d57fc408234dfd021ab050b63e0442e71d6c9f0d6b8`.
The checked-in subset has SHA-256
`29124fee2dd30401e7fb55abdbef17bc5a08b1c85244b380c229165343a69371`.
It was produced with HarfBuzz `hb-subset`, retaining the font's default
Outlined style and variable axes.
