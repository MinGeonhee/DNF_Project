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

// DockBuilder 등 ImGui 내부 API (엔진 DLL이 IMGUI_API로 export).
// Debug에서 엔진이 '#define new DBG_NEW'를 걸어 두어 imgui_internal.h의 placement new가 깨지므로,
// 이 헤더를 include하는 동안만 new 매크로를 풀었다가 되돌린다. 다른 곳에서 직접 include하지 않는다
#pragma push_macro("new")
#undef new
#include "imgui_internal.h"
#pragma pop_macro("new")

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
