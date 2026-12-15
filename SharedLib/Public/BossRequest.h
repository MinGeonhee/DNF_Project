#pragma once
#include <string>
#include <cstdint>
#include <variant>
#include "RoomTypes.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

struct HAZARD_SPAWN_REQUEST
{
	std::string strPresetId;
	VEC2        vPos{};
	VEC2        vTarget{};                   // Line 끝점, Sector 바라볼 곳. 나머지는 안 씀
	uint8_t     iVisibleMask{ VISIBLE_ALL };  // 슬롯별 비트
	uint32_t    iOwnerRunId{ 0 };            // 만든 패턴 실행 번호. 0 = 패턴 무관 (기믹 등)
};

struct HAZARD_CANCEL_REQUEST                 // 패턴이 끊기면 그 패턴이 만든 장판 취소 (C4에서 보냄)
{
	uint32_t    iOwnerRunId{ 0 };
};

using BOSS_REQUEST = std::variant<HAZARD_SPAWN_REQUEST, HAZARD_CANCEL_REQUEST>;

NS_END