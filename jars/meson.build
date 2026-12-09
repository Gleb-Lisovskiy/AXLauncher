# The launcher jar is loaded by very old Minecraft versions and therefore has
# to stay compatible with legacy Java runtimes.
legacy_java_args = ['-source', '7', '-target', '7', '-Xlint:-options', '-Xdoclint:none']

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
