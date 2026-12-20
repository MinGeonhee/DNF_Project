#pragma once
#include <string>
#include <cstdint>
#include <variant>
#include "RoomTypes.h"
#include "HazardData.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

struct HAZARD_SPAWN_REQUEST
{
	std::string strPresetId;
	VEC2        vPos{};
	VEC2        vTarget{};                   // Line 끝점, Sector 바라볼 곳. 나머지는 안 씀
	uint8_t     iVisibleMask{ VISIBLE_ALL };  // 슬롯별 비트
	uint32_t    iOwnerRunId{ 0 };            // 만든 패턴 실행 번호. 0 = 패턴 무관 (기믹 등)

	// 추적 (D36). 고정 위치는 각 클라가 정한다
	HAZARD_TRACK eTrack{ HAZARD_TRACK::None };
	uint8_t      iTrackSlot{ INVALID_SLOT };   // eTrack == Player일 때만

	// 연출 투사체 출발점 (마름모). 판정 없음
	VEC2         vSourcePos{};
	float        fSourceHeight{ 0.f };
};

struct HAZARD_CANCEL_REQUEST                 // 패턴이 끊기면 그 패턴이 만든 장판 취소 (C4에서 보냄)
{
	uint32_t    iOwnerRunId{ 0 };
};

struct PICKUP_SPAWN_REQUEST
{
	std::string strPresetId;
	VEC2        vPos{};                      // 떨어질 자리 (줍기 판정 위치)
	uint8_t     iSourceSlot{ INVALID_SLOT }; // 연출: 이 플레이어 몸에서 튀어나와 vPos로 떨어진다. 출발점은 각 클라 화면 기준
	uint8_t     iVisibleMask{ VISIBLE_ALL };
	uint32_t    iTag{ 0 };                   // 만든 기믹이 자기 것을 알아보는 표시. 결과 알림에 그대로 돌아온다
};

// 보스(기믹)가 만든 줍기 물체 중 표시가 [iTagMin, iTagMax] 인 것을 치움 (회차가 끝난 기둥 등). PICKUP_EXPIRED 로 알리고 보스 알림은 없음
struct PICKUP_CANCEL_REQUEST
{
	uint32_t    iTagMin{ 0 };
	uint32_t    iTagMax{ 0 };
};

using BOSS_REQUEST = std::variant<HAZARD_SPAWN_REQUEST, HAZARD_CANCEL_REQUEST, PICKUP_SPAWN_REQUEST, PICKUP_CANCEL_REQUEST>;

NS_END