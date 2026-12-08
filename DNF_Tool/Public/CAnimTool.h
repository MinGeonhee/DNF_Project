#pragma once

#include "CToolBase.h"
#include "CAnimDocument.h"
#include "CAnimPlayer.h"
#include "CAnimTrackWidget.h"

NS_BEGIN(Tool)
FD CToolViewport;
FD CAnimSpriteSet;

// 스프라이트 미리보기 창 상태
struct ANIM_SPRITE_VIEW_UI
{
	wstring			wstrJsonPath;			// 마지막으로 성공한 sprite.json 경로 (찾아보기 창의 시작 폴더로도 쓴다)
	std::string		strError;				// 불러오기 실패 이유
	float			fZoom{ 2.f };
	bool			bFlip{ false };			// 좌우 반전 (FORMAT.md 1절 공식)
	bool			bShowCanvas{ true };	// 캔버스 테두리·피벗 표시
};

// 클립 속성 패널의 입력칸 상태. ImGui 입력칸은 char 버퍼가 필요해서 문서 원본과 따로 둔다
struct ANIM_CLIP_EDIT_UI
{
	char			szName[128]{};
	char			szFrameText[2048]{};
	std::string		strNameError;			// 이름 변경 실패 이유 (다음 입력까지 표시)
	int32_t			iAllMs{ CAnimDocument::DEFAULT_FRAME_MS };
};

// 애니메이션 툴 (ANIM_TOOL.md). 창: 클립 목록 / 클립 속성 / 트랙(재생 컨트롤·스크럽·이벤트) / Scene·스프라이트. 인스펙터(4-3)는 이후 단계.
// 한 기능은 한 창에만 둔다 (재생 컨트롤은 4-2 후 트랙 도구 줄로 합침)
// 상태는 책임별로 나눈다: 문서(원본·Undo) / 재생기(시간) / 선택 / 패널 입력칸 (TOOL.md 3절)
class CAnimTool final : public CToolBase
{
private:
	explicit CAnimTool() = default;
	virtual ~CAnimTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Animation"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;

	virtual void			Update_World(float fTimeDelta) override;
	virtual void			Draw_Windows() override;
	virtual void			Draw_Menu() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;

private:
	// 문서가 바뀌었거나 선택이 바뀌었으면 재생기·입력칸을 다시 맞춘다
	void					Sync_FromDocument();
	void					Select_Clip(int32_t iClip);
	void					Handle_Shortcuts();
	// 트랙 위젯이 돌려준 조작을 문서·재생기에 반영한다
	void					Apply_TrackRequest(const ANIM_TRACK_REQUEST& tRequest);

private:
	CToolViewport*			m_pViewport{ nullptr };		// 셸 소유, 빌려 씀

	CAnimDocument			m_tDocument;
	CAnimPlayer				m_tPlayer;
	std::vector<ANIM_EVENT_KEY>	m_vecTickKeys;			// Tick 출력 재사용 (4-2에서 트랙 표시에 사용)
	int32_t					m_iLoopCount{ 0 };			// 선택 후 반복 횟수 (재생 확인용)

	int32_t					m_iSelectedClip{ -1 };
	uint32_t				m_iSyncedRevision{ UINT32_MAX };	// 재생기·입력칸이 맞춰진 문서 버전
	int32_t					m_iSyncedClip{ -1 };

	ANIM_CLIP_EDIT_UI		m_tEditUI;

	CAnimSpriteSet*			m_pSpriteSet{ nullptr };	// 미리보기용 sprite.json + 시트 (소유)
	ANIM_SPRITE_VIEW_UI		m_tSpriteViewUI;

	ANIM_TRACK_STATE		m_tTrackState;				// 트랙 확대·스크롤·선택 이벤트

public:
	virtual void			Free() override;
	static CAnimTool*		Create() { return new CAnimTool(); }
};

NS_END
