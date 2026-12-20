project('cloudcopy', 'c',
  version: '0.2.0',
  license: 'MIT',
  default_options: ['c_std=c11', 'warning_level=2'])

gtk_dep = dependency('gtk+-3.0', version: '>=3.22')
json_dep = dependency('json-glib-1.0', version: '>=1.4')

sources = files(
  'main.c',
  'ui_panes.c',
  'ui_dialogs.c',
  'gdrive_wizard.c',
  'rclone.c',
  'parse.c',
  'settings.c',
)

executable('cloudcopy', sources,
  dependencies: [gtk_dep, json_dep],
  win_subsystem: 'windows',
  install: true)

install_data('cloudcopy.desktop',
  rename: 'io.github.swaroopwayadande.cloudcopy.desktop',
  install_dir: join_paths(get_option('datadir'), 'applications'))

install_data('io.github.swaroopwayadande.cloudcopy.metainfo.xml',
  install_dir: join_paths(get_option('datadir'), 'metainfo'))

install_data('io.github.swaroopwayadande.cloudcopy.svg',
  install_dir: join_paths(get_option('datadir'), 'icons', 'hicolor', 'scalable', 'apps'))
