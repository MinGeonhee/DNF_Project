#pragma once

#include "CToolBase.h"
#include "CSpritePacker.h"

NS_BEGIN(Tool)

// 패킹 결과 창 상태
struct PACK_RESULT_UI
{
	SPRITE_PACK_REPORT		tReport;
	bool					bHasResult{ false };	// 한 번이라도 패킹했는지
};

// Packer 탭: Rabi 출력 폴더(IMG) → 시트 PNG + sprite.json (CSpritePacker).
// 창: 패킹 설정(입력 폴더 목록, 출력 폴더, 피벗, 페이지, 간격, [패킹]) / 결과(로그). Scene은 쓰지 않는다.
// 결과 확인은 Animation 탭 스프라이트 창 [열기...]로 한다 (미리보기를 두 곳에 두지 않는다)
class CPackTool final : public CToolBase
{
private:
	explicit CPackTool() = default;
	virtual ~CPackTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Packer"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;
	virtual void			Draw_Windows() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;

private:
	SPRITE_PACK_DESC		m_tDesc;					// 패킹 설정 (저장하지 않는다)
	int32_t					m_iSelectedInput{ -1 };		// 입력 목록에서 고른 줄
	PACK_RESULT_UI			m_tResultUI;
	std::string				m_strPivotMessage;			// [발밑 자동 찾기] 결과 한 줄 (UTF-8)
	bool					m_bComInitialized{ false };	// 폴더 고르기 창, PNG(WIC)에 필요. 이 툴이 올린 몫만 내린다

public:
	virtual void			Free() override;
	static CPackTool*		Create() { return new CPackTool(); }
};

NS_END
