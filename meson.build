project(
	'mangosu',
	['c', 'cpp'],
	version: '0.5.0',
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

daemon_option = get_option('daemon')
gl_hook_option = get_option('gl_hook')

cairo = dependency('cairo', required: daemon_option)
fontconfig = dependency('fontconfig', required: daemon_option)
pangocairo = dependency('pangocairo', required: daemon_option)

wayland_option = get_option('wayland')
x11_option = get_option('x11')

have_wayland = false
wayland_client = dependency('', required: false)
if daemon_option and not wayland_option.disabled()
	wayland_client = dependency('wayland-client', required: wayland_option)
	have_wayland = wayland_client.found()
endif

have_x11 = false
x11_deps = []
if daemon_option and not x11_option.disabled()
	x11 = dependency('x11', required: x11_option)
	xext = dependency('xext', required: x11_option)
	xrandr = dependency('xrandr', required: x11_option)
	xfixes = dependency('xfixes', required: x11_option)
	xrender = dependency('xrender', required: x11_option)
	xcursor = dependency('xcursor', required: false)
	if x11.found() and xext.found() and xrandr.found() and xfixes.found() and xrender.found()
		have_x11 = true
		x11_deps = [x11, xext, xrandr, xfixes, xrender]
		if xcursor.found()
			x11_deps += xcursor
		endif
	endif
endif

if daemon_option and not have_wayland and not have_x11
	error('at least one backend is required when building daemon (wayland or x11)')
endif
if not daemon_option and not gl_hook_option
	error('nothing to build (enable daemon or gl_hook)')
endif

if have_wayland
	subdir('protocols')
endif

sources = files(
	'src/main.cpp',
	'src/app.cpp',
	'src/config.cpp',
	'src/ipc/shm_writer.cpp',
	'src/overlay/mods_panel.cpp',
	'src/overlay/now_playing_panel.cpp',
	'src/overlay/panel.cpp',
	'src/overlay/stats_panel.cpp',
	'src/platform/cairo_buffer.cpp',
	'src/render/assets.cpp',
	'src/render/color.cpp',
	'src/render/fonts.cpp',
	'src/render/mod_icons.cpp',
	'src/render/painter.cpp',
	'src/render/rolling_number.cpp',
	'src/render/theme.cpp',
	'src/shm/display.cpp',
	'src/shm/panel_surface.cpp',
	'src/tosu/client.cpp',
	'src/tosu/payload.cpp',
	'src/tosu/websocket.cpp',
	'src/util/format.cpp',
)

rt_dep = cpp.find_library('rt', required: false)
deps = []
if cairo.found()
	deps += cairo
endif
if fontconfig.found()
	deps += fontconfig
endif
if pangocairo.found()
	deps += pangocairo
endif
if rt_dep.found()
	deps += rt_dep
endif
args = []

if have_wayland
	sources += files(
		'src/wayland/display.cpp',
		'src/wayland/panel_surface.cpp',
		'src/wayland/shm_buffer.cpp',
	)
	deps += [wayland_client, client_protos]
	args += ['-DMANGOSU_HAS_WAYLAND']
endif

if have_x11
	sources += files(
		'src/x11/display.cpp',
		'src/x11/panel_surface.cpp',
	)
	deps += x11_deps
	args += ['-DMANGOSU_HAS_X11']
endif

if daemon_option
	if not cairo.found() or not fontconfig.found() or not pangocairo.found()
		error('daemon build requires cairo, fontconfig, and pangocairo')
	endif
	executable(
		'mangosu',
		sources,
		include_directories: [
			include_directories('src'),
			include_directories('vendor', is_system: true),
		],
		dependencies: deps,
		cpp_args: args,
		install: true,
	)
endif

if gl_hook_option
	if meson.is_cross_build()
		gl_dep = cpp.find_library('GL', dirs: [
			'/usr/lib/i386-linux-gnu',
			'/usr/lib32',
			'/usr/lib',
			'/lib32',
			'/lib/i386-linux-gnu',
			'/lib',
		], required: false)
	else
		gl_dep = dependency('gl', required: false)
		if not gl_dep.found()
			gl_dep = cpp.find_library('GL', required: false)
		endif
	endif
	dl_dep = cpp.find_library('dl', required: false)
	if gl_dep.found() and dl_dep.found()
		shared_module(
			'mangosu_gl',
			files(
				'src/hook/gl_hook.cpp',
				'src/hook/gl_renderer.cpp',
			),
			include_directories: [
				include_directories('src'),
			],
			dependencies: [dl_dep, rt_dep, gl_dep],
			cpp_args: ['-DMANGOSU_HOOK_BUILD'],
			name_prefix: 'lib',
			install: true,
		)
	else
		warning('gl_hook enabled but GL/dl dependencies not found; skipping hook library')
	endif
endif

install_subdir(
	'assets',
	install_dir: join_paths(get_option('datadir'), 'mangosu'),
)

