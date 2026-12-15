#pragma once
#include <cstdint>
#include <cassert>
#include <cmath>
#include <optional>
#include <array>
#include "SharedMath.h"

NS_BEGIN(Shared)

class CTileGrid;

// 플레이어 늘어난다면 바꿔야함
inline constexpr uint8_t MAX_PLAYERS = 2;
inline constexpr uint8_t INVALID_SLOT = 0xFF;
inline constexpr uint8_t VISIBLE_ALL = (1u << MAX_PLAYERS) - 1;
// 호스트가 매 틱 넣어 주는 값
struct PLAYER_INPUT
{
	VEC2 vFloorPos{};
	float fHeight{ 0.f };
};

// 방이 매 틱 넘겨주는 값
struct BOSS_STEP_INPUT
{
	uint32_t                                        iTick{ 0 };
	const std::array<bool, MAX_PLAYERS>*			pJoined{ nullptr };
	const std::array<PLAYER_INPUT, MAX_PLAYERS>*	pPlayers{ nullptr };
	const CTileGrid*								pGrid{ nullptr };
};

struct NEAREST_PLAYER
{
	uint8_t iSlot{ INVALID_SLOT };
	VEC2 vPos{};
	float fDist{ 0.f };
};

inline std::optional<NEAREST_PLAYER> Find_NearestPlayer(const BOSS_STEP_INPUT& input, VEC2 vFrom)
{
	assert(input.pJoined && input.pPlayers);
	std::optional<NEAREST_PLAYER> result;
	float fNearest = std::numeric_limits<float>::max();
	for (uint8_t i = 0; i < MAX_PLAYERS; ++i)
	{
		if (input.pJoined->at(i) == false)
			continue;

		VEC2 vDist = input.pPlayers->at(i).vFloorPos - vFrom;
		float fSqrDist = vDist.Dot(vDist);
		if (fSqrDist < fNearest)
		{
			result = NEAREST_PLAYER{i, input.pPlayers->at(i).vFloorPos, 0.f};
			fNearest = fSqrDist;
		}
	}

	if (result)
		result->fDist = std::sqrt(fNearest);

	return result;
}

NS_END