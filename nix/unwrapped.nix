{
  lib,
  stdenv,
  meson,
  cmark,
  gamemode,
  jdk17,
  kdePackages,
  libnbtplusplus,
  ninja,
  pkg-config,
  qrencode,
  self,
  stripJavaArchivesHook,
  tomlplusplus,
  zlib,
  msaClientID ? null,
  libarchive,
}:

let
  date =
    let
      # YYYYMMDD
      date' = lib.substring 0 8 self.lastModifiedDate;
      year = lib.substring 0 4 date';
      month = lib.substring 4 2 date';
      date = lib.substring 6 2 date';
    in
    if (self ? "lastModifiedDate") then
      lib.concatStringsSep "-" [
        year
        month
        date
      ]
    else
      "unknown";
in

stdenv.mkDerivation {
  pname = "prismlauncher-unwrapped";
  version = "12.0-unstable-${date}";

  src = lib.fileset.toSource {
    root = ../.;
    fileset = lib.fileset.unions [
      ../meson.build
      ../meson_options.txt
      ../COPYING.md

      ../buildconfig
      ../i18n
      ../jars
      ../launcher
      ../libraries
      ../program_info
      ../tests
    ];
  };

  postUnpack = ''
    # libnbtplusplus comes from a flake input, but its Meson build definition
    # lives in our tree. Keep those files and overlay them onto the input.
    mv source/libraries/libnbtplusplus/meson.build source/libnbtplusplus.meson.build
    mv source/libraries/libnbtplusplus/nbt_export.h.in source/libnbtplusplus.nbt_export.h.in
    rm -rf source/libraries/libnbtplusplus
    cp -r ${libnbtplusplus} source/libraries/libnbtplusplus
    cp source/libnbtplusplus.meson.build source/libraries/libnbtplusplus/meson.build
    cp source/libnbtplusplus.nbt_export.h.in source/libraries/libnbtplusplus/nbt_export.h.in
  '';

  # Ensure that instance shortcuts point to our final wrapper, rather than this unwrapped version
  postPatch = ''
    substituteInPlace launcher/minecraft/ShortcutUtils.cpp \
      --replace-fail 'QApplication::applicationFilePath()' 'QProcessEnvironment::systemEnvironment().value("NIX_LAUNCHER_WRAPPER", "${placeholder "out"}/bin/prismlauncher")'
  '';

  nativeBuildInputs = [
    meson
    ninja
    pkg-config
    jdk17
    stripJavaArchivesHook
  ];

  buildInputs = [
    cmark
    kdePackages.qtbase
    kdePackages.qtnetworkauth
    qrencode
    libarchive
    tomlplusplus
    zlib
  ]
  ++ lib.optional stdenv.hostPlatform.isLinux gamemode;

  mesonFlags = [
    # downstream branding
    "-Dbuild_platform=nixpkgs"
  ]
  ++ lib.optionals (msaClientID != null) [
    "-Dmsa_client_id=${toString msaClientID}"
  ];

  doCheck = true;

  dontWrapQtApps = true;

  meta = {
    description = "Free, open source launcher for Minecraft";
    longDescription = ''
      Allows you to have multiple, separate instances of Minecraft (each with
      their own mods, texture packs, saves, etc) and helps you manage them and
      their associated options with a simple interface.
    '';
    homepage = "https://prismlauncher.org/";
    license = lib.licenses.gpl3Only;
    maintainers = with lib.maintainers; [
      Scrumplex
      getchoo
    ];
    mainProgram = "prismlauncher";
    platforms = lib.platforms.linux;
  };
}
