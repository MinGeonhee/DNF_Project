#include "pch.h"
#include "CCharacter.h"
#include "CGameManager.h"
#include "CAvatar.h"

USING(Client)
USING(Engine)

namespace
{
	constexpr float		SPRITE_SIZE = 500.f;	/* 아바타 그림은 전부 500 x 500 캔버스 */
}

CCharacter::CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CContainerObject(pDevice, pContext)
	, m_eCharacterType{CHARACTER_TYPE::END}
	, m_ePlayerClass{PLAYER_CLASS::END}
	, m_ePlayerJob{PLAYER_JOB::END}
	, m_pSpriteAnimCom{nullptr}
{
}

CCharacter::CCharacter(const CCharacter& Proto)
	: CContainerObject(Proto)
	, m_vecNeedAvatarType(Proto.m_vecNeedAvatarType)
	, m_eCharacterType{ Proto.m_eCharacterType }
	, m_ePlayerClass{ Proto.m_ePlayerClass }
	, m_ePlayerJob{ Proto.m_ePlayerJob }
	, m_pSpriteAnimCom{nullptr}
{
}

HRESULT CCharacter::Proto_Initialize(void* pProtoArg)
{
	if (FAILED(Super::Proto_Initialize(pProtoArg)))
		return E_FAIL;

	/* 프로토 인자가 없으면 아바타 부위 없이 만들어짐 */
	if (PROTO_DESC* pProtoDesc = static_cast<PROTO_DESC*>(pProtoArg))
		m_vecNeedAvatarType = pProtoDesc->vecNeedAvatarType;

	return S_OK;
}

HRESULT CCharacter::Clone_Initialize(void* pArg)
{
	if (FAILED(__super::Clone_Initialize(pArg)))
		return E_FAIL;

	CLONE_DESC* pCloneDesc = static_cast<CLONE_DESC*>(pArg);
	NULLPTR_RETURN_EFAIL(pCloneDesc);

	m_eCharacterType	= pCloneDesc->eCharacterType;
	m_ePlayerClass		= pCloneDesc->ePlayerClass;
	m_ePlayerJob		= pCloneDesc->ePlayerJob;

	/* 재생기를 먼저 만들어야 파츠에 넘겨줄 수 있음 */
	if (FAILED(CCharacter::Ready_Component(pCloneDesc)))
		return E_FAIL;

	if (FAILED(CCharacter::Ready_PartObject(pCloneDesc)))
		return E_FAIL;

	return S_OK;
}

HRESULT CCharacter::Ready_Component(const CLONE_DESC* pCloneDesc)
{
	/* 재생기. 클립 표는 프로토타입 것을 같이 읽음 */
	CSpriteAnimation::CLONE_DESC tSpriteAnimDesc{  };
	if (FAILED(Add_Component<CSpriteAnimation>(GLOBAL, L"Proto_Component_SpriteAnim", L"Com_SpriteAnim", &tSpriteAnimDesc)))
		return E_FAIL;
	m_pSpriteAnimCom = Get_Component<CSpriteAnimation>();

	return S_OK;
}

HRESULT CCharacter::Ready_PartObject(const CLONE_DESC* pCloneDesc)
{
	NULLPTR_RETURN_EFAIL(pCloneDesc);

	/* 이 직업이 쓰는 부위 중, 지금 입고 있는 것만 파츠로 만듦 */
	for (CHARACTER_AVATAR_TYPE eType : m_vecNeedAvatarType)
	{
		auto iter = pCloneDesc->mapAvatarLayerData.find(eType);
		if (iter == pCloneDesc->mapAvatarLayerData.end()) continue;

		CAvatar::CLONE_DESC tAvatarDesc{};
		tAvatarDesc.PartObjectDesc_pContainerObject = this;
		tAvatarDesc.tScale			= { SPRITE_SIZE, SPRITE_SIZE, 1.f };
		tAvatarDesc.eAvatarType		= eType;
		tAvatarDesc.vecAvatarLayerData	= iter->second;
		tAvatarDesc.pSpriteAnimCom	= m_pSpriteAnimCom;

		CPartObject* pPart{ nullptr };
		if (FAILED(Add_PartObject(GLOBAL, L"Proto_GameObject_Avatar", L"Part_Avatar_" + to_wstring(Cast_Uint(eType)), &tAvatarDesc, &pPart)))
			return E_FAIL;
		Safe_Release(pPart);	/* 파츠는 컨테이너의 map이 들고 있음. 여기서 받은 것은 바로 놓음 */
	}

	return S_OK;
}

void CCharacter::Pre_Update(float DT)
{
	__super::Pre_Update(DT);
}

void CCharacter::Update(float DT)
{
	/* 재생기를 먼저 넘겨야 파츠들이 이번 프레임 번호를 봄 */
	m_pSpriteAnimCom->Update(DT);

	__super::Update(DT);
}

void CCharacter::Late_Update(float DT)
{
	__super::Late_Update(DT);
}

HRESULT CCharacter::Add_RenderGroup()
{
	/* CContainerObject::Add_RenderGroup은 본문이 주석이라 여기서 직접 등록. 파츠는 이 객체의 Render에서 같이 그려짐 */
	return m_pGameManager->RenderManager_Add_RenderGroup(RENDER_GROUP::NONLIGHT, this);
}

HRESULT CCharacter::Render(FD CCameraObjectBase* pRenderCam)
{
	/* TODO : 지금은 파츠를 map 순서(이름순)대로 그림. 레이어별 그리기 순서 정렬은 장비 파츠를 만들 때 여기에 */
	return __super::Render(pRenderCam);
}

void CCharacter::Add_ColliderGroup()
{
	/* TODO : Collider를 붙이면 COLLIDER_GROUP_ID::Player 그룹에 등록 */
}

bool CCharacter::Play_Clip(const wstring& wstrName)
{
	return m_pSpriteAnimCom->Play_Clip(wstrName);
}

CCharacter* CCharacter::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg)
{
	CCharacter* pInstance = new CCharacter(pDevice, pContext);

	if (FAILED(pInstance->Proto_Initialize(pProtoArg)))
	{
		MSG_BOX("CCharacter is failed to Create");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

CGameObject* CCharacter::Clone(void* pArg)
{
	CCharacter* pInstance = new CCharacter(*this);

	if (FAILED(pInstance->Clone_Initialize(pArg)))
	{
		MSG_BOX("CCharacter is failed to Clone");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

void CCharacter::Free()
{
	__super::Free();

}
