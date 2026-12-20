/* DNF_Server : 중계 서버 + 방 호스트 + CMD 디버그 화면
   - 동기화 변수 : 받은 값을 저장하고 다른 클라에게 넘겨줌 (기존 그대로)
   - 방 호스트 (E1) : SharedLib CRoom을 30틱으로 돌린다. 보스 판단·장판 생성·구슬 확정은 여기서,
     피격 판정은 맞는 클라가 한다 (D14). 서버는 플레이어 변수를 읽어 PLAYER_INPUT을 채우고,
     방 이벤트를 Room_Events 패킷으로, 보스 위치·상태·HP와 방 틱을 "#0/" 변수로 보낸다
   - 화면 : 접속 기록 / 방 / 패킷 송수신 내역 / 저장된 동기화 변수 목록 (ESC = 종료, R = 방 다시 시작) */
#include <conio.h>
#include <cstdarg>
#include <cstdio>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>
#include <variant>
#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "Net_Header.h"
#include "Packet.h"

#include "CRoom.h"
#include "Conditions.h"
#include "PiuData.h"
#include "RoomFile.h"
#include "RoomEventCodec.h"

namespace
{
	constexpr size_t	MAX_PACKET_LOG = 200;
	constexpr int		SHOW_CONNECT_LOG = 8;
	constexpr int		SHOW_PACKET_LOG = 12;
	constexpr int		SHOW_VARS = 24;

	std::unique_ptr<Net::CServer>	g_pServer;
	Net::CVarStore					g_VarStore;			/* 동기화 변수 저장소. 이름 = "#주인키/변수이름" */
	std::deque<std::string>			g_dequePacketLogs;
	uint64_t						g_iRecvCount{ 0 };
	uint64_t						g_iSendCount{ 0 };

	/* ── 방 호스트 (E1) ─────────────────────────────────────────── */
	std::string Format(const char* szFormat, ...);		/* 아래 정의 */

	constexpr uint8_t		NO_SLOT = 0xFF;
	constexpr int			MAX_STEPS_PER_FRAME = 5;		/* 멈췄다 풀렸을 때 한꺼번에 따라잡는 한도 */
	constexpr size_t		MAX_ROOM_LOG = 6;

	struct ROOM_HOST
	{
		std::optional<Shared::ROOM_BUNDLE>		Bundle;		/* 방 파일 묶음 (맵·보스·장판·패턴). 방이 격자를 빌려 쓰므로 방보다 오래 산다 */
		std::optional<Shared::CHazardTable>		Hazards;
		std::optional<Shared::CPickupTable>		Pickups;
		Shared::CConditionRegistry				Registry;
		std::unique_ptr<Shared::CRoom>			pRoom;
		std::array<Net::ClientKey, Shared::MAX_PLAYERS>		arrSlotKeys{};		/* 0 = 빈 슬롯 */
		std::array<Shared::PLAYER_INPUT, Shared::MAX_PLAYERS> arrInputs{};
		/* 보스 대미지 누적 : 클라가 보낸 원래 값, 방을 다시 만들 때의 기준. 방에는 (원래 − 기준)을 넣는다
		   → R로 방을 다시 만들어도 클라 누적을 0으로 되돌릴 필요가 없다 */
		std::array<uint32_t, Shared::MAX_PLAYERS> arrRawDamage{};
		std::array<uint32_t, Shared::MAX_PLAYERS> arrDamageBase{};
		bool					isBossSpawned{ false };
		ULONGLONG				iLastStepMs{ 0 };
		ULONGLONG				iAccumMs{ 0 };
		uint64_t				iEventPackets{ 0 };
		std::string				strError;
		std::deque<std::string>	dequeRoomLogs;
	};
	ROOM_HOST g_Host;

	/* 서버 소유 변수 : 바뀌었을 때만 저장하고 전원에게 보낸다 */
	void Set_ServerVar(const std::string& strName, const Net::VarValue& Value)
	{
		const std::string strKey = Proto::Owner_Prefix(Proto::SERVER_OWNER_KEY) + strName;
		if (const Net::VarEntry* pEntry = g_VarStore.Find(strKey); pEntry && pEntry->Value == Value)
			return;

		g_VarStore.Register(strKey, Value, true).Value = Value;
		const Proto::Var_Set tPacket = Proto::Make_VarSet(strKey, Value);
		for (Net::ClientKey iKey : g_pServer->Get_ClientKeys())
			g_pServer->Send_Packet(iKey, static_cast<uint16_t>(Proto::PKT::Var_Set), tPacket);
	}

	void Add_RoomLog(const std::string& strText)
	{
		g_Host.dequeRoomLogs.push_back(strText);
		if (g_Host.dequeRoomLogs.size() > MAX_ROOM_LOG)
			g_Host.dequeRoomLogs.pop_front();
	}

	uint8_t Find_Slot(Net::ClientKey iKey)
	{
		for (uint8_t i = 0; i < Shared::MAX_PLAYERS; ++i)
			if (g_Host.arrSlotKeys[i] == iKey)
				return i;
		return NO_SLOT;
	}

	void Spawn_PiuBoss()
	{
		std::string strError;
		std::unique_ptr<Shared::CBoss> pBoss = Shared::CBoss::Create(g_Host.Bundle->tBoss, g_Host.Registry,
			&*g_Host.Hazards, &*g_Host.Pickups, Shared::PIU_TICK_MS, g_Host.Bundle->vBossSpawn, &strError);
		if (pBoss == nullptr)
		{
			g_Host.strError = strError;
			return;
		}
		g_Host.isBossSpawned = g_Host.pRoom->Spawn_Boss(std::move(pBoss));
	}

	/* 방을 (다시) 만든다. 접속 중인 슬롯은 그대로 다시 참가시키고, 누가 있으면 보스도 */
	void Create_Room()
	{
		Shared::ROOM_DESC tDesc{};
		tDesc.iTickMs = Shared::PIU_TICK_MS;
		tDesc.iSeed = static_cast<uint32_t>(GetTickCount64());
		tDesc.pGrid = &g_Host.Bundle->optMap->Grid;
		tDesc.pHazards = &*g_Host.Hazards;
		tDesc.pPickups = &*g_Host.Pickups;

		g_Host.pRoom = Shared::CRoom::Create(tDesc, &g_Host.strError);
		g_Host.isBossSpawned = false;
		if (g_Host.pRoom == nullptr)
			return;

		bool isAnyone = false;
		for (uint8_t i = 0; i < Shared::MAX_PLAYERS; ++i)
		{
			if (g_Host.arrSlotKeys[i] == Net::NONE_CLIENTKEY)
				continue;
			g_Host.pRoom->Join_Player(i);
			g_Host.arrDamageBase[i] = g_Host.arrRawDamage[i];		/* 새 방은 지금까지 준 대미지를 세지 않는다 */
			g_Host.arrInputs[i].iBossDamageTotal = 0;
			g_Host.pRoom->Set_PlayerInput(i, g_Host.arrInputs[i]);
			isAnyone = true;
		}
		if (isAnyone)
			Spawn_PiuBoss();

		g_Host.iLastStepMs = GetTickCount64();
		g_Host.iAccumMs = 0;
		Add_RoomLog("방 시작");
	}

	bool Init_RoomHost()
	{
		std::string strError;
		/* 방 파일 : 실행 위치(DNF_Server/Default) 기준 경로. 맵·보스·장판·패턴 파일을 줄줄이 읽음 (툴 Map·Boss·Animation 탭이 만든 파일) */
		g_Host.Bundle = Shared::Load_RoomBundle(Shared::PIU_ROOM_PATH, &strError);
		if (!g_Host.Bundle) { printf("방 데이터 실패 : %s\n", strError.c_str()); return false; }
		g_Host.Hazards = Shared::CHazardTable::Create(g_Host.Bundle->vecHazards, Shared::PIU_TICK_MS, &strError);
		if (!g_Host.Hazards) { printf("장판 표 실패 : %s\n", strError.c_str()); return false; }
		g_Host.Pickups = Shared::CPickupTable::Create(g_Host.Bundle->tBossFile.vecPickups, Shared::PIU_TICK_MS, &strError);
		if (!g_Host.Pickups) { printf("줍기 표 실패 : %s\n", strError.c_str()); return false; }
		Shared::Register_DefaultConditions(g_Host.Registry);

		Create_Room();
		if (g_Host.pRoom == nullptr) { printf("방 실패 : %s\n", g_Host.strError.c_str()); return false; }
		return true;
	}

	float To_Float(const Net::VarValue& Value)
	{
		return std::visit([](auto v) { return static_cast<float>(v); }, Value);
	}

	uint32_t To_U32(const Net::VarValue& Value)
	{
		return std::visit([](auto v) { return static_cast<uint32_t>(v); }, Value);
	}

	/* 플레이어 변수 → PLAYER_INPUT. 방이 쓰는 값만 (애니메이션 등은 클라끼리 중계만) */
	void Apply_PlayerVar(uint8_t iSlot, const char* szName, const Net::VarValue& Value)
	{
		Shared::PLAYER_INPUT& tInput = g_Host.arrInputs[iSlot];
		const std::string_view strName(szName);

		if (strName == Proto::VarName::POS_X)				tInput.vFloorPos.fX = To_Float(Value);
		else if (strName == Proto::VarName::POS_Y)			tInput.vFloorPos.fY = To_Float(Value);
		else if (strName == Proto::VarName::POS_Z)			tInput.fHeight = To_Float(Value);
		else if (strName == Proto::VarName::PICKUP_CLAIM)	tInput.iPickupClaimId = To_U32(Value);
		else if (strName == Proto::VarName::INPUT_TICK)		tInput.iInputTick = To_U32(Value);
		else if (strName == Proto::VarName::BOSS_DMG)
		{
			g_Host.arrRawDamage[iSlot] = To_U32(Value);
			const uint32_t iBase = g_Host.arrDamageBase[iSlot];
			tInput.iBossDamageTotal = g_Host.arrRawDamage[iSlot] > iBase ? g_Host.arrRawDamage[iSlot] - iBase : 0;
		}
		else return;

		if (g_Host.pRoom)
			g_Host.pRoom->Set_PlayerInput(iSlot, tInput);
	}

	/* 이벤트 → 패킷. 툴 전용 로그는 보내지 않고 서버 화면에만 */
	void Send_RoomEvents(std::vector<Shared::ROOM_EVENT>& vecEvents)
	{
		std::erase_if(vecEvents, [](const Shared::ROOM_EVENT& tEvent)
			{
				if (const Shared::LOG_EVENT* pLog = std::get_if<Shared::LOG_EVENT>(&tEvent.data))
				{
					Add_RoomLog(Format("%6u  %s", tEvent.iTick, pLog->strText.c_str()));
					return true;
				}
				return false;
			});
		if (vecEvents.empty())
			return;

		std::vector<std::vector<uint8_t>> vecChunks;
		Shared::Encode_RoomEvents(vecEvents, Proto::ROOM_EVENTS_MAX_BODY, vecChunks);
		for (const std::vector<uint8_t>& vecChunk : vecChunks)
		{
			for (Net::ClientKey iKey : g_pServer->Get_ClientKeys())
				g_pServer->Send_Packet(iKey, static_cast<uint16_t>(Proto::PKT::Room_Events), vecChunk.data(), static_cast<uint16_t>(vecChunk.size()));
			++g_Host.iEventPackets;
		}
	}

	void Publish_RoomVars()
	{
		const Shared::CRoom& tRoom = *g_Host.pRoom;
		Set_ServerVar(Proto::VarName::ROOM_TICK, tRoom.Get_Tick());

		const Shared::CBoss* pBoss = tRoom.Get_Boss();
		if (pBoss == nullptr)
		{
			Set_ServerVar(Proto::VarName::BOSS_STATE, uint32_t{ 0xFF });
			return;
		}
		/* 위치는 작은 떨림까지 매 틱 보내지 않도록 0.5 단위로 */
		const Shared::VEC2 vPos = pBoss->Get_Pos();
		Set_ServerVar(Proto::VarName::BOSS_X, std::round(vPos.fX * 2.f) * 0.5f);
		Set_ServerVar(Proto::VarName::BOSS_Y, std::round(vPos.fY * 2.f) * 0.5f);
		const std::optional<Shared::BOSS_STATE> eState = pBoss->Get_State();
		Set_ServerVar(Proto::VarName::BOSS_STATE, eState ? static_cast<uint32_t>(*eState) : uint32_t{ 0xFF });
		Set_ServerVar(Proto::VarName::BOSS_HP, std::round(pBoss->Get_HpRatio() * 1000.f) / 1000.f);
	}

	/* 30틱 고정. 밀린 만큼 따라잡되 한 번에 MAX_STEPS_PER_FRAME까지 */
	void Update_Room()
	{
		if (g_Host.pRoom == nullptr)
			return;

		const ULONGLONG iNow = GetTickCount64();
		g_Host.iAccumMs += iNow - g_Host.iLastStepMs;
		g_Host.iLastStepMs = iNow;

		std::vector<Shared::ROOM_EVENT> vecEvents;
		int iSteps = 0;
		while (g_Host.iAccumMs >= Shared::PIU_TICK_MS && iSteps < MAX_STEPS_PER_FRAME)
		{
			g_Host.pRoom->Step();
			g_Host.iAccumMs -= Shared::PIU_TICK_MS;
			++iSteps;
		}
		if (iSteps == MAX_STEPS_PER_FRAME)
			g_Host.iAccumMs = 0;		/* 너무 밀렸으면 버린다 (따라잡느라 멈추지 않게) */
		if (iSteps == 0)
			return;

		g_Host.pRoom->Drain_Events(vecEvents);
		Send_RoomEvents(vecEvents);
		Publish_RoomVars();
	}

	std::string Format(const char* szFormat, ...)
	{
		char szBuffer[256]{};
		va_list Args;
		va_start(Args, szFormat);
		vsnprintf(szBuffer, sizeof(szBuffer), szFormat, Args);
		va_end(Args);
		return szBuffer;
	}

	std::string To_String(const Net::VarValue& Value)
	{
		switch (Value.index())
		{
		case 0:  return Format("bool   %s", std::get<bool>(Value) ? "true" : "false");
		case 1:  return Format("int32  %d", std::get<int32_t>(Value));
		case 2:  return Format("uint32 %u", std::get<uint32_t>(Value));
		case 3:  return Format("int64  %lld", std::get<int64_t>(Value));
		default: return Format("float  %.3f", std::get<float>(Value));
		}
	}

	void Add_PacketLog(const char* szDirection, const Net::Event& tEvent)
	{
		SYSTEMTIME tTime{};
		GetLocalTime(&tTime);

		std::string strDetail{};
		if (tEvent.Get_PacketType() == static_cast<uint16_t>(Proto::PKT::Var_Set) && tEvent.Get_BodyLen() == sizeof(Proto::Var_Set))
		{
			Proto::Var_Set	tPacket{};
			Net::VarValue	Value{};
			memcpy(&tPacket, tEvent.Get_Body(), sizeof(tPacket));
			tPacket.szKey[sizeof(tPacket.szKey) - 1] = '\0';
			if (Proto::To_VarValue(tPacket, Value))
				strDetail = Format("  %s = %s", tPacket.szKey, To_String(Value).c_str());
		}

		g_dequePacketLogs.push_back(Format("%02d:%02d:%02d.%03d  %s  #%-3llu %-8s %4uB%s",
			tTime.wHour, tTime.wMinute, tTime.wSecond, tTime.wMilliseconds, szDirection,
			tEvent.iKey, Proto::To_String(tEvent.Get_PacketType()), tEvent.Get_BodyLen(), strDetail.c_str()));

		if (g_dequePacketLogs.size() > MAX_PACKET_LOG)
			g_dequePacketLogs.pop_front();
	}

	/* 새로 들어온 클라에게 지금까지 저장된 값을 전부 알려줌 + 빈 슬롯이 있으면 방에 참가 */
	void On_Connect(const Net::Event& tEvent)
	{
		for (const auto& [strKey, tEntry] : g_VarStore.Get_Vars())
			g_pServer->Send_Packet(tEvent.iKey, static_cast<uint16_t>(Proto::PKT::Var_Set), Proto::Make_VarSet(strKey, tEntry.Value));

		uint8_t iSlot = Find_Slot(Net::NONE_CLIENTKEY);
		if (iSlot != NO_SLOT && g_Host.pRoom)
		{
			g_Host.arrSlotKeys[iSlot] = tEvent.iKey;
			g_Host.arrInputs[iSlot] = Shared::PLAYER_INPUT{};
			g_Host.arrRawDamage[iSlot] = 0;			/* 새 접속 클라는 누적을 0부터 보낸다 */
			g_Host.arrDamageBase[iSlot] = 0;
			g_Host.arrInputs[iSlot].vFloorPos = g_Host.Bundle->arrPlayerStart[iSlot];
			g_Host.pRoom->Join_Player(iSlot);
			g_Host.pRoom->Set_PlayerInput(iSlot, g_Host.arrInputs[iSlot]);
			if (g_Host.isBossSpawned == false)
				Spawn_PiuBoss();
			Add_RoomLog(Format("#%llu → 슬롯 %u", tEvent.iKey, iSlot));
		}
		else
		{
			iSlot = NO_SLOT;
			Add_RoomLog(Format("#%llu 관전 (슬롯 없음)", tEvent.iKey));
		}
		Set_ServerVar(Proto::VarName::Slot_Of(tEvent.iKey), static_cast<uint32_t>(iSlot));
	}

	void On_Receive(const Net::Event& tEvent)
	{
		++g_iRecvCount;
		Add_PacketLog("RECV", tEvent);

		if (tEvent.Get_PacketType() != static_cast<uint16_t>(Proto::PKT::Var_Set)) return;
		if (tEvent.Get_BodyLen() != sizeof(Proto::Var_Set)) return;		/* 크기가 다르면 버림 */

		Proto::Var_Set	tPacket{};
		Net::VarValue	Value{};
		memcpy(&tPacket, tEvent.Get_Body(), sizeof(tPacket));
		tPacket.szKey[sizeof(tPacket.szKey) - 1] = '\0';				/* 끝 문자가 없는 조작 패킷 대비 */
		if (!Proto::To_VarValue(tPacket, Value)) return;

		/* 주인 키를 앞에 붙여 저장 → 다른 클라가 같은 이름을 써도 안 겹치고, 남의 값을 덮어쓸 수 없음 */
		const std::string strKey = Proto::Owner_Prefix(tEvent.iKey) + tPacket.szKey;
		g_VarStore.Register(strKey, Value, true).Value = Value;

		/* 보낸 사람을 뺀 전원에게 중계. ponytail: 방 구분 없이 전원. 방이 생기면 같은 방만 */
		const Proto::Var_Set tRelay = Proto::Make_VarSet(strKey, Value);
		for (Net::ClientKey iKey : g_pServer->Get_ClientKeys())
			if (iKey != tEvent.iKey)
				g_pServer->Send_Packet(iKey, static_cast<uint16_t>(Proto::PKT::Var_Set), tRelay);

		/* 방에 참가한 플레이어면 방 입력에도 반영 */
		const uint8_t iSlot = Find_Slot(tEvent.iKey);
		if (iSlot != NO_SLOT)
			Apply_PlayerVar(iSlot, tPacket.szKey, Value);
	}

	/* 나간 사람의 값을 지우고 남은 사람들에게 알림 (이 시점엔 아직 접속자 목록에 남아 있음) */
	void On_Disconnect(const Net::Event& tEvent)
	{
		g_VarStore.Erase_Prefix(Proto::Owner_Prefix(tEvent.iKey));

		/* 끊김 = 방에서 바로 제거 (원작도 던전에서 튕김) */
		const uint8_t iSlot = Find_Slot(tEvent.iKey);
		if (iSlot != NO_SLOT)
		{
			if (g_Host.pRoom)
				g_Host.pRoom->Leave_Player(iSlot);
			g_Host.arrSlotKeys[iSlot] = Net::NONE_CLIENTKEY;
			g_Host.arrInputs[iSlot] = Shared::PLAYER_INPUT{};
			Add_RoomLog(Format("#%llu 슬롯 %u 나감", tEvent.iKey, iSlot));
		}
		Set_ServerVar(Proto::VarName::Slot_Of(tEvent.iKey), uint32_t{ NO_SLOT });	/* Erase_Prefix는 slot.1이 slot.12도 지우므로 값만 비운다 */

		const Proto::Leave tLeave{ tEvent.iKey };
		for (Net::ClientKey iKey : g_pServer->Get_ClientKeys())
			if (iKey != tEvent.iKey)
				g_pServer->Send_Packet(iKey, static_cast<uint16_t>(Proto::PKT::Leave), tLeave);
	}

	void On_Send(const Net::Event& tEvent)
	{
		if (tEvent.Is_NetPacket()) return;	/* 키 할당 같은 NetLib 내부 패킷은 내역에서 제외 */
		++g_iSendCount;
		Add_PacketLog("SEND", tEvent);
	}

	/* 이 PC의 내부 IP. 인터넷으로 나갈 때 쓰는 랜카드의 주소를 고름 (가상 랜카드 주소가 섞이지 않게) */
	/* UDP connect는 나갈 길만 정하고 패킷은 보내지 않음 */
	std::string Find_LocalIP()
	{
		const SOCKET hSocket = socket(AF_INET, SOCK_DGRAM, 0);
		if (hSocket == INVALID_SOCKET) return "확인 실패";

		sockaddr_in tAddr{};
		tAddr.sin_family = AF_INET;
		tAddr.sin_port = htons(53);
		inet_pton(AF_INET, "8.8.8.8", &tAddr.sin_addr);

		int iSize = sizeof(tAddr);
		char szIP[INET_ADDRSTRLEN]{};
		const bool isFound = connect(hSocket, reinterpret_cast<sockaddr*>(&tAddr), sizeof(tAddr)) == 0
			&& getsockname(hSocket, reinterpret_cast<sockaddr*>(&tAddr), &iSize) == 0
			&& inet_ntop(AF_INET, &tAddr.sin_addr, szIP, sizeof(szIP)) != nullptr;
		closesocket(hSocket);

		return isFound ? szIP : "확인 실패";
	}

	std::string	g_strLocalIP;	/* 서버를 열 때 한 번만 찾음 */

	/* 화면 전체를 문자열 하나로 만들어 한 번에 출력 (깜빡임 방지) */
	void Render()
	{
		std::string strOut = "\x1b[H";
		auto Line = [&](const std::string& strLine) { strOut += strLine + "\x1b[K\n"; };

		Line(Format("=== DNF_Server   내부 IP %s   포트 %u   접속 %zu명   RECV %llu   SEND %llu   (ESC 종료) ===",
			g_strLocalIP.c_str(), g_pServer->Get_PortNum(), g_pServer->Get_ClientKeys().size(), g_iRecvCount, g_iSendCount));

		Line("");
		Line("[접속 기록]");
		const auto& dequeLogs = g_pServer->Get_Logs();
		for (size_t i = dequeLogs.size() > SHOW_CONNECT_LOG ? dequeLogs.size() - SHOW_CONNECT_LOG : 0; i < dequeLogs.size(); ++i)
		{
			static const char* szTypes[]{ "접속", "끊김", "거절", "기타" };
			const Net::NetLog& tLog = dequeLogs[i];
			Line(Format("  %02d:%02d:%02d  %s  #%-3llu %s:%u", tLog.tTime.wHour, tLog.tTime.wMinute, tLog.tTime.wSecond,
				szTypes[min(static_cast<int>(tLog.eType), 3)], tLog.iKey, tLog.strIP.c_str(), tLog.iPortNum));
		}

		Line("");
		if (g_Host.pRoom)
		{
			const Shared::CBoss* pBoss = g_Host.pRoom->Get_Boss();
			const std::optional<Shared::BOSS_STATE> eState = pBoss ? pBoss->Get_State() : std::nullopt;
			static const char* szStates[]{ "Combat", "Groggy", "Dead" };
			Line(Format("[방]  틱 %u   슬롯0 #%llu   슬롯1 #%llu   보스 %s HP %.1f%%   장판 %zu   구슬 %zu   이벤트 패킷 %llu   (R 다시 시작)",
				g_Host.pRoom->Get_Tick(), g_Host.arrSlotKeys[0], g_Host.arrSlotKeys[1],
				eState ? szStates[min(static_cast<int>(*eState), 2)] : "-",
				pBoss ? pBoss->Get_HpRatio() * 100.f : 0.f,
				g_Host.pRoom->Get_Hazards().size(), g_Host.pRoom->Get_Pickups().size(), g_Host.iEventPackets));
		}
		if (!g_Host.strError.empty())
			Line("  오류 : " + g_Host.strError);
		for (const std::string& strLog : g_Host.dequeRoomLogs)
			Line("  " + strLog);

		Line("");
		Line("[패킷 내역]");
		for (size_t i = g_dequePacketLogs.size() > SHOW_PACKET_LOG ? g_dequePacketLogs.size() - SHOW_PACKET_LOG : 0; i < g_dequePacketLogs.size(); ++i)
			Line("  " + g_dequePacketLogs[i]);

		Line("");
		Line(Format("[동기화 변수]  %zu개", g_VarStore.Get_Vars().size()));
		std::map<std::string, const Net::VarEntry*> mapSorted;		/* 이름순으로 보여주기 */
		for (const auto& [strKey, tEntry] : g_VarStore.Get_Vars())
			mapSorted[strKey] = &tEntry;
		int iShown{ 0 };
		for (const auto& [strKey, pEntry] : mapSorted)
		{
			if (iShown++ >= SHOW_VARS) { Line("  ..."); break; }
			Line(Format("  %-40s %s", strKey.c_str(), To_String(pEntry->Value).c_str()));
		}

		strOut += "\x1b[J";
		fwrite(strOut.data(), 1, strOut.size(), stdout);
		fflush(stdout);
	}
}

int main()
{
	/* "\x1b[H" 같은 커서 제어 문자를 CMD가 해석하도록 켜기 */
	HANDLE	hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
	DWORD	dwMode{ 0 };
	if (GetConsoleMode(hConsole, &dwMode))
		SetConsoleMode(hConsole, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

	if (!Net::Net_Init())
	{
		printf("WSAStartup 실패\n");
		return 1;
	}

	g_strLocalIP = Find_LocalIP();

	Net::CServer::Init_Data tData{};
	tData.iPortNum = Proto::SERVER_PORT;
	g_pServer = Net::CServer::Create(tData);
	if (g_pServer == nullptr)
	{
		printf("서버 열기 실패 (포트 %u 를 이미 쓰는 중인지 확인)\n", Proto::SERVER_PORT);
		Net::Net_Release();
		return 1;
	}

	g_pServer->Resigster_CallBackNetEvent(On_Connect, nullptr, On_Receive, On_Send, On_Disconnect);

	if (!Init_RoomHost())
	{
		Net::Net_Release();
		return 1;
	}

	printf("\x1b[2J");
	ULONGLONG iLastRender{ 0 };
	for (;;)
	{
		if (_kbhit())
		{
			const int iKey = _getch();
			if (iKey == 27) break;
			if (iKey == 'r' || iKey == 'R') Create_Room();		/* 영상 다시 찍기용 */
		}

		g_pServer->Pre_Update();	/* 접속 / 수신 / 끊김 처리 → 콜백 */
		Update_Room();				/* 방 Step → 이벤트 패킷, 서버 변수 */
		g_pServer->Late_Update();	/* 모아둔 보내기 전송 */

		const ULONGLONG iNow = GetTickCount64();
		if (iNow - iLastRender >= 200)
		{
			Render();
			iLastRender = iNow;
		}

		Sleep(1);		/* 30틱을 고르게 (5ms면 틱 간격이 들쭉날쭉) */
	}

	/* 서버 소켓을 닫아야 Accept 스레드가 끝남. ExitProcess로 바로 종료 (접속 대기 중인 accept를 기다리지 않음) */
	Net::Net_Release();
	ExitProcess(0);
}
