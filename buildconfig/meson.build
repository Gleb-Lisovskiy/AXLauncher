buildconfig_cpp = configure_file(
  input: 'BuildConfig.cpp.in',
  output: 'BuildConfig.cpp',
  configuration: buildconfig_conf,
)

buildconfig_lib = static_library('BuildConfig',
  files('BuildConfig.h') + [buildconfig_cpp],
  include_directories: include_directories('.'),
  dependencies: qt_dep,
)

buildconfig_dep = declare_dependency(
  link_with: buildconfig_lib,
  include_directories: include_directories('.'),
)
