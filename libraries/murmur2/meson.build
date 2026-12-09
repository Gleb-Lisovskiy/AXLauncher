murmur2_lib = static_library('Launcher_murmur2',
  files(
    'src/MurmurHash2.h',
    'src/MurmurHash2.cpp',
  ),
  include_directories: [include_directories('.'), include_directories('src')],
)

murmur2_dep = declare_dependency(
  link_with: murmur2_lib,
  include_directories: [include_directories('.'), include_directories('src')],
)
