# SPDX-License-Identifier: GPL-3.0-only
# Meson build definition for the launcher test suite.

test_names = [
  'FileSystem_test',
  'GZip_test',
  'GradleSpecifier_test',
  'MojangVersionFormat_test',
  'Library_test',
  'ResourceFolderModel_test',
  'ResourcePackParse_test',
  'TexturePackParse_test',
  'DataPackParse_test',
  'ShaderPackParse_test',
  'WorldSaveParse_test',
  'ParseUtils_test',
  'Task_test',
  'INIFile_test',
  'JavaVersion_test',
  'Packwiz_test',
  'Index_test',
  'Version_test',
  'ModrinthUrl_test',
  'MetaComponentParse_test',
  'CatPack_test',
  'XmlLogs_test',
  'Commandline_test',
  'FlameDownloadUrl_test',
  'LibraryIndex_test',
  'InstanceTemplate_test',
  'LibraryVersions_test',
  'LocalResourceCopy_test',
  'ModConflict_test',
  'ModParse_test',
  'ForkTranslations_test',
]

test_sources = []
foreach t : test_names
  test_sources += t + '.cpp'
endforeach

# Qt's test macros expand to `main`, so compile every test source with its own
# definition of main and let a small generated driver dispatch to them. This
# mirrors what CMake's create_test_sourcelist() did.
test_moc = qt6.preprocess(
  moc_sources: test_sources,
  dependencies: [launcher_logic_dep],
)

test_libs = []
foreach t : test_names
  test_libs += static_library(t,
    t + '.cpp',
    test_moc,
    include_directories: include_directories('.'),
    dependencies: [launcher_logic_dep],
    cpp_args: ['-Dmain=' + t, '-DQT_FORCE_ASSERTS'],
  )
endforeach

# Build the test driver from the generated list of test functions.
test_declarations = ''
test_list = ''
test_dispatch = ''
foreach t : test_names
  test_declarations += 'int ' + t + '(int argc, char** argv);\n'
  test_list += '        std::printf("  ' + t + '\\n");\n'
  test_dispatch += '    if (std::strcmp(argv[1], "' + t + '") == 0)\n        return ' + t + '(argc - 1, argv + 1);\n'
endforeach

driver_conf = configuration_data()
driver_conf.set('test_declarations', test_declarations)
driver_conf.set('test_list', test_list)
driver_conf.set('test_dispatch', test_dispatch)

launcher_test_driver = configure_file(
  input: 'LauncherTests.cpp.in',
  output: 'LauncherTests.cpp',
  configuration: driver_conf,
)

launcher_tests = executable('LauncherTests',
  launcher_test_driver,
  link_with: test_libs,
  include_directories: include_directories('.'),
  dependencies: [launcher_logic_dep],
  cpp_args: ['-DQT_FORCE_ASSERTS'],
)

# The catalog test reads the fork catalog from next to its own binary.
fs.copyfile(
  '../i18n/fork_ru.po',
  'fork_ru.po',
  build_subdir: 'translations',
)

foreach t : test_names
  test_name = t.replace('_test', '')
  test(test_name, launcher_tests, args: [t])
endforeach
