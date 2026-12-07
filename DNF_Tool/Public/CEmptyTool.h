#pragma once

#include "CToolBase.h"
#include "CToolViewport.h"

NS_BEGIN(Tool)

// 아직 만들지 않은 툴의 탭 자리. 실제 툴(C<툴>Tool)이 생기면 등록 줄만 바꾸고 이 클래스는 쓰지 않는다.
// Scene 창을 함께 띄워 뷰포트(백버퍼 복사·종횡비·마우스 좌표)를 확인할 수 있게 한다.
class CEmptyTool final : public CToolBase
{
private:
	explicit CEmptyTool(const char* pName)
		: m_strName(pName)
		, m_strInfoWindow(string(pName) + " (empty)")	// 창 이름에 툴 이름을 넣어 툴끼리 창이 섞이지 않게 한다
		, m_strSceneWindow(string("Scene##") + pName)	// 화면에는 "Scene", ID는 툴마다 다르게
	{}
	virtual ~CEmptyTool() = default;

public:
	virtual const char*		Get_Name() const override { return m_strName.c_str(); }

	virtual HRESULT			Initialize(const CToolContext& tContext) override
	{
		m_pViewport = tContext.pViewport;
		NULLPTR_RETURN_EFAIL(m_pViewport);
		return S_OK;
	}

	virtual void			Draw_Windows() override
	{
		m_pViewport->Draw_Window(m_strSceneWindow.c_str());

		if (ImGui::Begin(m_strInfoWindow.c_str()))
		{
			ImGui::TextUnformatted("아직 만들지 않은 툴입니다.");
			ImGui::Separator();

			XMFLOAT2 vMouse{};
			if (m_pViewport->Get_MouseInGame(&vMouse))
				ImGui::Text("마우스(게임 픽셀): %d, %d", static_cast<int32>(floorf(vMouse.x)), static_cast<int32>(floorf(vMouse.y)));
			else
				ImGui::TextUnformatted("마우스(게임 픽셀): Scene 밖");
			ImGui::Text("Scene hovered: %s", m_pViewport->Is_Hovered() ? "true" : "false");
		}
		ImGui::End();
	}

	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override
	{
		// 왼쪽 75% Scene, 오른쪽 25% 정보 창
		ImGuiID iRightID = 0;
		ImGuiID iCenterID = 0;
		ImGui::DockBuilderSplitNode(iDockspaceID, ImGuiDir_Right, 0.25f, &iRightID, &iCenterID);
		ImGui::DockBuilderDockWindow(m_strSceneWindow.c_str(), iCenterID);
		ImGui::DockBuilderDockWindow(m_strInfoWindow.c_str(), iRightID);
	}

private:
	string					m_strName;
	string					m_strInfoWindow;
	string					m_strSceneWindow;
	CToolViewport*			m_pViewport{ nullptr };	// 셸 소유, 빌려 씀

public:
	static CEmptyTool*		Create(const char* pName) { return new CEmptyTool(pName); }
};

NS_END
