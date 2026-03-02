orbit_lib_dir = join_paths(get_option('prefix'), get_option('libdir'), 'orbit')

static_lib_sources = files('vulkan.cpp', 'overlay.cpp', 'vulkan_dispatch.cpp')

orbit_static = static_library(
  'orbit',
  static_lib_sources,
  install : false,
  gnu_symbol_visibility : 'hidden',
)

orbit_shared_vk = shared_library(
    'orbit',
    link_with: orbit_static,
    objects: orbit_static.extract_all_objects(),
    install: true,
    install_dir: orbit_lib_dir
)


orbit_shared_opengl = shared_library(
    'orbit_opengl',
    link_with: orbit_static,
    install: true,
    install_dir: orbit_lib_dir
)

config_data = configuration_data()
config_data.set('arch', host_machine.cpu_family())
config_data.set('orbit_lib_dir', orbit_lib_dir)

configure_file(
    input: 'VK_LAYER_HEROIC_orbit.json.in',
    output: 'VK_LAYER_HEROIC_orbit_@0@.json'.format(host_machine.cpu_family()),
    configuration: config_data,
    install_dir: join_paths(get_option('datadir'), 'vulkan', 'implicit_layer.d'),
    install: true,
    install_tag: 'runtime'
)