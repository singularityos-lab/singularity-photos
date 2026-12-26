project('singularity-photos', 'c',
  version: '0.1.0',
  meson_version: '>= 0.59.0'
)

i18n = import('i18n')
add_project_arguments('-DGETTEXT_PACKAGE="singularity-photos"', language: 'c')
subdir('po')

foundation_binary = get_option('foundation_binary')

if get_option('legacy_vala')
  add_languages('vala', native: false)

  gnome = import('gnome')

  gtk_dep = dependency('sit-1')
  gee_dep = dependency('gee-0.8')
  json_dep = dependency('json-glib-1.0')
  m_dep = meson.get_compiler('c').find_library('m', required: false)

  libsingularity_dep = dependency('singularity-1.0',
    fallback: ['libsingularity', 'libsingularity_dep']
  )

  if not meson.is_subproject() and libsingularity_dep.type_name() == 'internal'
    libsingularity_vapi_dir = join_paths(meson.project_build_root(), 'subprojects', 'libsingularity')
    add_project_arguments(['--vapidir=' + libsingularity_vapi_dir], language: 'vala')
  endif

  subdir('legacy/ui')

  resources = gnome.compile_resources(
    'singularity-photos-resources',
    'legacy/resources/dev.sinty.photos.gresource.xml',
    source_dir: [meson.current_source_dir(), meson.current_build_dir() / 'legacy'],
    dependencies: main_ui
  )

  sqlite_dep = dependency('sqlite3')
  xml_dep = dependency('libxml-2.0')
  zlib_dep = dependency('zlib')
  gmodule_dep = dependency('gmodule-2.0')

  photos_engine_sources = []
  photos_engine_deps = [gtk_dep, gee_dep, json_dep, m_dep, libsingularity_dep, sqlite_dep, xml_dep, zlib_dep, gmodule_dep]
  photos_engine_vala_args = []
  photos_ui_sources = []
  photos_ui_deps = []
  photos_tests = []

  subdir('legacy/src/engine')
  subdir('legacy/src/meta')
  subdir('legacy/src/raw')
  subdir('legacy/src/algo')
  subdir('legacy/src/edit')
  subdir('legacy/src/catalog')
  subdir('legacy/src/output')
  subdir('legacy/src/retouch')
  subdir('legacy/src/library')

  photos_engine = static_library('photos-engine',
    photos_engine_sources,
    dependencies: photos_engine_deps,
    vala_args: photos_engine_vala_args,
    vala_header: 'photos-engine.h',
    vala_vapi: 'photos-engine.vapi',
  )
  photos_engine_dep = declare_dependency(
    link_with: photos_engine,
    dependencies: photos_engine_deps,
    include_directories: include_directories('.'),
  )

  sources = files(
    'legacy/src/main.vala',
    'legacy/src/window.vala',
    'legacy/src/photo_item.vala',
    'legacy/src/app.vala',
    'legacy/src/agent_intents.vala',
    'legacy/src/online/photo_source.vala',
    'legacy/src/online/google_photos.vala',
    'legacy/src/online/onedrive_photos.vala',
    'legacy/src/online/nextcloud_photos.vala',
    'legacy/src/online/online_photos.vala',
  )

  executable('singularity-photos',
    sources + photos_ui_sources + [resources],
    dependencies: [photos_engine_dep] + photos_ui_deps,
    install: true
  )

  foreach t : photos_tests
    test_exe = executable(t[0] + '-test', t[1], dependencies: [photos_engine_dep])
    test(t[0], test_exe,
      args: [meson.current_source_dir() / 'engine' / 'tests' / 'fixtures'],
      env: ['TMPDIR=' + meson.current_build_dir(), 'GSETTINGS_BACKEND=memory', 'LC_ALL=C.UTF-8',
        'HOME=' + meson.current_build_dir() / 'test-home', 'XDG_DATA_HOME=' + meson.current_build_dir() / 'test-home' / 'data',
        'XDG_CACHE_HOME=' + meson.current_build_dir() / 'test-home' / 'cache', 'XDG_CONFIG_HOME=' + meson.current_build_dir() / 'test-home' / 'config'],
      timeout: 300,
    )
  endforeach

  shared_module('singularity-photos-widget',
    files('legacy/widget/favorites_widget.vala'),
    dependencies: [gtk_dep, libsingularity_dep],
    install: true,
    install_dir: get_option('libdir') / 'singularity' / 'widgets'
  )
  shared_module('photos-wallpapers',
    files('legacy/plugin/photos_wallpapers.vala'),
    dependencies: [gtk_dep, gee_dep, libsingularity_dep, dependency('libpeas-2')],
    install: true,
    install_dir: get_option('libdir') / 'singularity' / 'plugins' / 'photos-wallpapers'
  )
elif foundation_binary == ''
  foundationc = find_program('foundationc')
  run_command('foundation', 'package', 'prepare', meson.current_source_dir() / 'singularity-photos', check: true)
  custom_target('singularity-photos',
    output: 'singularity-photos',
    command: [foundationc, 'build', meson.current_source_dir() / 'singularity-photos',
              '--backend', 'llvm', '-o', '@OUTPUT@'],
    build_always_stale: true,
    build_by_default: true,
    install: true,
    install_dir: get_option('bindir')
  )
else
  install_data(foundation_binary,
    rename: 'singularity-photos',
    install_mode: 'rwxr-xr-x',
    install_dir: get_option('bindir')
  )
endif

if not get_option('legacy_vala')
  foundation_module = get_option('foundation_widget')
  if foundation_module == ''
    run_command('foundation', 'package', 'prepare', meson.current_source_dir() / 'widget', check: true)
    widget_bundle = custom_target('widget-bundle',
      output: 'widget-bundle',
      command: [find_program('foundationc'), 'build-library', meson.current_source_dir() / 'widget',
                '--backend', 'llvm', '--kind', 'shared', '-o', '@OUTPUT@'],
      build_always_stale: true
    )
    custom_target('widget-module',
      input: widget_bundle,
      output: 'libsingularity-photos-widget.so',
      command: ['cp', '@INPUT@' / 'lib' / 'libsingularity_photos_widget.so', '@OUTPUT@'],
      build_by_default: true,
      install: true,
      install_dir: get_option('libdir') / 'singularity' / 'widgets'
    )
  else
    install_data(foundation_module,
      rename: 'libsingularity-photos-widget.so',
      install_mode: 'rwxr-xr-x',
      install_dir: get_option('libdir') / 'singularity' / 'widgets'
    )
  endif

  foundation_module = get_option('foundation_wallpapers')
  if foundation_module == ''
    run_command('foundation', 'package', 'prepare', meson.current_source_dir() / 'wallpapers', check: true)
    wallpapers_bundle = custom_target('wallpapers-bundle',
      output: 'wallpapers-bundle',
      command: [find_program('foundationc'), 'build-library', meson.current_source_dir() / 'wallpapers',
                '--backend', 'llvm', '--kind', 'shared', '-o', '@OUTPUT@'],
      build_always_stale: true
    )
    custom_target('wallpapers-module',
      input: wallpapers_bundle,
      output: 'libphotos-wallpapers.so',
      command: ['cp', '@INPUT@' / 'lib' / 'libphotos-wallpapers.so', '@OUTPUT@'],
      build_by_default: true,
      install: true,
      install_dir: get_option('libdir') / 'singularity' / 'plugins' / 'photos-wallpapers'
    )
  else
    install_data(foundation_module,
      rename: 'libphotos-wallpapers.so',
      install_mode: 'rwxr-xr-x',
      install_dir: get_option('libdir') / 'singularity' / 'plugins' / 'photos-wallpapers'
    )
  endif

  foundation_module = get_option('foundation_sample_tools')
  if foundation_module == ''
    run_command('foundation', 'package', 'prepare', meson.current_source_dir() / 'sampletools', check: true)
    sample_tools_bundle = custom_target('sampletools-bundle',
      output: 'sampletools-bundle',
      command: [find_program('foundationc'), 'build-library', meson.current_source_dir() / 'sampletools',
                '--backend', 'llvm', '--kind', 'shared', '-o', '@OUTPUT@'],
      build_always_stale: true
    )
    custom_target('sampletools-module',
      input: sample_tools_bundle,
      output: 'libsample-tools.so',
      command: ['cp', '@INPUT@' / 'lib' / 'libsample-tools.so', '@OUTPUT@'],
      build_by_default: true,
      install: true,
      install_dir: get_option('libdir') / 'singularity-photos' / 'plugins' / 'sample-tools'
    )
  else
    install_data(foundation_module,
      rename: 'libsample-tools.so',
      install_mode: 'rwxr-xr-x',
      install_dir: get_option('libdir') / 'singularity-photos' / 'plugins' / 'sample-tools'
    )
  endif

  install_data('sampletools/sample-tools.plugin',
    install_dir: get_option('libdir') / 'singularity-photos' / 'plugins' / 'sample-tools'
  )
  install_subdir('data/icons/symbolic',
    install_dir: get_option('datadir') / 'singularity-photos' / 'icons' / 'hicolor' / 'scalable' / 'actions',
    strip_directory: true
  )
  install_subdir('data/icons/retouch',
    install_dir: get_option('datadir') / 'singularity-photos' / 'icons' / 'hicolor' / 'scalable' / 'actions',
    strip_directory: true
  )
endif

install_data('wallpapers/photos-wallpapers.plugin',
  install_dir: get_option('libdir') / 'singularity' / 'plugins' / 'photos-wallpapers'
)

install_data('widget/dev.sinty.photos.favorites.widget',
  install_dir: get_option('datadir') / 'singularity' / 'widgets'
)

install_data('data/dev.sinty.photos.desktop',
  install_dir: get_option('datadir') / 'applications'
)
install_data('data/dev.sinty.photos.gschema.xml',
  install_dir: get_option('datadir') / 'glib-2.0' / 'schemas'
)
install_data('data/dev.sinty.photos.json',
  install_dir: get_option('datadir') / 'singularity' / 'apps'
)
install_data('data/capabilities/dev.sinty.Collab.Photo1.ini',
  install_dir: get_option('datadir') / 'singularity' / 'capabilities'
)
install_data('data/icons/dev.sinty.photos.svg',
  install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps'
)

iride = find_program('iride', required: get_option('iride'))
if iride.found()
  custom_target('iride-icon',
    input: 'data/icons/iride/iride.json',
    output: 'dev.sinty.photos.iride',
    depend_files: files(
      'data/icons/iride/layers/000.svg',
      'data/icons/iride/layers/001.svg',
      'data/icons/iride/layers/002.svg',
      'data/icons/iride/layers/003.svg',
      'data/icons/iride/layers/004.svg',
      'data/icons/iride/layers/005.svg',
      'data/icons/iride/layers/006.svg',
      'data/icons/iride/layers/007.svg',
      'data/icons/iride/layers/008.svg',
      'data/icons/iride/layers/009.svg',
      'data/icons/iride/layers/010.svg',
      'data/icons/iride/layers/011.svg',
      'data/icons/iride/layers/012.svg',
      'data/icons/iride/layers/013.svg',
      'data/icons/iride/layers/014.svg',
      'data/icons/iride/layers/015.svg',
      'data/icons/iride/layers/016.svg',
    ),
    command: [iride, 'build', meson.current_source_dir() / 'data' / 'icons' / 'iride', '@OUTPUT@'],
    install: true,
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps'
  )
endif

photos_service_conf = configuration_data()
photos_service_conf.set('bindir', get_option('prefix') / get_option('bindir'))
configure_file(
  input: 'data/dev.sinty.photos.service.in',
  output: 'dev.sinty.photos.service',
  configuration: photos_service_conf,
  install: true,
  install_dir: get_option('datadir') / 'dbus-1' / 'services'
)

install_subdir('guide/C',
  install_dir: get_option('datadir') / 'singularity' / 'help'
)
