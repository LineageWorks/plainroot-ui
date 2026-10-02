# lattice-ui

`lattice-ui` is the shared UI library for LatticeDesktop applications. It is
implemented in C++ behind a versioned C ABI. Vulkan and Wayland remain in
their own libraries and are not exposed by the UI headers.

The first slice provides:

- built-in light, dark, and high-contrast semantic theme snapshots;
- theme validation and semantic color lookup;
- horizontal and vertical linear layout in logical units;
- emission of themed surface rectangles into `lattice-render` command lists.

This is the beginning of the toolkit, not yet an interactive widget set. The
next work adds retained widgets, text, input and focus, accessibility, and the
Wayland/Vulkan showcase described in [the roadmap](../lattice-docs/lattice-ui-roadmap.md).

## Build

Install `lattice-render` and make its pkg-config file available, then build
with Meson:

```sh
meson setup builddir --prefix=/usr
meson compile -C builddir
meson install -C builddir
```

Consumers can depend on the `lattice-ui` Meson/pkg-config module and include
`<lattice/ui/ui.h>` from C or `<lattice/ui/ui.hpp>` from C++.
