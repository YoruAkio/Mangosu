#ifndef MANGOSU_TOSU_PAYLOAD_H
#define MANGOSU_TOSU_PAYLOAD_H

#include "tosu/game_state.h"
#include <optional>
#include <string_view>

namespace mangosu::tosu {

std::optional<GameState> parse_payload(std::string_view text);

}

#endif
