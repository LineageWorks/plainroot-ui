project(
  'lattice-ui',
  ['c', 'cpp'],
  version: '0.2.0',
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'cpp_std=c++23',
    'default_library=shared',
  ],
)

render_dep = dependency('lattice-render', version: '>= 0.2.0')

ui_library = library(
  'lattice-ui',
  [
    'src/api.cpp',
    'src/layout.cpp',
    'src/surface.cpp',
    'src/theme.cpp',
    'src/widget_input.cpp',
    'src/widget_layout.cpp',
    'src/widget_modal.cpp',
    'src/widget_render.cpp',
    'src/widget_text.cpp',
    'src/widget_tree.cpp',
  ],
  dependencies: render_dep,
  include_directories: include_directories('include'),
  cpp_args: ['-DLATTICE_UI_BUILD', '-fvisibility-inlines-hidden'],
  version: meson.project_version(),
  soversion: '0',
  gnu_symbol_visibility: 'hidden',
  install: true,
)

install_headers(
  'include/lattice/ui/ui.h',
  'include/lattice/ui/ui.hpp',
  'include/lattice/ui/widgets.h',
  subdir: 'lattice/ui',
)

pkg = import('pkgconfig')
pkg.generate(
  ui_library,
  name: 'lattice-ui',
  description: 'Retained widgets, themed layout, and scene emission for LatticeDesktop',
  version: meson.project_version(),
  subdirs: '.',
  requires: ['lattice-render >= 0.2.0'],
)

if get_option('build_showcase')
  wayland_client_dep = dependency('lattice-wayland', version: '>= 0.1.0')
  vulkan_dep = dependency('vulkan', version: '>= 1.2')
  gfx_vulkan_dep = dependency('lattice-gfx-vulkan', version: '>= 0.2.0')

  executable(
    'lattice-ui-showcase',
    [
      'examples/showcase/main.cpp',
      'examples/showcase/demo_ui.cpp',
      'examples/showcase/vulkan_presenter.cpp',
      'examples/showcase/wayland_window.cpp',
    ],
    dependencies: [wayland_client_dep, vulkan_dep, gfx_vulkan_dep, render_dep],
    link_with: ui_library,
    include_directories: include_directories('include'),
    install: false,
  )
endif
