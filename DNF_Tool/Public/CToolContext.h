#pragma once

namespace Engine
{
	class CGameManager;
}

NS_BEGIN(Tool)

class CToolViewport;

// 여러 툴이 함께 쓰는 서비스 묶음. 셸이 소유하고, 툴은 Initialize에서 참조로 받는다.
// 엔진 Desc 구조체처럼 값만 담는 묶음이라 멤버에 m_ 접두사를 붙이지 않는다.
// 서비스가 늘어나면(렌더러 등) 여기에 추가한다. 툴 인터페이스(CToolBase)는 바뀌지 않는다.
// 포인터는 빌려 쓰는 것이다: 셸이 툴보다 늦게 해제하므로 툴은 AddRef/Release 하지 않는다.
struct CToolContext
{
	ComPtr<Device>				pDevice;
	ComPtr<DeviceContext>		pContext;
	Engine::CGameManager*		pGameManager{ nullptr };
	CToolViewport*				pViewport{ nullptr };	// Scene 창 (화면이 하나라 모든 툴이 공유)
};

NS_END
