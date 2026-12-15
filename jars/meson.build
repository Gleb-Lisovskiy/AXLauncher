# The launcher jar is loaded by very old Minecraft versions and therefore has
# to stay compatible with legacy Java runtimes.
#
# JDK 20 and later refuse to emit Java 7 bytecode. Fall back to --release 8 in
# that case; it costs compatibility with the oldest Minecraft versions, so keep
# building with JDK 17 or earlier if those matter.
#
# -source/-target is preferred over --release 7 because the legacy launcher
# calls Java 8 APIs such as java.util.Base64 reflectively, which --release
# would hide from the compiler.
#
# Ask javac what it can do when it is on PATH. When Meson found the compiler
# elsewhere (JAVA_HOME, machine file), fall back to the version Meson detected.
javac = find_program('javac', required: false)

if javac.found()
  java_probe_dir = meson.current_build_dir() / 'java-target-probe'
  java_probe_source = meson.project_source_root() / 'libraries/javacheck/JavaCheck.java'
  java7_probe = run_command(javac, '-source', '7', '-target', '7', '-d', java_probe_dir, java_probe_source, check: false)
  java8_probe = run_command(javac, '--release', '8', '-d', java_probe_dir, java_probe_source, check: false)

  if java7_probe.returncode() == 0
    legacy_java_args = ['-source', '7', '-target', '7', '-Xlint:-options', '-Xdoclint:none']
  elif java8_probe.returncode() == 0
    legacy_java_args = ['--release', '8', '-Xlint:-options', '-Xdoclint:none']
    warning('javac no longer supports Java 7; building the launcher jars for Java 8. Very old Minecraft versions may need a build made with JDK 17 or earlier.')
  else
    error('javac supports neither Java 7 nor Java 8 bytecode; use JDK 17 or earlier to build the launcher jars.')
  endif
else
  java_major = meson.get_compiler('java').version().split('-')[0].split('.')[0].to_int()
  if java_major >= 20
    legacy_java_args = ['--release', '8', '-Xlint:-options', '-Xdoclint:none']
    warning('javac no longer supports Java 7; building the launcher jars for Java 8. Very old Minecraft versions may need a build made with JDK 17 or earlier.')
  else
    legacy_java_args = ['-source', '7', '-target', '7', '-Xlint:-options', '-Xdoclint:none']
  endif
endif

launcher_java_sources = files(
  '../libraries/launcher/org/prismlauncher/EntryPoint.java',
  '../libraries/launcher/org/prismlauncher/SystemProperties.java',
  '../libraries/launcher/org/prismlauncher/launcher/Launcher.java',
  '../libraries/launcher/org/prismlauncher/launcher/impl/AbstractLauncher.java',
  '../libraries/launcher/org/prismlauncher/launcher/impl/StandardLauncher.java',
  '../libraries/launcher/org/prismlauncher/exception/ParameterNotFoundException.java',
  '../libraries/launcher/org/prismlauncher/exception/ParseException.java',
  '../libraries/launcher/org/prismlauncher/utils/Parameters.java',
  '../libraries/launcher/org/prismlauncher/utils/ReflectionUtils.java',
  '../libraries/launcher/org/prismlauncher/utils/logging/Level.java',
  '../libraries/launcher/org/prismlauncher/utils/logging/Log.java',
  '../libraries/launcher/org/prismlauncher/legacy/LegacyProxy.java',
)

legacy_java_sources = files(
  '../libraries/launcher/legacy/org/prismlauncher/legacy/LegacyFrame.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/LegacyLauncher.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/fix/online/Handler.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/fix/online/OnlineFixes.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/fix/online/OnlineModeFix.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/fix/online/SkinFix.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/utils/Base64.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/utils/api/MojangApi.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/utils/api/Texture.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/utils/json/JsonParseException.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/utils/json/JsonParser.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/utils/url/ByteArrayUrlConnection.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/utils/url/UrlUtils.java',
  '../libraries/launcher/legacy/net/minecraft/Launcher.java',
  '../libraries/launcher/legacy/org/prismlauncher/legacy/LegacyProxy.java',
)

javacheck_java_sources = files(
  '../libraries/javacheck/JavaCheck.java',
)

newlaunch_jar = jar('NewLaunch',
  launcher_java_sources,
  main_class: 'org.prismlauncher.EntryPoint',
  java_args: legacy_java_args,
  build_by_default: true,
  install: true,
  install_dir: jar_install_dir,
)

newlaunch_legacy_jar = jar('NewLaunchLegacy',
  legacy_java_sources,
  main_class: 'org.prismlauncher.EntryPoint',
  java_args: legacy_java_args,
  link_with: newlaunch_jar,
  build_by_default: true,
  install: true,
  install_dir: jar_install_dir,
)

javacheck_jar = jar('JavaCheck',
  javacheck_java_sources,
  main_class: 'JavaCheck',
  java_args: legacy_java_args + ['-Xlint:deprecation', '-Xlint:unchecked'],
  build_by_default: true,
  install: true,
  install_dir: jar_install_dir,
)
