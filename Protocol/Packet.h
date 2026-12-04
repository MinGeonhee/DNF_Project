#pragma once
/* 클라 / 서버가 같이 include하는 약속 (정의만 둠. 처리 코드는 각자 프로젝트에) */
#include <cstdint>
#include <cstring>
#include <string>
#include "NetVar.h"

namespace Proto
{
	constexpr uint16_t SERVER_PORT = 7777;

	enum class PKT : uint16_t
	{
		Var_Set = 1,	/* 동기화 변수 1개의 값 (양방향) */
		Leave,			/* 서버 → 클라 : 접속자 1명이 나감 */
		END
	};

	inline const char* To_String(uint16_t usType)
	{
		switch (static_cast<PKT>(usType))
		{
		case PKT::Var_Set:	return "Var_Set";
		case PKT::Leave:	return "Leave";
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
