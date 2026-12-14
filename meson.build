project(
	'mangosu',
	['c', 'cpp'],
	version: '0.3.0',
	meson_version: '>=1.1.0',
	default_options: [
		'c_std=c11',
		'cpp_std=c++20',
		'warning_level=3',
		'werror=true',
	],
)

cpp = meson.get_compiler('cpp')

add_project_arguments(
	'-DMANGOSU_ASSETS_DIR="@0@"'.format(
		meson.project_source_root() / 'assets',
	),
	'-DMANGOSU_FONT_DIR="@0@"'.format(
		meson.project_source_root() / 'assets' / 'fonts',
	),
	'-DMANGOSU_VERSION="@0@"'.format(meson.project_version()),
	cpp.get_supported_arguments([
		'-Wno-missing-field-initializers',
		'-Wno-unused-parameter',
	]),
	language: 'cpp',
)

cairo = dependency('cairo')
fontconfig = dependency('fontconfig')
pangocairo = dependency('pangocairo')
wayland_client = dependency('wayland-client')

subdir('protocols')

executable(
	'mangosu',
	files(
		'src/main.cpp',
		'src/app.cpp',
		'src/config.cpp',
		'src/overlay/mods_panel.cpp',
		'src/overlay/now_playing_panel.cpp',
		'src/overlay/panel.cpp',
		'src/overlay/stats_panel.cpp',
		'src/render/assets.cpp',
		'src/render/color.cpp',
		'src/render/fonts.cpp',
		'src/render/mod_icons.cpp',
		'src/render/painter.cpp',
		'src/render/rolling_number.cpp',
		'src/render/theme.cpp',
		'src/tosu/client.cpp',
		'src/tosu/payload.cpp',
		'src/tosu/websocket.cpp',
		'src/util/format.cpp',
		'src/wayland/display.cpp',
		'src/wayland/shm_buffer.cpp',
	),
	include_directories: [
		include_directories('src'),
		include_directories('vendor', is_system: true),
	],
	dependencies: [
		cairo,
		client_protos,
		fontconfig,
		pangocairo,
		wayland_client,
	],
	install: true,
)

install_subdir(
	'assets',
	install_dir: join_paths(get_option('datadir'), 'mangosu'),
)

