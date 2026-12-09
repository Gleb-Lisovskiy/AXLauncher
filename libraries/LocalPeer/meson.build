localpeer_sources = files(
  'src/LocalPeer.cpp',
  'src/LockedFile.cpp',
  'src/LockedFile.h',
  'include/LocalPeer.h',
)

if host_machine.system() == 'windows'
  localpeer_sources += files('src/LockedFile_win.cpp')
else
  localpeer_sources += files('src/LockedFile_unix.cpp')
endif

localpeer_sources += qt6.preprocess(moc_headers: 'include/LocalPeer.h')

localpeer_lib = static_library('LocalPeer',
  localpeer_sources,
  include_directories: include_directories('include'),
  dependencies: [qt_dep],
)

localpeer_dep = declare_dependency(
  link_with: localpeer_lib,
  include_directories: include_directories('include'),
  dependencies: [qt_dep],
)
