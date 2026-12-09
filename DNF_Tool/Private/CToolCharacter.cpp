#include "pch.h"
#include "CToolCharacter.h"

#include "CGameManager.h"
#include "CTransform.h"
#include "CAnimSpriteComponent.h"
#include "CToolSpriteRenderer.h"

USING(Tool)

namespace
{
	constexpr const wchar_t*	COM_ANIM_SPRITE = L"Com_AnimSprite";

	// 원형 등록. 이미 있는 키면 엔진이 받지 않으므로 넘긴 원형을 여기서 해제한다
	HRESULT Add_GlobalPrototype(Engine::CGameManager* pGameManager, PROTOTYPE_TYPE eType, const wchar_t* pKey, CBase* pPrototype)
	{
		NULLPTR_RETURN_EFAIL(pPrototype);
		if (FAILED(pGameManager->PrototypeManager_Add_Prototype_InGlobal(eType, pKey, pPrototype)))
		{
			Safe_Release(pPrototype);
			return E_FAIL;
		}
		return S_OK;
	}
}

CToolCharacter::CToolCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CGameObject(pDevice, pContext)
{
}

CToolCharacter::CToolCharacter(const CToolCharacter& Prototype)
	: CGameObject(Prototype)
	, m_bFacingLeft(Prototype.m_bFacingLeft)
{
}

HRESULT CToolCharacter::Clone_Initialize(void* pArg)
{
	// 엔진 쪽: 이름·Transform (pArg는 GameObject_Desc)
	if (FAILED(__super::Clone_Initialize(pArg)))
		return E_FAIL;

	if (FAILED(Add_Component<CAnimSpriteComponent>(GLOBAL, CAnimSpriteComponent::PROTO_KEY, COM_ANIM_SPRITE, nullptr)))
		return E_FAIL;
	m_pAnimCom = Get_Component<CAnimSpriteComponent>();	// 소유는 컴포넌트 목록 (참조를 올리지 않는다)

	return S_OK;
}

HRESULT CToolCharacter::Register_Prototypes(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, Engine::CGameManager* pGameManager)
{
	NULLPTR_RETURN_EFAIL(pGameManager);

	if (FAILED(Add_GlobalPrototype(pGameManager, PROTOTYPE_TYPE::COMPONENT, CAnimSpriteComponent::PROTO_KEY, CAnimSpriteComponent::Create(pDevice, pContext))))
		return E_FAIL;
	if (FAILED(Add_GlobalPrototype(pGameManager, PROTOTYPE_TYPE::GAMEOBJECT, PROTO_KEY, CToolCharacter::Create(pDevice, pContext))))
		return E_FAIL;

	return S_OK;
}

CToolCharacter* CToolCharacter::Spawn(Engine::CGameManager* pGameManager, const wstring& wstrName)
{
	NULLPTR_RETURN_NULLPTR(pGameManager);

	GameObject_Desc tDesc{};
	tDesc.GameObect_Desc_strGameObjectName = wstrName;	// 위치는 기본값 (0, 0, 0)

	return static_cast<CToolCharacter*>(pGameManager->PrototypeManager_Clone_Prototype_InGlobal(PROTOTYPE_TYPE::GAMEOBJECT, PROTO_KEY, &tDesc));
}

void CToolCharacter::Update(float fTimeDelta)
{
	m_pAnimCom->Update(fTimeDelta);
}

void CToolCharacter::Render_Sprite(CToolSpriteRenderer& tRenderer) const
{
	// 화면 피벗 = (x, y - z): 높이(점프)만큼 위로 그린다
	const Float4 vPosition = Get_Component<CTransform>()->Get_State_ToStore(STATE::POSITION);
	const float fPivotX = vPosition.x;
	const float fPivotY = vPosition.y - vPosition.z;

	// 파츠 레이어를 순서대로 겹쳐 그린다
	std::vector<TOOL_SPRITE_DRAW> vecDraws;
	m_pAnimCom->Build_DrawCmds(fPivotX, fPivotY, m_bFacingLeft, vecDraws);
	for (const TOOL_SPRITE_DRAW& tDraw : vecDraws)
		tRenderer.Draw_Sprite(tDraw);
}

CToolCharacter* CToolCharacter::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CToolCharacter* pInstance = new CToolCharacter(pDevice, pContext);
	if (FAILED(pInstance->Proto_Initialize(nullptr)))
	{
		Safe_Release(pInstance);
		return nullptr;
	}
	return pInstance;
}

Engine::CGameObject* CToolCharacter::Clone(void* pArg)
{
	CToolCharacter* pInstance = new CToolCharacter(*this);
	if (FAILED(pInstance->Clone_Initialize(pArg)))
	{
		Safe_Release(pInstance);
		return nullptr;
	}
	return pInstance;
}

void CToolCharacter::Free()
{
	__super::Free();	// 컴포넌트 목록, Transform 해제 (m_pAnimCom도 여기서 해제된다)
}
