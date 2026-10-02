# lattice-ui

`lattice-ui` is the shared UI library for LatticeDesktop applications. It is
implemented in C++ behind a versioned C ABI. Vulkan and Wayland remain in
their own libraries and are not exposed by the UI headers.

The current foundation provides:

- built-in light, dark, and high-contrast semantic theme snapshots;
- theme validation and semantic color lookup;
- horizontal and vertical linear layout in logical units;
- emission of themed surfaces and text into `lattice-render` command lists;
- retained box, label, and button widgets with flex layout, theme snapshots,
  pointer hit testing, tab focus, keyboard activation, and basic accessibility
  role/name/state queries.
- context v2 font options that pass OpenType variation axes through to
  `lattice-render` and the rendering backend.

Widget input is expressed as backend-neutral events; applications translate
Wayland events and provide logical coordinates. Text currently follows
`lattice-render`'s single-font, single-script run contract. Applications remain
responsible for paragraph bidi, font fallback, line breaking, and shaping
across runs. The next work can build richer text, layout containers, and a
Wayland/Vulkan showcase on this base, as described in
[the roadmap](../lattice-docs/lattice-ui-roadmap.md).

## Build

Install `lattice-render` and make its pkg-config file available, then build
with Meson:

```sh
meson setup builddir --prefix=/usr
meson compile -C builddir
meson install -C builddir
```

Consumers can depend on the `lattice-ui` Meson/pkg-config module and include
`<lattice/ui/ui.h>` or `<lattice/ui/widgets.h>` from C, or
`<lattice/ui/ui.hpp>` from C++.
