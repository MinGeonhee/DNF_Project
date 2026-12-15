#pragma once
#include <cstdint>
#include <cassert>
#include <cmath>
#include <limits>
#include <optional>
#include <array>
#include <variant>
#include <vector>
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

	// 줍기 신청 (D37): 클라가 자기 위치로 겹침을 보고 넣는 줍기 물체 ID. 0 = 없음
	//  - 변수라서 바뀔 때까지 같은 값이 계속 온다. 방은 이미 처리된 ID를 무시한다
	uint32_t iPickupClaimId{ 0 };
	// 이 입력을 만든 시각 (방 틱 단위). 호스트가 프레임 패킷 틱(D23)을 방 틱으로 바꿔 넣는다. 툴은 Get_Tick()
	uint32_t iInputTick{ 0 };

	// 보스에게 준 대미지 누적 (E0). 공격한 클라가 판정해서 자기 변수로 올린다 (D14와 같은 원칙)
	//  - 누적값이라 같은 값이 여러 번 와도 방은 늘어난 만큼만 반영한다. 접속할 때 0부터
	uint32_t iBossDamageTotal{ 0 };
};

// 방 → 보스 알림 (D38): 보스(기믹)가 만든 물체에 일어난 일. iTag는 요청에 넣은 값 그대로
struct PICKUP_TAKEN_NOTICE
{
	uint32_t iTag{ 0 };
	uint32_t iPickupId{ 0 };
	uint8_t  iSlot{ INVALID_SLOT };
};

struct PICKUP_EXPIRED_NOTICE
{
	uint32_t iTag{ 0 };
	uint32_t iPickupId{ 0 };
};

using BOSS_NOTICE = std::variant<PICKUP_TAKEN_NOTICE, PICKUP_EXPIRED_NOTICE>;

// 방이 매 틱 넘겨주는 값
struct BOSS_STEP_INPUT
{
	uint32_t                                        iTick{ 0 };
	const std::array<bool, MAX_PLAYERS>*			pJoined{ nullptr };
	const std::array<PLAYER_INPUT, MAX_PLAYERS>*	pPlayers{ nullptr };
	const CTileGrid*								pGrid{ nullptr };
	const std::vector<BOSS_NOTICE>*					pNotices{ nullptr };	// 지난 Step 이후 보스 소유 물체의 결과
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
	float fNearest = (std::numeric_limits<float>::max)();	// 괄호: Windows.h min/max 매크로 방지 (서버가 먼저 include)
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