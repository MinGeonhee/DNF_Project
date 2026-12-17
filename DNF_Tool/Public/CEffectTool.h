#pragma once
#include "CToolBase.h"

// [임시] SharedLib 헤더는 max 매크로와 충돌해 감싼다 (CBossSimState.h 와 같은 이유)
#pragma push_macro("max")
#undef max
#include "EffectData.h"
#pragma pop_macro("max")

NS_BEGIN(Tool)

FD CAnimSpriteSet;

// Effect 탭 : 보스 이펙트 표(Data/Effect/<보스>.effect.json)를 편집한다. 형식은 Docs/FORMAT.md 8절, 읽기·쓰기는 SharedLib EffectData 한 곳.
// 이펙트 한 줄 = ID, 일반·더하기 그림(sprite.json), 층(Floor/Object), 피벗 기준(Sheet/Bottom), fps, 크기, 반복, 보스 방향 따라 뒤집기.
// 장판 프리셋(spawnEffect, impactEffect)·줍기 프리셋(visual, endEffect)이 이 ID 를 가리킨다. 클라는 같은 값으로 그린다 (CPiuArena).
// 창 : 이펙트 표(파일, 목록, 속성) / 미리보기(두 그림을 클라와 같은 규칙으로 겹쳐 재생)
class CEffectTool final : public CToolBase
{
private:
	explicit CEffectTool() = default;
	virtual ~CEffectTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Effect"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;
	virtual void			Update_World(float fTimeDelta) override;
	virtual void			Draw_Windows() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;
	virtual bool			Has_Unsaved() const override { return m_bDirty; }
	virtual HRESULT			Save() override;

private:
	// 미리보기 그림 하나 (일반 또는 더하기)
	struct PREVIEW_SHEET
	{
		CAnimSpriteSet*		pSet{ nullptr };		// 소유
		std::string			strLoadedImg;			// 읽은 이름 (바뀌면 다시 읽음)
		std::string			strError;
		float				fBottomY{ 0.f };		// 모든 프레임의 그림 아래 끝 (캔버스 y). Bottom 피벗용
	};

	enum class PENDING { NONE, OPEN, RELOAD };
	void					Request(PENDING ePending);
	void					Execute(PENDING ePending);
	bool					Open_File(const path& tPath);
	bool					Save_As();

	void					Draw_FilePanel();
	void					Draw_ListPanel();
	void					Draw_PropertyPanel();
	void					Draw_UsagePanel();
	void					Draw_PreviewWindow();

	// 고른 이펙트의 그림을 (이름이 바뀌었으면) 다시 읽고 피벗 기준을 맞춘다
	void					Refresh_PreviewSheets();
	void					Load_PreviewSheet(PREVIEW_SHEET& tSheet, const std::string& strImg);
	// 그림 파일을 골라 이미지 폴더 기준 이름(확장자 없이)으로 돌려준다
	bool					Pick_Image(std::string& strOutImg);
	// 장판·보스 파일을 읽어 각 이펙트 ID 를 누가 쓰는지 모은다 (같은 폴더 묶음 Data/Hazard, Data/Boss)
	void					Scan_Usage();
	bool					Is_IdUnique(const std::string& strId, size_t iExcept) const;
	int32_t					Get_PreviewFrameCount() const;
	void					Mark_Dirty() { m_bDirty = true; }

private:
	ComPtr<Device>			m_pDevice;
	ComPtr<DeviceContext>	m_pContext;
	ComPtr<ID3D11BlendState>	m_pAdditiveBlend;		// 더하기 그림 미리보기용

	Shared::EFFECT_TABLE	m_tTable;
	path					m_tFilePath;				// 비어 있으면 저장한 적 없음
	bool					m_bDirty{ false };
	PENDING					m_ePending{ PENDING::NONE };
	std::string				m_strMessage;				// 열기·저장 결과 한 줄 (UTF-8)

	size_t					m_iSelected{ 0 };
	std::string				m_strIdEdit;				// ID 입력칸 (겹치지 않을 때만 반영)
	size_t					m_iIdEditOf{ SIZE_MAX };	// m_strIdEdit 가 어느 줄 것인지

	// 사용처 : 이펙트 ID -> "장판 piu_spike (impact)" 같은 줄들
	std::vector<std::pair<std::string, std::string>>	m_vecUsage;
	std::string				m_strUsageError;

	// 미리보기
	PREVIEW_SHEET			m_tNormal;
	PREVIEW_SHEET			m_tAdd;
	size_t					m_iPreviewOf{ SIZE_MAX };	// 미리보기가 어느 줄 것인지
	path					m_tPreviewImageDir;
	bool					m_bPlaying{ true };
	float					m_fAge{ 0.f };				// 재생 시간 (초). 프레임 = age × fps
	bool					m_bBossFacingLeft{ false };	// flipWithBoss 확인용
	bool					m_bShowNormal{ true };
	bool					m_bShowAdd{ true };
	float					m_fZoom{ 1.f };
	float					m_fLoopRestSec{ 0.4f };		// 반복이 아닌 이펙트는 끝나고 이만큼 쉬고 다시 틈

public:
	virtual void			Free() override;
	static CEffectTool*		Create() { return new CEffectTool(); }
};

NS_END
