#pragma once

#include "CToolBase.h"
#include "CCharacterFile.h"	// 엔진: character.json 자료형과 읽기, 쓰기 (클라와 공용, FORMAT.md 3절)

NS_BEGIN(Tool)

using Engine::CHARACTER_AVATAR;
using Engine::CHARACTER_DATA;
using Engine::CCharacterFile;
FD CToolViewport;
FD CToolSpriteRenderer;
FD CAnimSpriteSet;

// Character 탭: 캐릭터 한 명의 기본 정보(<캐릭터>.character.json)를 만든다.
// 지금 담는 것: 이름, anim.json 경로, 기본 아바타 레이어(부위, sprite.json, 그리는 순서, 피벗). 스킬 등은 형식이 정해지면 더한다.
// 창: 캐릭터(파일, 기본 정보, 아바타 목록) / Scene(목록 순서로 겹쳐 본 모습)
class CCharacterTool final : public CToolBase
{
private:
	explicit CCharacterTool() = default;
	virtual ~CCharacterTool() = default;

public:
	virtual const char*		Get_Name() const override { return "Character"; }
	virtual HRESULT			Initialize(const CToolContext& tContext) override;

	virtual void			Render_World() override;
	virtual void			Draw_Windows() override;
	virtual void			Build_DefaultLayout(ImGuiID iDockspaceID) override;

	virtual bool			Has_Unsaved() const override { return m_bDirty; }
	virtual HRESULT			Save() override;

private:
	// 저장하지 않은 변경이 있을 때 확인을 거쳐야 하는 동작
	enum class PENDING { NONE, NEW, OPEN };

	void					Request(PENDING ePending);		// 변경이 있으면 확인 창을 띄우고, 없으면 바로 실행
	void					Execute(PENDING ePending);
	bool					Save_As();

	void					Draw_FilePanel();
	void					Draw_InfoPanel();
	void					Draw_AvatarPanel();

	// m_tData.vecAvatars와 m_vecSpriteSets를 같은 순서로 유지한다
	void					Add_Avatar(Engine::AVATAR_TYPE eType, const wstring& wstrSpritePath);
	void					Remove_Avatar(size_t iIndex);
	void					Swap_Avatars(size_t iLeft, size_t iRight);	// 그리는 순서 바꾸기
	void					Reload_SpriteSet(size_t iIndex);
	// vecAvatars[iIndex]가 캐릭터 피벗(+ 레이어 보정) 기준으로 그려지게 시트에 넣는다 (값을 고쳤거나 시트를 다시 읽은 뒤)
	void					Apply_PivotOffset(size_t iIndex);
	void					Clear_SpriteSets();
	void					Apply_AllPivotOffsets();

private:
	CToolViewport*			m_pViewport{ nullptr };		// 셸 소유, 빌려 씀
	ComPtr<Device>			m_pDevice;
	ComPtr<DeviceContext>	m_pContext;
	// ponytail: 렌더러를 탭마다 하나씩 둔다 (셰이더를 한 번 더 컴파일). 셸 소유로 옮기면 CToolContext로 빌려 쓴다
	CToolSpriteRenderer*	m_pRenderer{ nullptr };		// 소유

	CHARACTER_DATA			m_tData;
	wstring					m_wstrJsonPath;				// 비어 있으면 아직 저장한 적 없는 새 캐릭터
	bool					m_bDirty{ false };
	PENDING					m_ePending{ PENDING::NONE };
	std::string				m_strMessage;				// 열기, 저장 결과 한 줄 (UTF-8)

	// 미리보기. vecAvatars[i]의 시트가 m_vecSpriteSets[i] (읽지 못했으면 Is_Loaded가 false)
	std::vector<CAnimSpriteSet*>	m_vecSpriteSets;	// 소유
	std::vector<std::string>		m_vecLoadErrors;	// 시트를 읽지 못한 이유 (같은 순서)
	Engine::AVATAR_TYPE		m_eTypeTab{ Engine::AVATAR_TYPE::END };	// 레이어 목록에서 고른 부위 탭. END = 전체
	std::string				m_strPivotMessage;		// [스킨에서 자동 찾기] 결과 한 줄 (UTF-8)
	int32_t					m_iPreviewFrame{ 0 };
	float					m_fZoom{ 2.f };

public:
	virtual void			Free() override;
	static CCharacterTool*	Create() { return new CCharacterTool(); }
};

NS_END
