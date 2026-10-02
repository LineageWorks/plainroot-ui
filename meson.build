project(
  'lattice-ui',
  'cpp',
  version: '0.1.0',
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'cpp_std=c++23',
    'default_library=shared',
  ],
)

render_dep = dependency('lattice-render', version: '>= 0.1.0')

ui_library = library(
  'lattice-ui',
  [
    'src/api.cpp',
    'src/layout.cpp',
    'src/surface.cpp',
    'src/theme.cpp',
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
  subdir: 'lattice/ui',
)

pkg = import('pkgconfig')
pkg.generate(
  ui_library,
  name: 'lattice-ui',
  description: 'Shared themed layout and UI scene primitives for LatticeDesktop',
  version: meson.project_version(),
  subdirs: '.',
  requires: ['lattice-render'],
)
