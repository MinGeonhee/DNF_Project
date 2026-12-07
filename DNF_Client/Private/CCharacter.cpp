#include "CCharacter.h"
#include "pch.h"
#include "CCharacter.h"
#include "CGameManager.h"

USING(Client)
USING(Engine)

CCharacter::CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CContainerObject(pDevice, pContext)
{
}

CCharacter::CCharacter(const CCharacter& Proto)
	: CContainerObject(Proto)
{
}

HRESULT CCharacter::Proto_Initialize()
{
	if (FAILED(__super::Proto_Initialize()))
		return E_FAIL;

	return S_OK;
}

HRESULT CCharacter::Clone_Initialize(void* pArg)
{
	if (FAILED(__super::Clone_Initialize(pArg)))
		return E_FAIL;

	if (FAILED(CCharacter::Ready_Component(pArg)))
		return E_FAIL;

	return S_OK;
}

HRESULT CCharacter::Ready_Component(void* pArg)
{
	/* TODO : Collider 등 캐릭터 본체가 직접 가지는 컴포넌트 */

	return S_OK;
}

void CCharacter::Pre_Update(float DT)
{
	__super::Pre_Update(DT);
}

void CCharacter::Update(float DT)
{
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

CCharacter* CCharacter::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
{
	CCharacter* pInstance = new CCharacter(pDevice, pContext);

	if (FAILED(pInstance->Proto_Initialize()))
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
