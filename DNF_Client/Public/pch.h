#pragma once

/* Net_Header.h expects these from ServerLib's own pch */
#include <memory>
#include <string>
#include <vector>
#include <queue>
#include <map>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <thread>

/* ServerLib first: WinSock2.h has to come before windows.h */
#include "Net_Header.h"

#include "Engine_Define.h"
#include "ClientEnum.h"
#include "ClientStruct.h"

extern HWND			g_hWnd;
extern HINSTANCE	g_hInst;

const int WINCX = 1280;
const int WINCY = 720;
