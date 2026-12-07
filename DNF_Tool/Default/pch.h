#pragma once

#include <memory>
#include <string>
#include <vector>
#include <map>
#include <unordered_map>
// ServerLib 헤더(CEventQueue, CClient 등)가 pch에 기대는 표준 헤더 (Client pch와 동일)
#include <queue>
#include <mutex>
#include <atomic>
#include <thread>

// Net_Header.h는 WinSock2.h를 Windows.h보다 먼저 포함해야 하므로 엔진 헤더보다 앞에 둔다
#include "Net_Header.h"
#include "Engine_Define.h"

extern HWND			g_hWnd;
extern HINSTANCE	g_hInst;

// 툴 창 = 백버퍼 = 게임 해상도 (고정, 16:9). TOOL.md 5절
constexpr unsigned int TOOL_WINCX = 1600;
constexpr unsigned int TOOL_WINCY = 900;

namespace Tool
{
	// 엔진 씬은 툴 전체에 하나만 쓴다 (TOOL.md 4절 임시 구조)
	enum class SCENEID				{ TOOL, END };
	// 충돌 그룹: 툴 오브젝트가 충돌을 쓰게 되면 여기에 추가한다
	enum class COLLIDER_GROUP_ID	{ DEFAULT, END };
}
