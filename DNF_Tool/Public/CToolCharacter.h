#pragma once

// 애니메이션 툴 Scene에 서 있는 캐릭터 (CGameObject + 원형 Clone, TOOL.md 4절).
// 위치는 Transform에 둔다: x = 가로, y = 깊이(바닥), z = 높이(점프). 화면 피벗 = (x, y - z) (ANIM_TOOL.md 5절).
// 바라보는 방향으로 좌우 반전을 정한다.
//
// [임시] 들고 있는 데이터는 확정이 아니다. 그리기는 엔진 렌더 그룹 대신 툴 렌더러로 직접 한다 (TOOL.md 4절 임시 구조)

#include "CGameObject.h"

NS_BEGIN(Engine)
FD CGameManager;
NS_END

NS_BEGIN(Tool)
FD CAnimSpriteComponent;
FD CToolSpriteRenderer;

class CToolCharacter final : public Engine::CGameObject
{
public:
	static constexpr const wchar_t*	PROTO_KEY = L"Tool_Anim_Proto_GameObject_Character";

private:
	explicit CToolCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	explicit CToolCharacter(const CToolCharacter& Prototype);
	virtual ~CToolCharacter() = default;

protected:
	virtual HRESULT				Clone_Initialize(void* pArg) override;

public:
	// 캐릭터·애니메이션 컴포넌트 원형을 전역에 등록한다. 툴 초기화에서 한 번 부른다
	static HRESULT				Register_Prototypes(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager);
	// 원형을 Clone해 만든다. 반환값은 부른 쪽이 소유한다 (Safe_Release)
	static CToolCharacter*		Spawn(Engine::CGameManager* pGameManager, const wstring& wstrName);

public:
	virtual void				Update(float fTimeDelta) override;
	// 툴 렌더러로 지금 프레임을 그린다. 그릴 프레임이 없으면 아무것도 그리지 않는다
	void						Render_Sprite(CToolSpriteRenderer& tRenderer) const;

	virtual void				Add_ColliderGroup() override {}		// 툴 캐릭터는 충돌을 쓰지 않는다

	CAnimSpriteComponent*		Get_AnimCom() const { return m_pAnimCom; }

	bool						Is_FacingLeft() const { return m_bFacingLeft; }
	void						Set_FacingLeft(bool bFacingLeft) { m_bFacingLeft = bFacingLeft; }

private:
	CAnimSpriteComponent*		m_pAnimCom{ nullptr };
	bool						m_bFacingLeft{ false };		// 왼쪽을 보면 좌우 반전 (FORMAT.md 1절 공식)

public:
	static CToolCharacter*		Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext);
	virtual Engine::CGameObject*	Clone(void* pArg) override;
	virtual void				Free() override;
};

NS_END
