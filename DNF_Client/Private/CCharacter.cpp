#include "pch.h"
#include "CCharacter.h"
#include "CGameManager.h"
#include "CTransform.h"
#include "CSpriteSheet.h"
#include "CVIBuffer_Rect.h"
#include "CTexture.h"
#include "CShader.h"

USING(Client)
USING(Engine)

namespace
{
	const wchar_t*	SHADER_TAG	= L"Shader_Sprite";
	const char*		RENDER_PASS	= "Default";
}

CCharacter::CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CGameObject(pDevice, pContext)
	, m_eCharacterType{CHARACTER_TYPE::END}
	, m_ePlayerClass{PLAYER_CLASS::END}
	, m_ePlayerJob{PLAYER_JOB::END}
	, m_pSpriteAnimCom{nullptr}
	, m_pShader{nullptr}
	, m_pVIBuffer{nullptr}
{
}

CCharacter::CCharacter(const CCharacter& Proto)
	: CGameObject(Proto)
	, m_vecNeedAvatarType(Proto.m_vecNeedAvatarType)
	, m_eCharacterType{ Proto.m_eCharacterType }
	, m_ePlayerClass{ Proto.m_ePlayerClass }
	, m_ePlayerJob{ Proto.m_ePlayerJob }
	, m_pSpriteAnimCom{nullptr}
	, m_pShader{nullptr}
	, m_pVIBuffer{nullptr}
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
	/* Transform은 여기서 붙음. 크기는 1로 둘 것 : 조각의 픽셀 크기는 CSpriteSheet::Get_FrameWorld가 곱함 */
	if (FAILED(__super::Clone_Initialize(pArg)))
		return E_FAIL;

	CLONE_DESC* pCloneDesc = static_cast<CLONE_DESC*>(pArg);
	NULLPTR_RETURN_EFAIL(pCloneDesc);

	m_eCharacterType	= pCloneDesc->eCharacterType;
	m_ePlayerClass		= pCloneDesc->ePlayerClass;
	m_ePlayerJob		= pCloneDesc->ePlayerJob;

	if (FAILED(CCharacter::Ready_Component(pCloneDesc)))
		return E_FAIL;

	if (FAILED(CCharacter::Ready_AvatarLayer(pCloneDesc)))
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

	/* 모든 레이어가 같이 쓰는 사각형과 셰이더 */
	if (FAILED(Add_Component<CVIBuffer_Rect>(GLOBAL, L"Proto_Component_VIBuffer_Rect", L"Com_VIBuffer", nullptr)))
		return E_FAIL;
	m_pVIBuffer = Get_Component<CVIBuffer_Rect>();

	m_pShader = static_cast<CShader*>(m_pGameManager->ResourceManager_Get_Resource(SHADER_TAG, RESOURCE_TYPE::SHADER, true));
	NULLPTR_RETURN_EFAIL(m_pShader);

	return S_OK;
}

HRESULT CCharacter::Ready_AvatarLayer(const CLONE_DESC* pCloneDesc)
{
	NULLPTR_RETURN_EFAIL(pCloneDesc);

	/* 이 직업이 쓰는 부위 중, 지금 입고 있는 것만 레이어로 붙임 */
	for (CHARACTER_AVATAR_TYPE eType : m_vecNeedAvatarType)
	{
		auto iter = pCloneDesc->mapAvatarLayerData.find(eType);
		if (iter == pCloneDesc->mapAvatarLayerData.end()) continue;

		for (const auto& [wstrProtoName, iDepth] : iter->second)
		{
			/* 같은 타입을 여러 개 붙이므로 이름만 다르게. 붙인 순서 = Get_Component의 Index */
			const uint32 iIndex = Cast_Uint(m_vecLayer.size());
			if (FAILED(Add_Component<CSpriteSheet>(GLOBAL, wstrProtoName, L"Com_SpriteSheet_" + to_wstring(iIndex), nullptr)))
				return E_FAIL;

			m_vecLayer.push_back({ Get_Component<CSpriteSheet>(iIndex), iDepth, eType });
		}
	}

	/* 깊이가 작은 것부터 그려야 뒤에 깔림. 깊이가 같으면 넣은 순서 유지 */
	std::stable_sort(m_vecLayer.begin(), m_vecLayer.end(),
		[](const LAYER& tA, const LAYER& tB) { return tA.iDepth < tB.iDepth; });

	return S_OK;
}

void CCharacter::Update(float DT)
{
	/* 재생기를 먼저 넘겨야 Render가 이번 프레임 번호를 봄 */
	m_pSpriteAnimCom->Update(DT);

	__super::Update(DT);
}

HRESULT CCharacter::Add_RenderGroup()
{
	return m_pGameManager->RenderManager_Add_RenderGroup(RENDER_GROUP::NONLIGHT, this);
}

HRESULT CCharacter::Render(FD CCameraObjectBase* pRenderCam)
{
	const uint32	iFrame		= m_pSpriteAnimCom->Get_Frame();
	const Float4x4&	matWorld	= Get_Component<CTransform>()->Get_matWorld();

	for (const LAYER& tLayer : m_vecLayer)
	{
		/* 빈 프레임 : 이 레이어는 이번에 그리지 않음 */
		const SPRITE_FRAME* pFrame = tLayer.pSheet->Get_Frame(iFrame);
		if (nullptr == pFrame) continue;

		if (FAILED(m_pShader->Set_GPU_Transform(tLayer.pSheet->Get_FrameWorld(*pFrame, matWorld))))						return E_FAIL;
		if (FAILED(m_pShader->Set_GPU_ConstantBuffer("g_SpriteBuffer", &pFrame->vUVRect, sizeof(Float4))))				return E_FAIL;
		if (FAILED(m_pShader->Set_GPU_Texture(tLayer.pSheet->Get_Texture()->GetShaderResourceView(pFrame->iSheet))))	return E_FAIL;
		if (FAILED(m_pShader->Apply_Pass(RENDER_PASS)))																	return E_FAIL;
		if (FAILED(m_pVIBuffer->Bind_Resource()))																		return E_FAIL;
		if (FAILED(m_pVIBuffer->Draw()))																				return E_FAIL;
	}

	return S_OK;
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

	/* 레이어의 시트는 컴포넌트라 __super::Free가 놓음. 셰이더만 복사본을 받았으므로 직접 놓음 */
	Safe_Release(m_pShader);
}
