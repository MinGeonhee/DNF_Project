#pragma once
#include <cstdint>
#include "SharedMath.h"

NS_BEGIN(Shared)

// 플레이어 늘어난다면 바꿔야함
constexpr uint8_t MAX_PLAYERS = 2;
constexpr uint8_t INVALID_SLOT = 0xFF;

// 호스트가 매 틱 넣어 주는 값
struct PLAYER_INPUT
{
	VEC2 vFloorPos{};
	float fHeight{ 0.f };
};

NS_END