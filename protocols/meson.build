wayland_scanner = find_program('wayland-scanner', native: true)

# xdg-shell is required by the layer-shell protocol code because the generated
# popup entry points reference xdg_popup_interface, even though mangosu never
# creates popups. The layer-shell xml renames its "namespace" argument to
# "name_space" so the generated C header also compiles as C++.
protocols = [
	'wlr-layer-shell-unstable-v1.xml',
	'wlr-foreign-toplevel-management-unstable-v1.xml',
	'xdg-shell.xml',
]

protocol_sources = []
protocol_headers = []

foreach protocol : protocols
	xml = files(protocol)
	base = protocol.split('.xml')[0]
	protocol_headers += custom_target(
		base + '-client-header',
		input: xml,
		output: base + '-client-protocol.h',
		command: [wayland_scanner, 'client-header', '@INPUT@', '@OUTPUT@'],
	)
	protocol_sources += custom_target(
		base + '-private-code',
		input: xml,
		output: base + '-protocol.c',
		command: [wayland_scanner, 'private-code', '@INPUT@', '@OUTPUT@'],
	)
endforeach

client_protos = declare_dependency(
	link_with: static_library(
		'client-protocols',
		protocol_sources,
		dependencies: wayland_client.partial_dependency(compile_args: true),
	),
	sources: protocol_headers,
)
