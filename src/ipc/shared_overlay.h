#ifndef MANGOSU_IPC_SHARED_OVERLAY_H
#define MANGOSU_IPC_SHARED_OVERLAY_H

#include <cstdint>

namespace mangosu::ipc {

inline constexpr char kSharedOverlayName[] = "Local\\mangosu_overlay";
inline constexpr std::uint32_t kSharedOverlayMagic = 0x4D47534F; // MGSO
inline constexpr std::uint32_t kSharedOverlayVersion = 1;
inline constexpr std::uint32_t kMaxPanels = 3;
inline constexpr std::uint32_t kPanelNameSize = 32;
inline constexpr std::uint32_t kPanelSlotMaxWidth = 2048;
inline constexpr std::uint32_t kPanelSlotMaxHeight = 1024;
inline constexpr std::uint32_t kPanelSlotBytes =
	kPanelSlotMaxWidth * kPanelSlotMaxHeight * 4;

struct ShmPanelHeader {
	char name[kPanelNameSize];
	std::int32_t left = 0;
	std::int32_t top = 0;
	std::uint32_t width = 0;
	std::uint32_t height = 0;
	std::uint32_t stride = 0; // bytes
	std::uint32_t visible = 0;
	std::uint32_t data_offset = 0;
	std::uint32_t data_size = 0;
	std::uint32_t max_width = kPanelSlotMaxWidth;
	std::uint32_t max_height = kPanelSlotMaxHeight;
	std::uint32_t reserved = 0;
};

struct ShmOverlayHeader {
	std::uint32_t magic = kSharedOverlayMagic;
	std::uint32_t version = kSharedOverlayVersion;
	volatile std::uint32_t sequence = 0;
	std::uint32_t panel_count = 0;
	std::int32_t game_client_x = 0;
	std::int32_t game_client_y = 0;
	std::uint32_t game_client_width = 0;
	std::uint32_t game_client_height = 0;
	std::uint32_t focused = 0;
	volatile std::uint32_t producer_pid = 0;
	volatile std::uint64_t producer_tick_ms = 0;
	ShmPanelHeader panels[kMaxPanels];
};

inline constexpr std::uint32_t shared_overlay_total_size() {
	return static_cast<std::uint32_t>(sizeof(ShmOverlayHeader) +
									  (kMaxPanels * kPanelSlotBytes));
}

} // namespace mangosu::ipc

#endif
