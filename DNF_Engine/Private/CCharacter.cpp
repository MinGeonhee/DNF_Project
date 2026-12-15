#include "CCharacter.h"
#include "CGameManager.h"
#include "CTransform.h"
#include "CAvatarParts.h"
#include "CSpriteSheet.h"
#include "CVIBuffer_Rect.h"
#include "CTexture.h"
#include "CShader.h"
#include "CStateMachine.h"
#include "CAction.h"
#include "CMovement.h"

namespace
{
	const wchar_t*	SHADER_TAG	= L"Shader_Sprite";
	const char*		RENDER_PASS	= "Default";
}

CCharacter::CCharacter(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CGameObject(pDevice, pContext)
	, m_eCharacterType{CHARACTER_TYPE::END}
	, m_pSpriteAnimCom{nullptr}
	, m_pAvatarCom{nullptr}
	, m_pMovementCom{nullptr}
	, m_pStateMachineCom{nullptr}
	, m_pShader{nullptr}
	, m_pVIBuffer{nullptr}
{
}

CCharacter::CCharacter(const CCharacter& Proto)
	: CGameObject(Proto)
	, m_eCharacterType{ Proto.m_eCharacterType }
	, m_wstrAvatarProtoTag{ Proto.m_wstrAvatarProtoTag }
	, m_pSpriteAnimCom{nullptr}
	, m_pAvatarCom{nullptr}
	, m_pMovementCom{nullptr}
	, m_pStateMachineCom{nullptr}
	, m_pShader{nullptr}
	, m_pVIBuffer{nullptr}
{
}

HRESULT CCharacter::Proto_Initialize(void* pProtoArg)
{
	if (FAILED(Super::Proto_Initialize(pProtoArg)))
		return E_FAIL;

	PROTO_DESC* pProtoDesc = static_cast<PROTO_DESC*>(pProtoArg);
	NULLPTR_RETURN_EFAIL(pProtoDesc);

	m_wstrAvatarProtoTag = pProtoDesc->wstrAvatarProtoTag;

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

	if (FAILED(CCharacter::Ready_Component()))
		return E_FAIL;

	if (FAILED(CCharacter::Ready_Avatar()))
		return E_FAIL;

	/* 재생기가 붙은 뒤에 : State가 Enter에서 클립을 재생함 */
	if (FAILED(CCharacter::Ready_StateMachine(pCloneDesc)))
		return E_FAIL;

	return S_OK;
}

HRESULT CCharacter::Ready_Component()
{
	/* 재생기. 클립 표는 프로토타입 것을 같이 읽음 */
	CSpriteAnimation::CLONE_DESC tSpriteAnimDesc{  };
	if (FAILED(Add_Component<CSpriteAnimation>(GLOBAL, L"Proto_Component_SpriteAnim", L"Com_SpriteAnim", &tSpriteAnimDesc)))
		return E_FAIL;
	m_pSpriteAnimCom = Get_Component<CSpriteAnimation>();

	/* 움직임 */
	if (FAILED(Add_Component<CMovement>(GLOBAL, CMovement::PROTO_TAG, L"Com_Movement", nullptr)))
		return E_FAIL;
	m_pMovementCom = Get_Component<CMovement>();

	/* 모든 레이어가 같이 쓰는 사각형과 셰이더 */
	if (FAILED(Add_Component<CVIBuffer_Rect>(GLOBAL, L"Proto_Component_VIBuffer_Rect", L"Com_VIBuffer", nullptr)))
		return E_FAIL;
	m_pVIBuffer = Get_Component<CVIBuffer_Rect>();

	/* 원본을 같이 씀 (AddRef). CShader 복사본은 Device, Context가 비어 있어 Apply_Pass에서 죽음 */
	m_pShader = m_pGameManager->ResourceManager_Get_Resource<CShader>(SHADER_TAG, false);
	NULLPTR_RETURN_EFAIL(m_pShader);

	return S_OK;
}

HRESULT CCharacter::Ready_Avatar()
{
	/* 아바타 컴포넌트는 하나. 기본으로 입는 아바타와 피벗은 이 캐릭터의 CAvatar 프로토타입이 가짐 */
	if (FAILED(Add_Component<CAvatar>(GLOBAL, m_wstrAvatarProtoTag, L"Com_Avatar", nullptr)))
		return E_FAIL;
	m_pAvatarCom = Get_Component<CAvatar>();

	return S_OK;
}

HRESULT CCharacter::Ready_StateMachine(const CLONE_DESC* pCloneDesc)
{
	NULLPTR_RETURN_EFAIL(pCloneDesc);

	/* Tag가 없으면 머신 없이 동작 */
	if (pCloneDesc->wstrStateMachineProtoTag.empty()) return S_OK;

	CStateMachine::CLONE_DESC tStateMachineDesc{ pCloneDesc->iStartState };
	if (FAILED(Add_Component<CStateMachine>(GLOBAL, pCloneDesc->wstrStateMachineProtoTag, L"Com_StateMachine", &tStateMachineDesc)))
		return E_FAIL;
	m_pStateMachineCom = Get_Component<CStateMachine>();

	return S_OK;
}

void CCharacter::Pre_Update(float DT)
{
	/* State 전환은 여기서 처리됨 (Exit -> Enter) */
	if (m_pStateMachineCom) m_pStateMachineCom->Pre_Update(DT);

	__super::Pre_Update(DT);
}

void CCharacter::Update(float DT)
{
	/* State가 먼저 : 이번 프레임에 바꾼 클립이 아래 재생기에 바로 반영됨 */
	if (m_pStateMachineCom) m_pStateMachineCom->Update(DT);

	/* State가 정한 속도로 움직임 */
	m_pMovementCom->Update(DT);

	/* 재생기를 먼저 넘겨야 Render가 이번 프레임 번호를 봄 */
	m_pSpriteAnimCom->Update(DT);

	__super::Update(DT);
}

void CCharacter::Late_Update(float DT)
{
	if (m_pStateMachineCom) m_pStateMachineCom->Late_Update(DT);

	__super::Late_Update(DT);
}

HRESULT CCharacter::Add_RenderGroup()
{
	return m_pGameManager->RenderManager_Add_RenderGroup(RENDER_GROUP::NONLIGHT, this);
}

HRESULT CCharacter::Render(FD CCameraObjectBase* pRenderCam)
{
	const uint32	iFrame		= m_pSpriteAnimCom->Get_Frame();
	/* 뜬 높이는 그릴 때만 위로 올림 (Transform의 위치는 바닥 위치 그대로) */
	Float4x4		matWorld	= Get_Component<CTransform>()->Get_matWorld();
	matWorld._42 += m_pMovementCom->Get_Height();
	const Float2&	vCharPivot	= m_pAvatarCom->Get_Pivot();

	for (const CAvatarParts* pParts : m_pAvatarCom->Get_DrawParts())
	{
		/* 빈 프레임 : 이 레이어는 이번에 그리지 않음 */
		const CSpriteSheet* pSheet = pParts->Get_Sheet();
		const SPRITE_FRAME* pFrame = pSheet->Get_Frame(iFrame);
		if (nullptr == pFrame) continue;

		/* 이 파츠의 기준점 = 캐릭터 피벗 + 파츠 보정 (캔버스 픽셀) */
		const Float2&	vOffset	= pParts->Get_PivotOffset();
		const Float2	vPivot	= Float2(vCharPivot.x + vOffset.x, vCharPivot.y + vOffset.y);

		if (FAILED(m_pShader->Set_GPU_Transform(pSheet->Get_FrameWorld(*pFrame, matWorld, vPivot))))				return E_FAIL;
		if (FAILED(m_pShader->Set_GPU_ConstantBuffer("g_SpriteBuffer", &pFrame->vUVRect, sizeof(Float4))))				return E_FAIL;
		if (FAILED(m_pShader->Set_GPU_Texture(pSheet->Get_Texture()->GetShaderResourceView(pFrame->iSheet))))	return E_FAIL;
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

bool CCharacter::Play_Clip(const wstring& wstrClipName, const wstring& wstrActionName, bool isRestart)
{
	if (!m_pSpriteAnimCom->Play_Clip(wstrClipName, isRestart)) return false;

	/* 재생기는 Action을 모름 : 여기서 Action의 값을 꺼내 숫자로 넘김 */
	if (wstrActionName.empty())
		return m_pSpriteAnimCom->Set_PlaySpeed(1.f);

	/* isCopy = false : AddRef 된 원본을 받으므로 쓰고 나서 Release */
	CAction* pAction = CGameManager::GetInstance()->ResourceManager_Get_Resource<CAction>(wstrActionName, false);
	if (nullptr == pAction) return false;

	const bool isApplied = m_pSpriteAnimCom->Set_PlaySpeed(pAction->Get_SpeedRate(), pAction->Get_FrameMs());
	Safe_Release(pAction);

	return isApplied;
}

bool CCharacter::Is_ClipPlaying() const
{
	return m_pSpriteAnimCom->Is_Playing();
}

void CCharacter::Move(const Float2& vVelocity)
{
	CTransform* pTransform = Get_Component<CTransform>();

	/* 좌우 반전 : 왼쪽으로 가면 RIGHT 축을 -X로 뒤집음. 조각들이 피벗을 기준으로 거울처럼 뒤집혀 그려짐 (셰이더는 NONCULL) */
	/* 원본 그림은 오른쪽을 봄. 크기는 1이라는 전제 (Clone_Initialize 주석). 가만히 있으면(x == 0) 보던 방향 유지 */
	if (vVelocity.x != 0.f)
		pTransform->Set_State(STATE::RIGHT, XMVectorSet(vVelocity.x < 0.f ? -1.f : 1.f, 0.f, 0.f, 0.f));

	m_pMovementCom->Set_Velocity(vVelocity);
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

	/* 아바타는 컴포넌트라 __super::Free가 놓고, 시트는 아바타가 놓음. 셰이더는 AddRef 해서 받았으므로 직접 놓음 */
	Safe_Release(m_pShader);
}
