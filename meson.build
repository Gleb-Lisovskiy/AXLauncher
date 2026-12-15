project('prismlauncher',
  ['c', 'cpp'],
  version: '12.0.0',
  license: 'GPL-3.0-only',
  meson_version: '>=1.12.0',
  default_options: [
    'c_std=c11',
    'cpp_std=c++23',
    'warning_level=1',
    'b_pie=true',
  ])

qt6 = import('qt6')
fs = import('fs')

cpp = meson.get_compiler('cpp')

# ---------------------------------------------------------------------------
# Application identity and version information
# ---------------------------------------------------------------------------

common_name = 'PrismLauncher'
display_name = 'Prism Launcher'
app_id = 'org.prismlauncher.PrismLauncher'
domain = 'prismlauncher.org'
git_url = 'https://github.com/PrismLauncher/PrismLauncher'
apps_url = 'https://prismlauncher.org'

version_major = meson.project_version().split('.')[0].to_int()
version_minor = meson.project_version().split('.')[1].to_int()
version_patch = meson.project_version().split('.')[2].to_int()

app_binary_name = get_option('app_binary_name')
config_file = app_binary_name + '.cfg'
svg_file_name = app_id + '.svg'

is_windows = host_machine.system() == 'windows'
is_macos = host_machine.system() == 'darwin'

# Installation layout. Windows installs everything next to the executable (as
# the NSIS installer expects), while macOS uses a regular application bundle.
if is_windows
  binary_install_dir = '.'
  jar_install_dir = 'jars'
  translation_install_dir = 'translations'
  qtlogging_install_dir = '.'
elif is_macos
  app_bundle_name = common_name + '.app'
  binary_install_dir = app_bundle_name / 'Contents' / 'MacOS'
  jar_install_dir = binary_install_dir / 'jars'
  translation_install_dir = binary_install_dir / 'translations'
  qtlogging_install_dir = app_bundle_name / 'Contents' / 'Resources'
else
  binary_install_dir = get_option('bindir')
  jar_install_dir = get_option('datadir') / common_name
  translation_install_dir = jar_install_dir / 'translations'
  qtlogging_install_dir = jar_install_dir
endif

if is_macos
  launcher_install_rpath = '@loader_path'
elif is_windows
  launcher_install_rpath = ''
else
  launcher_install_rpath = '$ORIGIN/'
endif

copyright_text = '© 2022-2026 Prism Launcher Contributors\\n© 2021-2022 PolyMC Contributors\\n© 2012-2021 MultiMC Contributors'
copyright_mac = '© 2022-2026 Prism Launcher Contributors, © 2021-2022 PolyMC Contributors and © 2012-2021 MultiMC Contributors'
authors = 'MultiMC & Prism Launcher Contributors'

# ---------------------------------------------------------------------------
# Feature switches
# ---------------------------------------------------------------------------

java_feature = get_option('enable_java_downloader')
if java_feature.auto()
  if host_machine.system() in ['linux', 'freebsd', 'openbsd', 'netbsd', 'dragonfly']
    java_downloader_enabled = false
  else
    java_downloader_enabled = true
  endif
else
  java_downloader_enabled = java_feature.enabled()
endif

build_tests = get_option('build_tests')
build_java = get_option('build_java')

# The upstream build enables the standalone updater automatically when a
# build artifact is configured. macOS uses the Sparkle updater instead.
build_updater_option = get_option('build_updater')
if build_updater_option.auto()
  build_updater = not is_macos and get_option('updater_github_repo') != '' and get_option('build_artifact') != ''
else
  build_updater = build_updater_option.enabled()
endif

# ---------------------------------------------------------------------------
# Compiler configuration
# ---------------------------------------------------------------------------

qt_definitions = [
  '-DQT_WARN_DEPRECATED_UP_TO=0x060800',
  '-DQT_DISABLE_DEPRECATED_UP_TO=0x060800',
  '-DQT_NO_CONTEXTLESS_CONNECT',
]

if get_option('buildtype') != 'debug'
  qt_definitions += '-DQT_NO_DEBUG'
endif

common_cpp_args = []
if cpp.get_id() == 'msvc'
  # MSVC does not understand the GCC warning/stack-protector flags below.
  # /GS is enabled by default, and warning_level already selects /W2.
  if get_option('warning_as_error')
    common_cpp_args += '/WX'
  endif
else
  common_cpp_args = [
    '-fstack-protector-strong',
    '--param=ssp-buffer-size=4',
    '-Wall',
    '-Wextra',
    '-Wpedantic',
    '-Wno-unused-parameter',
    '-Wno-missing-field-initializers',
  ]

  if get_option('warning_as_error')
    common_cpp_args += '-Werror'
  endif
endif

add_project_arguments(common_cpp_args, language: 'cpp')
add_project_arguments(common_cpp_args, language: 'c')
add_project_arguments(qt_definitions, language: 'cpp')

if is_windows
  if cpp.get_id() == 'msvc'
    add_project_link_arguments('/STACK:8388608', language: 'cpp')
  else
    add_project_link_arguments('-Wl,--stack,8388608', language: 'cpp')
  endif
endif

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------

qt_dep = dependency('Qt6',
  modules: ['Core', 'Gui', 'Widgets', 'Network', 'NetworkAuth', 'Concurrent', 'Xml', 'OpenGL', 'Test'],
  required: true)

qt_dbus_dep = dependency('Qt6DBus', required: false)

cmark_dep = dependency('cmark', method: 'cmake', required: true)

libarchive_dep = dependency('libarchive', required: true)
qrencode_dep = dependency('libqrencode', required: true)
tomlplusplus_dep = dependency('tomlplusplus', version: '>=3.2.0', required: true)
zlib_dep = dependency('zlib', required: true)
threads_dep = dependency('threads')

gamemode_dep = dependency('gamemode', method: 'pkg-config', required: false)
if get_option('gamemode').enabled() and not gamemode_dep.found()
  error('GameMode support was requested but the gamemode pkg-config module was not found')
endif
gamemode_enabled = gamemode_dep.found() and not get_option('gamemode').disabled()

if is_macos
  add_languages('objcpp', required: true)
  macos_frameworks = dependency('appleframeworks',
    modules: ['AppKit', 'Carbon', 'Foundation', 'ApplicationServices'],
    required: true)
endif

# ---------------------------------------------------------------------------
# Build configuration header/source
# ---------------------------------------------------------------------------

git_commit = ''
git_tag = ''
git_refspec = ''
git = find_program('git', required: false)
if git.found()
  r = run_command(git, '-C', meson.project_source_root(), 'rev-parse', 'HEAD', check: false)
  if r.returncode() == 0
    git_commit = r.stdout().strip()
  endif
  r = run_command(git, '-C', meson.project_source_root(), 'describe', '--exact-match', '--tags', check: false)
  if r.returncode() == 0
    git_tag = r.stdout().strip()
  endif
  r = run_command(git, '-C', meson.project_source_root(), 'symbolic-ref', '-q', 'HEAD', check: false)
  if r.returncode() == 0
    git_refspec = r.stdout().strip()
  endif
endif

build_date = run_command(find_program('date'), '+%Y-%m-%d', check: false).stdout().strip()

buildconfig_conf = configuration_data()
buildconfig_conf.set('Launcher_Name', common_name)
buildconfig_conf.set('Launcher_APP_BINARY_NAME', app_binary_name)
buildconfig_conf.set('Launcher_DisplayName', display_name)
buildconfig_conf.set('Launcher_Copyright', copyright_text)
buildconfig_conf.set('Launcher_Domain', domain)
buildconfig_conf.set('Launcher_ConfigFile', config_file)
buildconfig_conf.set('Launcher_Git', git_url)
buildconfig_conf.set('Launcher_AppID', app_id)
buildconfig_conf.set('Launcher_SVGFileName', svg_file_name)
buildconfig_conf.set('Launcher_ENVName', 'PRISMLAUNCHER')
buildconfig_conf.set('Launcher_UserAgent', common_name + '/' + meson.project_version())
buildconfig_conf.set('Launcher_VERSION_MAJOR', version_major)
buildconfig_conf.set('Launcher_VERSION_MINOR', version_minor)
buildconfig_conf.set('Launcher_VERSION_PATCH', version_patch)
buildconfig_conf.set('Launcher_BUILD_PLATFORM', get_option('build_platform'))
buildconfig_conf.set('Launcher_BUILD_ARTIFACT', get_option('build_artifact'))
buildconfig_conf.set('Launcher_BUILD_TIMESTAMP', build_date)
buildconfig_conf.set('Launcher_UPDATER_GITHUB_REPO', get_option('updater_github_repo'))
buildconfig_conf.set('Launcher_COMPILER_NAME', cpp.get_id())
buildconfig_conf.set('Launcher_COMPILER_VERSION', cpp.version())
buildconfig_conf.set('Launcher_COMPILER_TARGET_SYSTEM', host_machine.system())
buildconfig_conf.set('Launcher_COMPILER_TARGET_SYSTEM_VERSION', host_machine.system())
buildconfig_conf.set('Launcher_COMPILER_TARGET_PROCESSOR', host_machine.cpu_family())
buildconfig_conf.set('MACOSX_SPARKLE_UPDATE_PUBLIC_KEY', '')
buildconfig_conf.set('MACOSX_SPARKLE_UPDATE_FEED_URL', '')
buildconfig_conf.set('Launcher_ENABLE_JAVA_DOWNLOADER_BOOL', java_downloader_enabled ? 1 : 0)
buildconfig_conf.set('Launcher_GIT_COMMIT', git_commit)
buildconfig_conf.set('Launcher_GIT_TAG', git_tag)
buildconfig_conf.set('Launcher_GIT_REFSPEC', git_refspec)
buildconfig_conf.set('Launcher_NEWS_RSS_URL', apps_url + '/feed/feed.xml')
buildconfig_conf.set('Launcher_NEWS_OPEN_URL', apps_url + '/news')
buildconfig_conf.set('Launcher_WIKI_URL', apps_url + '/wiki/')
buildconfig_conf.set('Launcher_HELP_URL', apps_url + '/wiki/help-pages/%1')
buildconfig_conf.set('Launcher_LOGIN_CALLBACK_URL', apps_url + '/successful-login')
buildconfig_conf.set('Launcher_IMGUR_CLIENT_ID', get_option('imgur_client_id'))
buildconfig_conf.set('Launcher_MSA_CLIENT_ID', get_option('msa_client_id'))
buildconfig_conf.set('Launcher_CURSEFORGE_API_KEY', get_option('curseforge_api_key'))
buildconfig_conf.set('Launcher_META_URL', get_option('meta_url'))
buildconfig_conf.set('Launcher_LEGACY_FMLLIBS_BASE_URL', 'https://files.prismlauncher.org/fmllibs/')

if host_machine.system() == 'windows'
  glfw_library_name = 'glfw.dll'
  openal_library_name = 'OpenAL.dll'
  sdl_library_name = 'SDL3.dll'
elif host_machine.system() == 'darwin'
  glfw_library_name = 'libglfw.dylib'
  openal_library_name = 'libopenal.dylib'
  sdl_library_name = 'libSDL3.dylib'
else
  glfw_library_name = 'libglfw.so'
  openal_library_name = 'libopenal.so'
  sdl_library_name = 'libSDL3.so'
endif

buildconfig_conf.set('Launcher_GLFW_LIBRARY_NAME', glfw_library_name)
buildconfig_conf.set('Launcher_OPENAL_LIBRARY_NAME', openal_library_name)
buildconfig_conf.set('Launcher_SDL_LIBRARY_NAME', sdl_library_name)
buildconfig_conf.set('Launcher_BUG_TRACKER_URL', 'https://github.com/PrismLauncher/PrismLauncher/issues')
buildconfig_conf.set('Launcher_TRANSLATIONS_URL', 'https://hosted.weblate.org/projects/prismlauncher/launcher/')
buildconfig_conf.set('Launcher_TRANSLATION_FILES_URL', 'https://i18n.prismlauncher.org/')
buildconfig_conf.set('Launcher_MATRIX_URL', apps_url + '/matrix')
buildconfig_conf.set('Launcher_DISCORD_URL', apps_url + '/discord')
buildconfig_conf.set('Launcher_SUBREDDIT_URL', apps_url + '/reddit')

# Program-info configuration
program_info_conf = configuration_data()
program_info_conf.set('Launcher_CommonName', common_name)
program_info_conf.set('Launcher_DisplayName', display_name)
program_info_conf.set('Launcher_AppID', app_id)
program_info_conf.set('Launcher_APP_BINARY_NAME', app_binary_name)
program_info_conf.set('Launcher_Name', common_name)
program_info_conf.set('Launcher_EnvName', 'PRISMLAUNCHER')
program_info_conf.set('Launcher_ENVName', 'PRISMLAUNCHER')
program_info_conf.set('Launcher_Domain', domain)
program_info_conf.set('Launcher_Git', git_url)
program_info_conf.set('Launcher_BUG_TRACKER_URL', 'https://github.com/PrismLauncher/PrismLauncher/issues')
program_info_conf.set('Launcher_BUILD_TIMESTAMP', build_date)
program_info_conf.set('Launcher_VERSION_MAJOR', version_major)
program_info_conf.set('Launcher_VERSION_MINOR', version_minor)
program_info_conf.set('Launcher_Copyright', copyright_text)
program_info_conf.set('Launcher_Copyright_Mac', copyright_mac)
program_info_conf.set('Launcher_Authors', authors)
program_info_conf.set('Launcher_UserAgent', common_name + '/' + meson.project_version())
program_info_conf.set('Launcher_ConfigFile', config_file)
program_info_conf.set('Launcher_SVGFileName', svg_file_name)
program_info_conf.set('Launcher_Portable_File', 'portable.txt')
program_info_conf.set('Launcher_Branding_ICNS', 'program_info/' + app_binary_name + '.icns')
program_info_conf.set('Launcher_Branding_MAC_ICON', 'program_info/' + common_name + '.icon')
program_info_conf.set('Launcher_Branding_ICO', 'program_info/' + app_binary_name + '.ico')
program_info_conf.set('Launcher_Branding_WindowsRC', 'program_info/' + app_binary_name + '.rc')
program_info_conf.set('Launcher_Branding_LogoQRC', 'program_info/' + app_binary_name + '.qrc')
program_info_conf.set('Launcher_VERSION_NAME', meson.project_version())
program_info_conf.set('Launcher_VERSION_NAME4', meson.project_version() + '.0')
program_info_conf.set('Launcher_VERSION_NAME4_COMMA', meson.project_version().replace('.', ',') + ',0')
program_info_conf.set('Launcher_MSVC_Redist_NSIS_Section', '')

# macOS application bundle metadata
program_info_conf.set('MACOSX_BUNDLE_EXECUTABLE_NAME', app_binary_name)
program_info_conf.set('MACOSX_BUNDLE_BUNDLE_NAME', display_name)
program_info_conf.set('MACOSX_BUNDLE_INFO_STRING', display_name + ': A custom launcher for Minecraft that allows you to easily manage multiple installations of Minecraft at once.')
program_info_conf.set('MACOSX_BUNDLE_GUI_IDENTIFIER', app_id)
program_info_conf.set('MACOSX_BUNDLE_BUNDLE_VERSION', meson.project_version())
program_info_conf.set('MACOSX_BUNDLE_SHORT_VERSION_STRING', meson.project_version())
program_info_conf.set('MACOSX_BUNDLE_LONG_VERSION_STRING', meson.project_version())
program_info_conf.set('MACOSX_BUNDLE_COPYRIGHT', copyright_mac)
program_info_conf.set('MACOSX_SPARKLE_UPDATE_PUBLIC_KEY', '')
program_info_conf.set('MACOSX_SPARKLE_UPDATE_FEED_URL', '')

# ---------------------------------------------------------------------------
# Subdirectories
# ---------------------------------------------------------------------------

if build_java
  add_languages('java', required: true)
endif

subdir('program_info')
subdir('buildconfig')
subdir('libraries')

if build_java
  subdir('jars')
endif

subdir('launcher')

# The executable is declared at the top level so that it lands in the build
# root, matching the layout the launcher expects for its runtime files.
launcher_pch = []
if get_option('use_pch')
  launcher_pch = ['launcher/include/launcher.pch.hpp']
endif

launcher_win_resources = []
if is_windows
  launcher_win_resources = import('windows').compile_resources(
    program_info_rc,
    include_directories: include_directories('program_info'),
  )
endif

launcher_link_args = []
if is_windows and cpp.get_id() == 'msvc'
  # We embed our own manifest through the resource file.
  launcher_link_args += '/MANIFEST:NO'
  # The sources use main(), but Meson requests the Windows subsystem. MSVC's
  # default entry point for that subsystem is WinMain, so select the one that
  # calls main() explicitly (MinGW's CRT handles this itself).
  launcher_link_args += '/ENTRY:mainCRTStartup'
endif

launcher_exe = executable(app_binary_name,
  files('launcher/main.cpp'),
  launcher_win_resources,
  include_directories: include_directories('launcher'),
  dependencies: [launcher_logic_dep],
  cpp_pch: launcher_pch,
  install: true,
  install_dir: binary_install_dir,
  install_rpath: launcher_install_rpath,
  install_tag: 'runtime',
  link_args: launcher_link_args,
  win_subsystem: is_windows ? 'windows' : 'console',
)

# The fork's own translation catalogs. They are read relative to the
# executable, so a copy is laid down next to it.
fork_translations = files('i18n/fork_ru.po')

fs.copyfile(
  fork_translations[0],
  'fork_ru.po',
  build_subdir: 'translations',
)

install_data(fork_translations,
  install_dir: translation_install_dir,
  install_tag: 'runtime',
)

if build_tests
  subdir('tests')
endif

# ---------------------------------------------------------------------------
# Installation data
# ---------------------------------------------------------------------------

install_data('launcher/qtlogging.ini',
  install_dir: qtlogging_install_dir,
  install_tag: 'runtime')

if is_windows
  install_data(files('program_info/qt.conf'),
    install_dir: '.',
    install_tag: 'runtime')
endif

if is_macos
  install_data(program_info_info_plist,
    install_dir: app_bundle_name / 'Contents',
    install_tag: 'runtime')

  install_data(files('program_info/' + app_binary_name + '.icns'),
    rename: common_name + '.icns',
    install_dir: app_bundle_name / 'Contents' / 'Resources',
    install_tag: 'runtime')

  install_data(files('program_info/qt.conf'),
    install_dir: app_bundle_name / 'Contents' / 'Resources',
    install_tag: 'runtime')
endif

if not is_windows and not is_macos
  install_data(program_info_desktop,
    install_dir: get_option('datadir') / 'applications',
    install_tag: 'runtime')

  install_data(program_info_metainfo,
    install_dir: get_option('datadir') / 'metainfo',
    install_tag: 'runtime')

  install_data(program_info_mime,
    install_dir: get_option('datadir') / 'mime' / 'packages',
    install_tag: 'runtime')

  install_data(files('program_info/' + app_id + '.svg'),
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / 'scalable' / 'apps',
    install_tag: 'runtime')

  install_data(files('program_info/' + app_id + '_256.png'),
    rename: app_id + '.png',
    install_dir: get_option('datadir') / 'icons' / 'hicolor' / '256x256' / 'apps',
    install_tag: 'runtime')
endif

# The man page is installed by its custom_target in program_info/meson.build.

# portable.txt switches the launcher to portable mode, using the executable's
# directory as its data folder. It must only be part of portable artifacts,
# never a regular system-wide installation (where that directory is read-only).
if get_option('portable') and not is_macos
  install_data('program_info/portable.txt',
    install_dir: '.',
    install_tag: 'portable')
endif
