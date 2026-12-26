// Where the game calls through a pointer and nearly always comes to the same function: there first, by a compare and a plain
// call; anything else goes through the look-up as everywhere (tools/lift/lift.cpp). Two addresses each, counted in recorded play.
#pragma once
#include <cstdint>
namespace game { struct Usual { uint32_t at, to; }; constexpr Usual USUAL[] = {{0, 0}}; }
