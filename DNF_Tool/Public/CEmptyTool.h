#pragma once

#include "CToolBase.h"

NS_BEGIN(Tool)

// 아직 만들지 않은 툴의 탭 자리. 실제 툴(C<툴>Tool)이 생기면 등록 줄만 바꾸고 이 클래스는 쓰지 않는다.
class CEmptyTool final : public CToolBase
{
private:
	explicit CEmptyTool(const char* pName) : m_strName(pName) {}
	virtual ~CEmptyTool() = default;

public:
	virtual const char*		Get_Name() const override { return m_strName.c_str(); }
	virtual HRESULT			Initialize(const CToolContext& tContext) override { return S_OK; }

	virtual void			Draw_Windows() override
	{
		// 창 이름에 툴 이름을 넣어 툴끼리 창이 섞이지 않게 한다
		const string strWindow = m_strName + " (empty)";
		if (ImGui::Begin(strWindow.c_str()))
			ImGui::TextUnformatted("Not implemented yet.");
		ImGui::End();
	}

	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override
	{
		const string strWindow = m_strName + " (empty)";
		ImGui::DockBuilderDockWindow(strWindow.c_str(), iDockspaceID);
	}

private:
	string					m_strName;

public:
	static CEmptyTool*		Create(const char* pName) { return new CEmptyTool(pName); }
};

NS_END
