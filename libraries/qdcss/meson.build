qdcss_lib = static_library('qdcss',
  files(
    'include/qdcss.h',
    'src/qdcss.cpp',
  ),
  include_directories: include_directories('include'),
  dependencies: [qt_dep],
)

qdcss_dep = declare_dependency(
  link_with: qdcss_lib,
  include_directories: include_directories('include'),
)
