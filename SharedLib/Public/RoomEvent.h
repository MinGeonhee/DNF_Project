#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include "SharedMath.h"

NS_BEGIN(Shared)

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

using ROOM_EVENT_DATA = std::variant<PLAYER_JOINED_EVENT, PLAYER_LEFT_EVENT, LOG_EVENT>;

struct ROOM_EVENT
{
	uint32_t iTick{ 0 };
	ROOM_EVENT_DATA data;
};

NS_END