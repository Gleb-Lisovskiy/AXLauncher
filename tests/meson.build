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

# The catalog test reads the fork catalog from next to its own binary.
fs.copyfile(
  '../i18n/fork_ru.po',
  'fork_ru.po',
  build_subdir: 'translations',
)

# Build one executable per test. This keeps QTEST_GUILESS_MAIN's `main`
# intact (avoids fragile symbol-renaming tricks that break on MSVC).
foreach t : test_names
  test_name = t.replace('_test', '')
  test_moc = qt6.preprocess(
    moc_sources: t + '.cpp',
    dependencies: [launcher_logic_dep],
  )

  test_exe = executable(t,
    t + '.cpp',
    test_moc,
    include_directories: include_directories('.'),
    dependencies: [launcher_logic_dep],
    cpp_args: ['-DQT_FORCE_ASSERTS'],
  )

  # Leave Meson's default workdir (build root): QFINDTESTDATA expects
  # `../tests/testdata` relative to it.
  test(test_name, test_exe)
endforeach
