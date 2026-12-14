#pragma once
#include <cstdint>
#include <string>
#include <variant>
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

#pragma region ROOM EVENT DATA
using ROOM_EVENT_DATA
= std::variant<
	PLAYER_JOINED_EVENT, PLAYER_LEFT_EVENT, LOG_EVENT, PATTERN_STARTED_EVENT,
	PATTERN_ENDED_EVENT, BOSS_STATE_CHANGED_EVENT, BOSS_TELEPORTED_EVENT
>;

#pragma endregion

struct ROOM_EVENT
{
	uint32_t iTick{ 0 };
	ROOM_EVENT_DATA data;
};

NS_END