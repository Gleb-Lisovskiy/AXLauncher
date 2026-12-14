# Generate the platform metadata files from their templates.

program_info_desktop = configure_file(
  input: 'org.prismlauncher.PrismLauncher.desktop.in',
  output: 'org.prismlauncher.PrismLauncher.desktop',
  configuration: program_info_conf,
)

program_info_metainfo = configure_file(
  input: 'org.prismlauncher.PrismLauncher.metainfo.xml.in',
  output: 'org.prismlauncher.PrismLauncher.metainfo.xml',
  configuration: program_info_conf,
)

program_info_mime = configure_file(
  input: 'org.prismlauncher.PrismLauncher.mime.xml',
  output: 'org.prismlauncher.PrismLauncher.xml',
  copy: true,
)

program_info_rc = configure_file(
  input: 'prismlauncher.rc.in',
  output: 'prismlauncher.rc',
  configuration: program_info_conf,
)

program_info_info_plist = configure_file(
  input: 'MacOSXBundleInfo.plist.in',
  output: 'Info.plist',
  configuration: program_info_conf,
)

program_info_qrc = configure_file(
  input: 'prismlauncher.qrc.in',
  output: 'prismlauncher.qrc',
  configuration: program_info_conf,
)

configure_file(
  input: 'prismlauncher.manifest.in',
  output: 'prismlauncher.manifest',
  configuration: program_info_conf,
)

configure_file(
  input: 'prismlauncher.ico',
  output: 'prismlauncher.ico',
  copy: true,
)

configure_file(
  input: 'org.prismlauncher.PrismLauncher.svg',
  output: 'org.prismlauncher.PrismLauncher.svg',
  copy: true,
)

configure_file(
  input: 'win_install.nsi.in',
  output: 'win_install.nsi',
  configuration: program_info_conf,
)

scdoc = find_program('scdoc', required: false)
if scdoc.found()
  man_scd = configure_file(
    input: 'prismlauncher.6.scd.in',
    output: 'prismlauncher.6.scd',
    configuration: program_info_conf,
  )
  program_info_manpage = custom_target('prismlauncher.6',
    input: man_scd,
    output: 'prismlauncher.6',
    command: [find_program('sh'), '-c', 'scdoc < "@INPUT@" > "@OUTPUT@"'],
    build_by_default: true,
    install: true,
    install_dir: get_option('mandir') / 'man6',
    install_tag: 'runtime',
  )
endif
