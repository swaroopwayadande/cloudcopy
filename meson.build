project('cloudcopy', 'c',
  version: '0.1.0',
  license: 'MIT',
  default_options: ['c_std=c11', 'warning_level=2'])

gtk_dep = dependency('gtk+-3.0', version: '>=3.22')
json_dep = dependency('json-glib-1.0', version: '>=1.4')

sources = files(
  'main.c',
  'ui_panes.c',
  'ui_dialogs.c',
  'rclone.c',
  'parse.c',
  'settings.c',
)

executable('cloudcopy', sources,
  dependencies: [gtk_dep, json_dep],
  win_subsystem: 'windows',
  install: true)
