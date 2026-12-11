project(
  'plainroot-ui',
  ['c', 'cpp'],
  version: '0.53.0',
  license: 'LGPL-3.0-or-later',
  license_files: ['LICENSE', 'COPYING'],
  meson_version: '>= 1.3.0',
  default_options: [
    'warning_level=3',
    'cpp_std=c++23',
    'default_library=shared',
  ],
)

render_source_dir = get_option('plainroot_render_source_dir')
render_build_dir = get_option('plainroot_render_build_dir')
if render_source_dir != '' or render_build_dir != ''
  if render_source_dir == '' or render_build_dir == ''
    error('set both plainroot_render_source_dir and plainroot_render_build_dir')
  endif
  cpp = meson.get_compiler('cpp')
  render_library_dep = cpp.find_library(
    'plainroot-render', dirs: [render_build_dir], required: true)
  render_dep = declare_dependency(
    include_directories: include_directories(
      join_paths(render_source_dir, 'include')),
    dependencies: render_library_dep,
    link_args: ['-Wl,-rpath,' + render_build_dir],
  )
else
  render_dep = dependency('plainroot-render', version: '>= 0.16.5')
endif
core_dep = dependency('plainroot-core', version: '>= 0.2.0')
i18n_dep = dependency('plainroot-i18n', version: '>= 0.1.0')
icu_uc_dep = dependency('icu-uc')
icu_dep = dependency('icu-i18n')
jansson_dep = dependency('jansson')
threads_dep = dependency('threads')
python = import('python').find_installation(required: true)
icon_font_source = custom_target(
  'plainroot-ui-icon-font-resource',
  input: 'data/icons/MaterialSymbolsOutlined-plainroot.ttf',
  output: 'plainroot-ui-icon-font.cpp',
  command: [python, files('tools/embed_font.py'), '@INPUT@', '@OUTPUT@'],
)

ui_library = library(
  'plainroot-ui',
  [
    'src/api.cpp',
    'src/layout.cpp',
    'src/motion.cpp',
    'src/surface.cpp',
    'src/style.cpp',
    'src/style_parser.cpp',
    'src/theme.cpp',
    'src/theme_v2.cpp',
    'src/theme_v3.cpp',
    'src/theme_v4.cpp',
    'src/theme_v5.cpp',
    'src/theme_json.cpp',
    'src/widget_input.cpp',
    'src/widget_containers.cpp',
    'src/widget_layout.cpp',
    'src/widget_modal.cpp',
    'src/widget_render.cpp',
    'src/widget_custom_render.cpp',
    'src/widget_custom_input.cpp',
    'src/widget_text.cpp',
    'src/widget_typography.cpp',
    'src/widget_text_edit.cpp',
    'src/widget_text_selection.cpp',
    'src/widget_text_area_input.cpp',
    'src/widget_text_area_layout.cpp',
    'src/widget_text_area_summary_equality.cpp',
    'src/widget_text_area_summary_api.cpp',
    'src/widget_text_area_parallel_layout.cpp',
    'src/widget_text_area_visual_paragraph_cache.cpp',
    'src/widget_text_area_visual_paragraph_worker.cpp',
    'src/widget_text_area_async_analysis_api.cpp',
    'src/widget_context_lifecycle.cpp',
    'src/widget_text_area_line_numbers.cpp',
    'src/widget_ellipsis.cpp',
    'src/widget_controls.cpp',
    'src/text_input.cpp',
    'src/widget_buttons.cpp',
    'src/widget_measure.cpp',
    'src/widget_extra_controls.cpp',
    'src/widget_dropdown.cpp',
    'src/widget_menu.cpp',
    'src/widget_status.cpp',
    'src/calendar_internal.cpp',
    'src/widget_date_time.cpp',
    'src/widget_disclosure.cpp',
    'src/widget_content_blocks.cpp',
    'src/widget_chips.cpp',
    'src/widget_image.cpp',
    'src/widget_icons.cpp',
    'src/widget_link.cpp',
    'src/widget_list.cpp',
    'src/widget_rich_text.cpp',
    'src/widget_scroll.cpp',
    'src/accessibility.cpp',
    'src/widget_tree.cpp',
    'src/widget_tree_view_api.cpp',
    'src/widget_tree_view.cpp',
    'src/widget_tree_view_input.cpp',
    'src/widget_tree_view_layout.cpp',
    'src/widget_views.cpp',
    'src/widget_table.cpp',
    'src/widget_table_render.cpp',
    'src/widget_pagination.cpp',
    'src/widget_carousel.cpp',
    'src/number_format.cpp',
    icon_font_source,
  ],
  dependencies: [render_dep, core_dep, i18n_dep, icu_uc_dep, icu_dep,
                 jansson_dep, threads_dep],
  include_directories: include_directories('include'),
  cpp_args: ['-DPLAINROOT_UI_BUILD', '-fvisibility-inlines-hidden'],
  version: meson.project_version(),
  soversion: '0',
  gnu_symbol_visibility: 'hidden',
  install: true,
)

install_headers(
  'include/plainroot/ui/ui.h',
  'include/plainroot/ui/ui.hpp',
  'include/plainroot/ui/theme.h',
  'include/plainroot/ui/motion.h',
  'include/plainroot/ui/style.h',
  'include/plainroot/ui/widgets.h',
  'include/plainroot/ui/text_input.h',
  'include/plainroot/ui/accessibility.h',
  'include/plainroot/ui/tree.h',
  'include/plainroot/ui/content.h',
  subdir: 'plainroot/ui',
)

subdir('po')

pkg = import('pkgconfig')
pkg.generate(
  ui_library,
  name: 'plainroot-ui',
  description: 'Retained widgets, themed layout, and scene emission for PlainrootDE',
  version: meson.project_version(),
  subdirs: '.',
  requires: ['plainroot-render >= 0.16.5', 'plainroot-core >= 0.2.0'],
  requires_private: ['plainroot-i18n >= 0.1.0', 'icu-i18n', 'icu-uc',
                     'jansson'],
)

test_support = include_directories('tests')
layout_test = executable(
  'plainroot-ui-layout-tests',
  'tests/layout_containers_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI layout containers', layout_test)

widgets_test = executable(
  'plainroot-ui-widgets-tests',
  'tests/widgets_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI widgets and controls', widgets_test)

text_area_color_test = executable(
  'plainroot-ui-text-area-color-test',
  'tests/text_area_color_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI text area paints source ranges and wraps visual lines', text_area_color_test)

text_area_paragraph_summary_test = executable(
  'plainroot-ui-text-area-paragraph-summary-test',
  'tests/text_area_paragraph_summary_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI text area uses cached paragraph summaries',
     text_area_paragraph_summary_test)

text_area_source_bidi_test = executable(
  'plainroot-ui-text-area-source-bidi-test',
  'tests/text_area_source_bidi_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI text area source-resolved bidi windows', text_area_source_bidi_test)

text_area_async_analysis_test = executable(
  'plainroot-ui-text-area-async-analysis-test',
  'tests/text_area_async_analysis_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI text area async paragraph analysis', text_area_async_analysis_test)

text_area_visual_paragraph_worker_test = executable(
  'plainroot-ui-text-area-visual-paragraph-worker-test',
  [
    'tests/text_area_visual_paragraph_worker_test.cpp',
    'src/widget_text_area_visual_paragraph_worker.cpp',
  ],
  dependencies: [render_dep, core_dep, threads_dep],
  include_directories: [include_directories('include', 'src'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI text area visual paragraph worker cancellation',
     text_area_visual_paragraph_worker_test)

text_area_compact_mapping_test = executable(
  'plainroot-ui-text-area-compact-mapping-test',
  'tests/text_area_compact_mapping_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'),
                        include_directories('src'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI text area avoids redundant identity offset maps',
     text_area_compact_mapping_test)

accessible_test = executable(
  'plainroot-ui-accessibility-tests', 'tests/accessibility_test.cpp',
  link_with: ui_library, dependencies: [render_dep, core_dep, i18n_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI accessibility surfaces and text privacy', accessible_test)

dropdown_test = executable(
  'plainroot-ui-dropdown-tests',
  'tests/dropdown_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI dropdown menu', dropdown_test)

overlay_adaptive_test = executable(
  'plainroot-ui-overlay-adaptive-tests',
  'tests/overlay_adaptive_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI adaptive overlays', overlay_adaptive_test)

views_test = executable(
  'plainroot-ui-views-tests',
  'tests/views_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI view switcher and tabs', views_test)

style_media_test = executable(
  'plainroot-ui-style-media-tests',
  'tests/style_media_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI stylesheet media queries', style_media_test)

style_effects_test = executable(
  'plainroot-ui-style-effects-tests',
  'tests/style_effects_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI stylesheet typography and motion effects', style_effects_test)

input_handling_test = executable(
  'plainroot-ui-input-handling-tests',
  'tests/input_handling_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI input handled reporting', input_handling_test)

button_text_alignment_test = executable(
  'plainroot-ui-button-text-alignment-tests',
  'tests/button_text_alignment_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI button text alignment', button_text_alignment_test)

widget_lifetime_test = executable(
  'plainroot-ui-widget-lifetime-tests',
  'tests/widget_lifetime_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI widget lifetime', widget_lifetime_test)

calendar_api_test = executable(
  'plainroot-ui-calendar-api-tests',
  'tests/calendar_api_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI calendar API guarantees', calendar_api_test)

rich_text_rtl_test = executable(
  'plainroot-ui-rich-text-rtl-tests',
  'tests/rich_text_rtl_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI RTL rich text input', rich_text_rtl_test)

motion_theme_test = executable(
  'plainroot-ui-motion-theme-tests',
  'tests/motion_theme_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI motion theme contract', motion_theme_test)

motion_test = executable(
  'plainroot-ui-motion-tests',
  'tests/motion_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI motion evaluation', motion_test)

if get_option('build_text_interaction_benchmark')
  executable(
    'plainroot-ui-text-area-interaction-benchmark',
    'benchmarks/text_area_interaction_benchmark.cpp',
    link_with: ui_library,
    dependencies: [render_dep, core_dep],
    include_directories: include_directories('include'),
    install: false,
  )
endif

if get_option('build_text_analysis_cancel_benchmark')
  executable(
    'plainroot-ui-text-area-visual-paragraph-cancel-benchmark',
    [
      'benchmarks/text_area_visual_paragraph_cancel_benchmark.cpp',
      'src/widget_text_area_visual_paragraph_cache.cpp',
      'src/widget_text_area_visual_paragraph_worker.cpp',
    ],
    dependencies: [render_dep, core_dep, threads_dep],
    include_directories: [include_directories('include', 'src'), test_support],
    cpp_args: ['-DPLAINROOT_UI_TEXT_ANALYSIS_CANCEL_PROFILE'],
    install: false,
  )
endif

presence_transition_test = executable(
  'plainroot-ui-presence-transition-tests',
  'tests/presence_transition_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI presence transitions', presence_transition_test)

transition_timeline_test = executable(
  'plainroot-ui-transition-timeline-tests',
  'tests/transition_timeline_test.cpp',
  link_with: ui_library,
  dependencies: [render_dep, core_dep],
  include_directories: [include_directories('include'), test_support],
  build_by_default: get_option('build_tests'),
)
test('UI deterministic transition timeline', transition_timeline_test)
