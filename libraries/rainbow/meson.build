rainbow_lib = static_library('Launcher_rainbow',
  files('src/rainbow.cpp'),
  include_directories: include_directories('include'),
  dependencies: qt_dep,
)

rainbow_dep = declare_dependency(
  link_with: rainbow_lib,
  include_directories: include_directories('include'),
)
