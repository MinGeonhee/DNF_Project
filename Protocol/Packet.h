#pragma once
/* 클라 / 서버가 같이 include하는 약속 (정의만 둠. 처리 코드는 각자 프로젝트에) */
#include <cstdint>
#include <cstring>
#include <string>
#include "NetVar.h"

namespace Proto
{
	constexpr uint16_t SERVER_PORT = 16425;

	enum class PKT : uint16_t
	{
		Var_Set = 1,	/* 동기화 변수 1개의 값 (양방향) */
		Leave,			/* 서버 → 클라 : 접속자 1명이 나감 */
		Room_Events,	/* 서버 → 클라 : 방 이벤트 묶음 (본문 = SharedLib Encode_RoomEvents 결과 그대로) */
		END
	};

	inline const char* To_String(uint16_t usType)
	{
		switch (static_cast<PKT>(usType))
		{
		case PKT::Var_Set:	return "Var_Set";
		case PKT::Leave:	return "Leave";
		case PKT::Room_Events:	return "RoomEvt";
		default:			return "Unknown";
		}
	}

#pragma pack(push, 1)
	/* ponytail: 이름을 문자열 그대로 보냄 (49바이트). 변수가 많아져 대역폭이 문제면 등록 순번 ID로 교체 */
	struct Var_Set
	{
		char	szKey[40]{};	/* 서버가 중계할 때 앞에 "#보낸사람키/" 를 붙임 */
		uint8_t	iType{ 0 };		/* Net::VarValue의 index (bool, int32, uint32, int64, float 순) */
		uint8_t	Raw[8]{};		/* 값의 비트 그대로 */
	};

	struct Leave
	{
		uint64_t iClientKey{ 0 };
	};
#pragma pack(pop)

	/* 방 이벤트 묶음 하나의 최대 본문 (헤더 포함 1024를 넘지 않게) */
	constexpr size_t ROOM_EVENTS_MAX_BODY = 1000;

	/* 서버(방)가 주인인 변수의 주인 키. 클라 키는 1부터라 0은 비어 있다 → "#0/이름" */
	constexpr uint64_t SERVER_OWNER_KEY = 0;

	/* 동기화 변수 이름 (E1). 클라는 자기 이름으로 쓰고(서버가 "#키/"를 붙임), 서버 것은 "#0/" 아래 */
	namespace VarName
	{
		/* 플레이어 : 주인 클라가 쓴다 (D16 위치 소유는 클라) */
		constexpr const char* POS_X			= "pos.x";			/* float 바닥 x */
		constexpr const char* POS_Y			= "pos.y";			/* float 바닥 y (깊이) */
		constexpr const char* POS_Z			= "pos.z";			/* float 높이 (점프) */
		constexpr const char* FLIP			= "flip";			/* bool 왼쪽을 봄 */
		constexpr const char* ANIM			= "anim";			/* uint32 지금 재생 중인 클립 (Pack_Anim). 세 값을 한 변수로 묶어 따로 도착하지 않게 함 */
		constexpr const char* PICKUP_CLAIM	= "pickup.claim";	/* uint32 줍기 신청 ID, 0 = 없음 (D37) */
		constexpr const char* INPUT_TICK	= "input.tick";		/* uint32 클라가 추정한 방 틱 (신청 틱) */
		constexpr const char* BOSS_DMG		= "boss.dmg";		/* uint32 보스에게 준 대미지 누적 */
		constexpr const char* HP			= "hp";				/* float 내 HP (표시·관전용) */

		/* 서버(방) : "#0/" 아래 */
		constexpr const char* ROOM_TICK		= "room.tick";		/* uint32 방 틱 */
		constexpr const char* BOSS_X		= "boss.x";			/* float */
		constexpr const char* BOSS_Y		= "boss.y";			/* float */
		constexpr const char* BOSS_STATE	= "boss.state";		/* uint32 BOSS_STATE, 보스 없음 = 0xFF */
		constexpr const char* BOSS_HP		= "boss.hp";		/* float HP 비율 0~1 */

		/* 슬롯 배정 : "#0/slot.<클라키>" = uint32 슬롯 (0, 1). 관전 = 0xFF */
		inline std::string Slot_Of(uint64_t iClientKey) { return "slot." + std::to_string(iClientKey); }

		/* ANIM 값 = 상태(CHARACTER_STATE) 8비트 | 그 상태의 클립 번호 8비트 | 재생 순번 16비트 */
		/* 순번은 클립을 시작할 때마다 +1 : 같은 클립을 처음부터 다시 틀어도 값이 바뀌어 받는 쪽이 알 수 있음 */
		inline uint32_t Pack_Anim(uint32_t iState, uint32_t iClip, uint32_t iSeq) { return (iState & 0xFFu) << 24 | (iClip & 0xFFu) << 16 | (iSeq & 0xFFFFu); }
		inline uint32_t Anim_State(uint32_t iAnim)	{ return iAnim >> 24; }
		inline uint32_t Anim_Clip(uint32_t iAnim)	{ return (iAnim >> 16) & 0xFFu; }
	}

	/* 남의 변수 이름 : "#주인키/변수이름" */
	inline std::string Owner_Prefix(uint64_t iClientKey) { return "#" + std::to_string(iClientKey) + "/"; }

	inline Var_Set Make_VarSet(const std::string& strKey, const Net::VarValue& Value)
	{
		Var_Set tPacket{};
		strncpy_s(tPacket.szKey, strKey.c_str(), _TRUNCATE);
		tPacket.iType = static_cast<uint8_t>(Value.index());
		std::visit([&](auto v) { std::memcpy(tPacket.Raw, &v, sizeof(v)); }, Value);
		return tPacket;
	}

	/* 실패 = 모르는 타입 번호 (조작되었거나 버전이 다른 패킷) */
	inline bool To_VarValue(const Var_Set& tPacket, Net::VarValue& Out)
	{
		auto Read = [&](auto v) { std::memcpy(&v, tPacket.Raw, sizeof(v)); Out = v; };
		switch (tPacket.iType)
		{
		case 0: Read(bool{});		return true;
		case 1: Read(int32_t{});	return true;
		case 2: Read(uint32_t{});	return true;
		case 3: Read(int64_t{});	return true;
		case 4: Read(float{});		return true;
		default:					return false;
		}
	}
}
