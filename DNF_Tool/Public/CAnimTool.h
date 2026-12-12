#pragma once

#include "CToolBase.h"
#include "CAnimDocument.h"
#include "CAnimTrackWidget.h"
#include "CAnimInspectorWidget.h"

NS_BEGIN(Tool)
FD CToolViewport;
FD CAnimSpriteSet;
FD CToolSpriteRenderer;
FD CToolCharacter;
FD CAnimSpriteComponent;
FD CAnimPlayer;

// 스프라이트 창 상태 (불러오기 + Scene 보기 옵션. 저장하지 않는 미리보기 설정)
struct ANIM_SPRITE_VIEW_UI
{
	wstring			wstrJsonPath;			// 마지막으로 성공한 sprite.json 경로 (찾아보기 창의 시작 폴더)
	wstring			wstrCharacterPath;		// 마지막으로 연 character.json (없으면 빈 문자열)
	wstring			wstrClipPath;			// Clip, Action을 저장할 clip.json, action.json. 캐릭터를 열 때 정해진다 (없으면 빈 문자열)
	wstring			wstrActionPath;
	std::string		strAnimMessage;			// clip.json, action.json 읽기, 저장 결과
	std::string		strError;				// 불러오기 실패 이유
	float			fZoom{ 2.f };
	bool			bShowCanvas{ true };	// 캔버스 테두리, 피벗 표시
};

// 파츠 레이어 하나 = sprite.json 하나 (몸체, 상의, 바지 ...). 목록 앞에 있는 것부터 그린다 (뒤에 깔린다).
// 화면 확인용이라 저장하지 않는다 (character.json은 직렬화 단계에서 정한다, ANIM_TOOL.md 11절)
struct ANIM_SPRITE_LAYER
{
	CAnimSpriteSet*	pSpriteSet{ nullptr };	// 소유 (CAnimTool이 해제)
	wstring			wstrJsonPath;			// [다시 읽기]용
	bool			bVisible{ true };
};

// 스프라이트 창이 돌려주는 레이어 조작. 반영은 툴이 한다 (패널이 상태를 직접 바꾸지 않는다, TOOL.md 3절)
struct ANIM_SPRITE_LAYER_REQUEST
{
	enum class KIND { NONE, ADD, OPEN_CHARACTER, RELOAD, REMOVE, MOVE_UP, MOVE_DOWN, TOGGLE_VISIBLE };

	KIND			eKind{ KIND::NONE };
	int32_t			iLayer{ -1 };			// ADD 외
	wstring			wstrJsonPath;			// ADD, OPEN_CHARACTER
};

// 속성 패널(Clip, Action)의 입력칸 상태. ImGui 입력칸은 char 버퍼가 필요해서 문서 원본과 따로 둔다
struct ANIM_CLIP_EDIT_UI
{
	char			szName[128]{};
	char			szFrameText[2048]{};
	char			szActionName[128]{};
	std::string		strNameError;			// 이름 변경 실패 이유 (다음 입력까지 표시)
};

// 애니메이션 툴 (ANIM_TOOL.md). 창: Clip, Action 목록 / 속성(고른 Clip 또는 Action의 값) / 트랙(재생, 스크럽, 선택, 이벤트 드래그) /
// 인스펙터(선택한 이벤트 값, 프레임 구간 ms) / Scene(그림) / 스프라이트(불러오기, 보기 옵션). 한 기능은 한 창에만 둔다 (TOOL.md 3절)
// 상태는 책임별로 나눈다: 문서(원본, Undo) / 캐릭터(위치, 방향, 재생) / 선택 / 패널 입력칸 (TOOL.md 3절)
class CAnimTool final : public CToolBase
{
private:
	explicit CAnimTool() = default;
	virtual ~CAnimTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Animation"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;

	virtual void			Update_World(float fTimeDelta) override;
	// Scene: 재생 중인 프레임을 툴 렌더러로 그린다 (캔버스 테두리, 피벗 포함)
	virtual void			Render_World() override;
	virtual void			Draw_Windows() override;
	virtual void			Draw_Menu() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;

	// Clip, Action을 연 캐릭터의 clip.json, action.json에 저장한다 (파일 메뉴 [저장] 또는 Ctrl+S, 엔진 CClipFile, CActionFile).
	// 캐릭터를 열지 않았으면 실패
	virtual bool			Has_Unsaved() const override { return m_tDocument.Is_Dirty(); }
	virtual HRESULT			Save() override;

private:
	// 문서가 바뀌었거나 선택이 바뀌었으면 재생기, 입력칸을 다시 맞춘다
	void					Sync_FromDocument();
	// 지금 보고 있는 재생 결과: Action을 골랐으면 Action + 미리보기 Clip, 아니면 Clip만. 없으면 nullptr
	const ANIM_PLAY*		Get_CurrentPlay() const;
	// 트랙, 인스펙터에서 칸별 시간이나 이벤트를 고치기 직전에 부른다: 고른 Action이 없으면 이 Clip의 Action을 만들어 고르고,
	// 칸별 시간이 없는 Action이면 Clip의 칸 수만큼 만든다 (Clip을 만들고 트랙에서 바로 편집할 수 있게)
	void					Ensure_Action();
	void					Handle_Shortcuts();
	// 트랙 위젯이 돌려준 조작을 문서, 재생기에 반영한다
	void					Apply_TrackRequest(const ANIM_TRACK_REQUEST& tRequest);
	// 인스펙터 위젯이 돌려준 편집을 문서에 반영한다 (구간 적용은 트랙의 선택 구간 기준)
	void					Apply_InspectorRequest(const ANIM_INSPECTOR_REQUEST& tRequest);
	// 스프라이트 창이 돌려준 레이어 조작을 반영하고, 캐릭터 컴포넌트에 보이는 레이어 목록을 다시 넘긴다
	void					Apply_LayerRequest(const ANIM_SPRITE_LAYER_REQUEST& tRequest);
	// character.json의 아바타 목록으로 레이어를 통째로 바꾸고 (순서, 피벗 포함), 그 캐릭터의 clip.json, action.json에서 Clip, Action을 읽는다 (엔진 CClipFile, CActionFile).
	// 파일을 못 읽으면 기존 레이어를 그대로 둔다
	bool					Open_Character(const wstring& wstrJsonPath);
	// 캐릭터 컴포넌트의 재생기 (스크럽, 한 칸 이동 등 편집기 조작용)
	CAnimPlayer&			Get_Player();

private:
	CToolViewport*			m_pViewport{ nullptr };		// 셸 소유, 빌려 씀

	CAnimDocument			m_tDocument;
	CToolCharacter*			m_pCharacter{ nullptr };	// Scene 캐릭터 (소유). 재생은 이 캐릭터의 애니메이션 컴포넌트가 한다
	CAnimSpriteComponent*	m_pAnimCom{ nullptr };		// m_pCharacter의 컴포넌트 (빌려 씀)

	// 고른 Clip과, 그 Clip에 딸린 Action 중 고른 것 (-1 = Clip만 재생). 트랙, 인스펙터의 편집은 고른 Action에 들어간다
	int32_t					m_iSelectedClip{ -1 };
	int32_t					m_iSelectedAction{ -1 };
	uint32_t				m_iSyncedRevision{ UINT32_MAX };	// 재생기, 입력칸이 맞춰진 문서 버전
	int32_t					m_iSyncedClip{ -1 };
	int32_t					m_iSyncedAction{ -1 };
	int32_t					m_iSyncedFrameCount{ -1 };	// 트랙을 마지막으로 맞춘 프레임 수 (바뀌면 다시 맞춤)

	ANIM_CLIP_EDIT_UI		m_tEditUI;

	ComPtr<Device>			m_pDevice;					// 레이어(sprite.json)를 새로 읽을 때 쓴다
	ComPtr<DeviceContext>	m_pContext;
	std::vector<ANIM_SPRITE_LAYER>	m_vecLayers;		// 미리보기용 파츠 레이어. 0번이 캔버스, 피벗의 기준
	ANIM_SPRITE_VIEW_UI		m_tSpriteViewUI;
	CToolSpriteRenderer*	m_pRenderer{ nullptr };		// Scene 그리기 (소유. 두 번째 툴이 쓰면 셸로 옮긴다)

	ANIM_TRACK_STATE		m_tTrackState;				// 트랙 확대, 스크롤, 선택(이벤트 또는 프레임 구간)
	ANIM_INSPECTOR_STATE	m_tInspectorState;			// 인스펙터 적용 전 입력값 (구간 ms, 속도)

public:
	virtual void			Free() override;
	static CAnimTool*		Create() { return new CAnimTool(); }
};

NS_END
