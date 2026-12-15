#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include "HazardData.h"
#include "BossTypes.h"
#include "SharedMath.h"

NS_BEGIN(Shared)

struct PATTERN_STARTED_EVENT
{
	std::string strPatternID;
};

struct PATTERN_ENDED_EVENT
{
	std::string strPatternID;
};

struct PLAYER_JOINED_EVENT
{
	uint8_t iSlot{ 0 };
};

struct PLAYER_LEFT_EVENT
{
	uint8_t iSlot{ 0 };
};

// 툴 전용, 서버 호스트는 이 이벤트는 무시 처리
struct LOG_EVENT
{
	std::string strText;
};

struct BOSS_STATE_CHANGED_EVENT
{
	BOSS_STATE ePrev;
	BOSS_STATE eNext;
};

struct BOSS_TELEPORTED_EVENT
{
	VEC2 vPos;
};

struct HAZARD_SPAWNED_EVENT      // 시작 틱 = ROOM_EVENT::iTick. 클라는 받은 순간부터 센다 (D25)
{
	uint32_t        iId{ 0 };
	std::string     strPresetId;     // 시간·대미지·그리기는 클라가 같은 표에서 찾는다
	HAZARD_GEOMETRY tGeometry;       // 판정에 필요한 모양은 다 들어 있다
	uint8_t         iVisibleMask{ 0 };
};

struct HAZARD_CANCELLED_EVENT    // 판정 끄고 사라지는 이펙트만 (D18)
{
	uint32_t        iId{ 0 };
};

#pragma region ROOM EVENT DATA
using ROOM_EVENT_DATA
= std::variant<
	PLAYER_JOINED_EVENT, PLAYER_LEFT_EVENT, LOG_EVENT, PATTERN_STARTED_EVENT,
	PATTERN_ENDED_EVENT, BOSS_STATE_CHANGED_EVENT, BOSS_TELEPORTED_EVENT,
	HAZARD_SPAWNED_EVENT, HAZARD_CANCELLED_EVENT
>;

#pragma endregion

struct ROOM_EVENT
{
	uint32_t iTick{ 0 };
	ROOM_EVENT_DATA data;
};

NS_END