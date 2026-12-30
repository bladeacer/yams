test_c_args = ['-D_DEFAULT_SOURCE', '-D_XOPEN_SOURCE=600', '-DNDEBUG']
test_sources = ['../src/metadata.c', '../src/utils.c', '../src/config.c', '../src/config_file.c']
test_deps = [cmocka_dep, chafa]

test_metadata = executable('test_metadata',
  ['test_metadata.c'] + test_sources,
  dependencies: test_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test_utils = executable('test_utils',
  ['test_utils.c'] + test_sources,
  dependencies: test_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test_config = executable('test_config',
  ['test_config.c'] + test_sources,
  dependencies: test_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test('metadata parsing', test_metadata)
test('utility functions', test_utils)
test('config functions', test_config)

test_stream = executable('test_stream',
  ['test_stream.c', '../src/stream.c'],
  dependencies: [cmocka_dep],
  include_directories: inc,
  c_args: test_c_args,
)

test('stream data-art handling', test_stream)

test_art = executable('test_art',
  ['test_art.c', '../lib/trim.c'],
  dependencies: test_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test('art trimming functions', test_art)

cache_deps = [cmocka_dep, chafa, libavformat, libavcodec, libswscale, libavutil, m_dep]
cache_sources = ['../src/art.c', '../src/art_manager.c', '../src/metadata.c', '../src/utils.c', '../src/config.c', '../src/config_file.c', '../src/subprocess.c', '../lib/trim.c']

test_art_cache = executable('test_art_cache',
  ['test_art_cache.c'] + cache_sources,
  dependencies: cache_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test('art cache functions', test_art_cache)

test_layout = executable('test_layout',
  ['test_layout.c', '../src/layout_compute.c'],
  dependencies: [cmocka_dep],
  include_directories: inc,
  c_args: test_c_args,
)

test('layout computation', test_layout)

test_ncurses = executable('test_ncurses',
  ['test_ncurses.c', '../src/layout_compute.c', '../src/selector_layout.c'],
  dependencies: [cmocka_dep, ncursesw, panelw],
  include_directories: inc,
  c_args: test_c_args,
)

test('ncurses layout responsiveness', test_ncurses)

test_art_manager = executable('test_art_manager',
  ['test_art_manager.c', '../src/art_manager.c', '../src/art.c', '../src/metadata.c', '../src/utils.c', '../src/config.c', '../src/config_file.c', '../src/subprocess.c', '../lib/trim.c'],
  dependencies: cache_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test('art manager retry and debounce', test_art_manager)

test_backend = executable('test_backend',
  ['test_backend.c', '../src/player_backend/player_backend_mpris.c', '../src/subprocess.c', '../src/config.c', '../src/config_file.c', '../src/utils.c'],
  dependencies: test_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test('backend arg construction and has_player parsing', test_backend)

test_download = executable('test_download',
  ['test_download.c', '../src/art.c', '../src/art_manager.c', '../src/metadata.c', '../src/utils.c', '../src/config.c', '../src/config_file.c', '../src/subprocess.c', '../lib/trim.c'],
  dependencies: cache_deps,
  include_directories: inc,
  c_args: test_c_args,
)

test('download_to_cache failure paths', test_download)
