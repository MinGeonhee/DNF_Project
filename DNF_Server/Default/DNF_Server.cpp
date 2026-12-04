/* DNF_Server : 중계 서버 + CMD 디버그 화면
   - 판정 / 게임 로직 없음. 받은 동기화 변수를 저장하고 다른 클라에게 넘겨주기만 함
   - 화면 : 접속 기록 / 패킷 송수신 내역 / 저장된 동기화 변수 목록 (ESC = 종료) */
#include <conio.h>
#include <cstdarg>
#include <cstdio>
#include <algorithm>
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

	/* 새로 들어온 클라에게 지금까지 저장된 값을 전부 알려줌 */
	void On_Connect(const Net::Event& tEvent)
	{
		for (const auto& [strKey, tEntry] : g_VarStore.Get_Vars())
			g_pServer->Send_Packet(tEvent.iKey, static_cast<uint16_t>(Proto::PKT::Var_Set), Proto::Make_VarSet(strKey, tEntry.Value));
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
	}

	/* 나간 사람의 값을 지우고 남은 사람들에게 알림 (이 시점엔 아직 접속자 목록에 남아 있음) */
	void On_Disconnect(const Net::Event& tEvent)
	{
		g_VarStore.Erase_Prefix(Proto::Owner_Prefix(tEvent.iKey));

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

	/* 화면 전체를 문자열 하나로 만들어 한 번에 출력 (깜빡임 방지) */
	void Render()
	{
		std::string strOut = "\x1b[H";
		auto Line = [&](const std::string& strLine) { strOut += strLine + "\x1b[K\n"; };

		Line(Format("=== DNF_Server   포트 %u   접속 %zu명   RECV %llu   SEND %llu   (ESC 종료) ===",
			g_pServer->Get_PortNum(), g_pServer->Get_ClientKeys().size(), g_iRecvCount, g_iSendCount));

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

	printf("\x1b[2J");
	ULONGLONG iLastRender{ 0 };
	for (;;)
	{
		if (_kbhit() && _getch() == 27) break;

		g_pServer->Pre_Update();	/* 접속 / 수신 / 끊김 처리 → 콜백 */
		g_pServer->Late_Update();	/* 모아둔 보내기 전송 */

		const ULONGLONG iNow = GetTickCount64();
		if (iNow - iLastRender >= 200)
		{
			Render();
			iLastRender = iNow;
		}

		Sleep(5);
	}

	/* 서버 소켓을 닫아야 Accept 스레드가 끝남. ExitProcess로 바로 종료 (접속 대기 중인 accept를 기다리지 않음) */
	Net::Net_Release();
	ExitProcess(0);
}
