#pragma once

#include "CBase.h"
#include "CToolContext.h"
// Build_DefaultLayout의 DockBuilder API(imgui_internal.h)는 pch.h에서 include한다

NS_BEGIN(Tool)

// 툴 하나의 인터페이스. 셸은 이 함수들만 호출한다.
// 새 툴은 이 클래스를 상속하고 셸에 Register_Tool<C툴>() 한 줄로 등록한다.
class CToolBase : public CBase
{
protected:
	explicit CToolBase() = default;
	virtual ~CToolBase() = default;

public:
	// 탭·메뉴에 보이는 이름. 도킹스페이스 ID도 이 이름으로 만든다 (툴끼리 겹치면 안 된다)
	virtual const char*		Get_Name() const = 0;

	// 처음 탭에 들어갈 때 한 번만 호출된다 (지연 초기화). 실패하면 탭은 남고 다음에 다시 시도한다
	virtual HRESULT			Initialize(const CToolContext& tContext) = 0;

	// 탭 전환 알림. 상태는 유지되므로 재로딩하지 않는다
	virtual void			On_Enter() {}
	virtual void			On_Exit() {}

	// 활성 툴만 호출된다. 툴이 소유한 오브젝트를 직접 갱신·렌더한다 (TOOL.md 4절 임시 구조)
	virtual void			Update_World(float fTimeDelta) {}
	virtual void			Render_World() {}

	// 툴의 ImGui 창들. 셸이 만든 도킹스페이스 안에 그린다
	virtual void			Draw_Windows() = 0;
	// 메뉴바에 붙는 툴 전용 메뉴 (BeginMainMenuBar 안에서 호출된다)
	virtual void			Draw_Menu() {}
	// ini에 이 툴의 도킹 배치가 없을 때 한 번 호출된다. iDockspaceID에 창을 배치한다
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) {}

	// 저장은 이 두 함수로만 한다. 종료 시 셸이 모든 툴에 확인한다
	virtual bool			Has_Unsaved() const { return false; }
	virtual HRESULT			Save() { return S_OK; }
};

NS_END
