project(
  'lattice-ui',
  ['c', 'cpp'],
  version: '0.6.0',
  license: 'LGPL-3.0-or-later',
  license_files: ['LICENSE', 'COPYING'],
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'cpp_std=c++23',
    'default_library=shared',
  ],
)

render_source_dir = get_option('lattice_render_source_dir')
render_build_dir = get_option('lattice_render_build_dir')
if render_source_dir != '' or render_build_dir != ''
  if render_source_dir == '' or render_build_dir == ''
    error('set both lattice_render_source_dir and lattice_render_build_dir')
  endif
  cpp = meson.get_compiler('cpp')
  render_library_dep = cpp.find_library(
    'lattice-render', dirs: [render_build_dir], required: true)
  render_dep = declare_dependency(
    include_directories: include_directories(
      join_paths(render_source_dir, 'include')),
    dependencies: render_library_dep,
    link_args: ['-Wl,-rpath,' + render_build_dir],
  )
else
  render_dep = dependency('lattice-render', version: '>= 0.3.0')
endif

ui_library = library(
  'lattice-ui',
  [
    'src/api.cpp',
    'src/layout.cpp',
    'src/surface.cpp',
    'src/style.cpp',
    'src/style_parser.cpp',
    'src/theme.cpp',
    'src/theme_v2.cpp',
    'src/theme_v3.cpp',
    'src/widget_input.cpp',
    'src/widget_containers.cpp',
    'src/widget_layout.cpp',
    'src/widget_modal.cpp',
    'src/widget_render.cpp',
    'src/widget_text.cpp',
    'src/widget_controls.cpp',
    'src/widget_buttons.cpp',
    'src/widget_measure.cpp',
    'src/widget_extra_controls.cpp',
    'src/widget_dropdown.cpp',
    'src/widget_disclosure.cpp',
    'src/widget_content_blocks.cpp',
    'src/widget_image.cpp',
    'src/widget_link.cpp',
    'src/widget_rich_text.cpp',
    'src/widget_scroll.cpp',
    'src/widget_tree.cpp',
    'src/widget_views.cpp',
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
  'include/lattice/ui/theme.h',
  'include/lattice/ui/style.h',
  'include/lattice/ui/widgets.h',
  'include/lattice/ui/content.h',
  subdir: 'lattice/ui',
)

pkg = import('pkgconfig')
pkg.generate(
  ui_library,
  name: 'lattice-ui',
  description: 'Retained widgets, themed layout, and scene emission for LatticeDesktop',
  version: meson.project_version(),
  subdirs: '.',
  requires: ['lattice-render >= 0.3.0'],
)

test_support = include_directories('tests')
layout_test = executable(
  'lattice-ui-layout-tests',
  'tests/layout_containers_test.cpp',
  link_with: ui_library,
  dependencies: render_dep,
  include_directories: [include_directories('include'), test_support],
)
test('UI layout containers', layout_test)

widgets_test = executable(
  'lattice-ui-widgets-tests',
  'tests/widgets_test.cpp',
  link_with: ui_library,
  dependencies: render_dep,
  include_directories: [include_directories('include'), test_support],
)
test('UI widgets and controls', widgets_test)

dropdown_test = executable(
  'lattice-ui-dropdown-tests',
  'tests/dropdown_test.cpp',
  link_with: ui_library,
  dependencies: render_dep,
  include_directories: [include_directories('include'), test_support],
)
test('UI dropdown menu', dropdown_test)

views_test = executable(
  'lattice-ui-views-tests',
  'tests/views_test.cpp',
  link_with: ui_library,
  dependencies: render_dep,
  include_directories: [include_directories('include'), test_support],
)
test('UI view switcher and tabs', views_test)

input_handling_test = executable(
  'lattice-ui-input-handling-tests',
  'tests/input_handling_test.cpp',
  link_with: ui_library,
  dependencies: render_dep,
  include_directories: [include_directories('include'), test_support],
)
test('UI input handled reporting', input_handling_test)

rich_text_rtl_test = executable(
  'lattice-ui-rich-text-rtl-tests',
  'tests/rich_text_rtl_test.cpp',
  link_with: ui_library,
  dependencies: render_dep,
  include_directories: [include_directories('include'), test_support],
)
test('UI RTL rich text input', rich_text_rtl_test)
