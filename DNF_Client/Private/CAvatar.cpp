#include "pch.h"
#include "CAvatar.h"
#include "CGameManager.h"
#include "CSpriteAnimation.h"
#include "CVIBuffer_Rect.h"
#include "CTexture.h"
#include "CShader.h"

USING(Client)
USING(Engine)

CAvatar::CAvatar(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CPartObject(pDevice,pContext)
	, m_eAvatarType{ CHARACTER_AVATAR_TYPE::END }
	, m_strRenderPass{ "Default" }
	, m_pSpriteAnim{nullptr}
	, m_pVIBuffer{nullptr}
	, m_pShader{nullptr}
	, m_vecLayer{}
{
}

CAvatar::CAvatar(const CAvatar& Proto)
	: CPartObject(Proto)
	, m_eAvatarType{ Proto.m_eAvatarType }
	, m_strRenderPass{ Proto.m_strRenderPass }
	, m_pSpriteAnim{nullptr}
	, m_pVIBuffer{nullptr}
	, m_pShader{nullptr}
	, m_vecLayer{}
{
}

HRESULT CAvatar::Proto_Initialize(void* pProtoArg)
{
	if (FAILED(Super::Proto_Initialize(pProtoArg))) return E_FAIL;

	return S_OK;
}

HRESULT CAvatar::Clone_Initialize(void* pCloneArg)
{
	if(FAILED(Super::Clone_Initialize(pCloneArg))) 
		return E_FAIL;

	CLONE_DESC* pCloneDesc = static_cast<CLONE_DESC*>(pCloneArg);
	NULLPTR_RETURN_EFAIL(pCloneDesc);

	m_eAvatarType	= pCloneDesc->eAvatarType;		/* 아바타 타입 */
	m_pSpriteAnim	= pCloneDesc->pSpriteAnimCom;	/* 애니매이션 재생기 */
	m_strRenderPass = pCloneDesc->strRenderPass;	/* 쉐이더에서 사용할 패스 */

	/* 리소스 준비 */
	if (FAILED(Ready_Resource(pCloneDesc)))
		return E_FAIL;

	/* 컴포넌트 준비 */
	if (FAILED(Ready_Component(pCloneDesc)))
		return E_FAIL;

	return S_OK;
}

HRESULT CAvatar::Ready_Component(const CLONE_DESC* pCloneDesc)
{
	/* VIBuffer_Rect */
	if (FAILED(Add_Component<CVIBuffer_Rect>(GLOBAL, L"Proto_Component_VIBuffer_Rect", L"Com_VIBuffer", nullptr)))
		return E_FAIL;
	m_pVIBuffer = Get_Component<CVIBuffer_Rect>();

	return S_OK;
}

HRESULT CAvatar::Ready_Resource(const CLONE_DESC* pCloneDesc)
{
	/* 사용하는 텍스처별 Layer저장 */
	for (auto [tag, depth] : pCloneDesc->vecAvatarLayerData)
	{
		CTexture* pTexture = static_cast<CTexture*>(m_pGameManager->ResourceManager_Get_Resource(tag, RESOURCE_TYPE::TEXTURE, true));
		NULLPTR_RETURN_EFAIL(pTexture);
		m_vecLayer.push_back({pTexture,depth});
	}

	m_pShader = static_cast<CShader*>(m_pGameManager->ResourceManager_Get_Resource(pCloneDesc->wstrShaderTag, RESOURCE_TYPE::SHADER, true));
	NULLPTR_RETURN_EFAIL(m_pShader);

	return S_OK;
}

void CAvatar::Late_Update(float DT)
{
	Super::Late_Update(DT);

	/* 자기 Transform(크기) x 주인의 월드 */
	SetUp_CombinedWorldMatrix(XMLoadFloat4x4(m_pMasterWorldMatrix));
}

HRESULT CAvatar::Render(FD CCameraObjectBase* pRenderCam)
{
	NULLPTR_RETURN_EFAIL(m_pSpriteAnim);

	if (FAILED(m_pShader->Set_GPU_Transform(m_matCombinedWorld)))	return E_FAIL;

	/* 각 Texture별 렌더링 */
	for (const auto& tLayer : m_vecLayer)
	{
		/* 중간 Texture에서 */

		if (FAILED(m_pShader->Set_GPU_Texture(tLayer.pTexutre->GetShaderResourceView(m_pSpriteAnim->Get_Frame()))))	return E_FAIL;
		if (FAILED(m_pShader->Apply_Pass(m_strRenderPass)))									return E_FAIL;
		if (FAILED(m_pVIBuffer->Bind_Resource()))											return E_FAIL;
		if (FAILED(m_pVIBuffer->Draw()))													return E_FAIL;
	}

	return S_OK;
}

void CAvatar::Add_ColliderGroup()
{
}

CAvatar* CAvatar::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg)
{
	CAvatar* pAvatar = new CAvatar(pDevice, pContext);

	if (FAILED(pAvatar->Proto_Initialize(pProtoArg)))
	{
		MSG_BOX("Avatar 프로토 타입 생성 실패");
		Safe_Release(pAvatar);
		return nullptr;
	}

	return pAvatar;
}

CGameObject* CAvatar::Clone(void* pArg)
{
	CAvatar* pAvatar = new CAvatar(*this);

	if (FAILED(pAvatar->Clone_Initialize(pArg)))
	{
		MSG_BOX("Avatar 클론 타입 생성 실패");
		Safe_Release(pAvatar);
		return nullptr;
	}

	return pAvatar;
}

void CAvatar::Free()
{
	Super::Free();

	for (auto& tLayer : m_vecLayer) Safe_Release(tLayer.pTexutre);
	Safe_Release(m_pShader);
}
