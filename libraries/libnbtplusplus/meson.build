nbt_sources = files(
  'src/endian_str.cpp',
  'src/tag.cpp',
  'src/tag_compound.cpp',
  'src/tag_list.cpp',
  'src/tag_string.cpp',
  'src/value.cpp',
  'src/value_initializer.cpp',
  'src/io/stream_reader.cpp',
  'src/io/stream_writer.cpp',
  'src/text/json_formatter.cpp',
)

configure_file(
  input: 'nbt_export.h.in',
  output: 'nbt_export.h',
  copy: true,
)

nbt_lib = static_library('nbtplusplus',
  nbt_sources,
  include_directories: [include_directories('include'), include_directories('.')],
)

nbt_dep = declare_dependency(
  link_with: nbt_lib,
  include_directories: [include_directories('include'), include_directories('.')],
)
