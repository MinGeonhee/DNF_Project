#include "pch.h"
#include "CRemotePlayer.h"
#include "CGameManager.h"
#include "CTransform.h"
#include "CMovement.h"
#include "Packet.h"
#include "PlayerClipTable.h"
#include "RoomView.h"

USING(Client)
USING(Engine)

namespace
{
	/* 받은 위치를 따라가는 빠르기. 클수록 바로 붙음 (1초에 남은 거리의 이만큼 비율이 줄어듦, 지수) */
	constexpr float	FOLLOW_RATE		= 15.f;
	/* 이보다 멀리 떨어지면 보간 없이 바로 옮김 (순간이동, 처음 위치) */
	constexpr float	SNAP_DISTANCE	= 300.f;
	/* 아직 값을 받지 못한 이름에 돌려받을 값 */
	constexpr float	NO_VALUE		= -1.e9f;
}

CRemotePlayer::CRemotePlayer(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext)
	: CCharacter(pDevice, pContext)
{
}

CRemotePlayer::CRemotePlayer(const CRemotePlayer& Proto)
	: CCharacter(Proto)
{
}

HRESULT CRemotePlayer::Clone_Initialize(void* pArg)
{
	CLONE_DESC* pDesc = static_cast<CLONE_DESC*>(pArg);
	NULLPTR_RETURN_EFAIL(pDesc);

	/* 상태 머신 없이 만듦 : 클립은 Sync_Anim이 직접 재생 */
	pDesc->wstrStateMachineProtoTag.clear();
	if (FAILED(Super::Clone_Initialize(pArg)))
		return E_FAIL;

	m_iOwnerKey = pDesc->iOwnerKey;

	/* 높이는 받은 값을 그대로 씀 : 중력으로 떨어뜨리지 않음 */
	m_pMovementCom->Set_UseGravity(false);

	/* 화면 밖 판정(컬링)은 끔 : 위치를 받기 전 기본 위치 때문에 빠지지 않게 */
	Set_IsRenderCulling(false);

	return S_OK;
}

void CRemotePlayer::Update(float DT)
{
	Sync_Transform(DT);
	Sync_Anim();

	/* 재생기, 움직임(속도 0) 진행 */
	Super::Update(DT);
}

void CRemotePlayer::Sync_Transform(float DT)
{
	CGameManager* pGameManager = CGameManager::GetInstance();

	const float fX = pGameManager->Net_Get<float>(m_iOwnerKey, Proto::VarName::POS_X, NO_VALUE);
	const float fY = pGameManager->Net_Get<float>(m_iOwnerKey, Proto::VarName::POS_Y, NO_VALUE);
	if (fX == NO_VALUE || fY == NO_VALUE) return;

	const Shared::VEC2	vTarget{ fX, fY };
	const float			fTargetHeight = pGameManager->Net_Get<float>(m_iOwnerKey, Proto::VarName::POS_Z, 0.f);

	const Shared::VEC2	vDiff = vTarget - m_vShownPos;
	if (!m_isPlaced || vDiff.Dot(vDiff) > SNAP_DISTANCE * SNAP_DISTANCE)
	{
		m_vShownPos		= vTarget;
		m_fShownHeight	= fTargetHeight;
		m_isPlaced		= true;
	}
	else
	{
		const float fT = 1.f - std::exp(-FOLLOW_RATE * DT);
		m_vShownPos		+= vDiff * fT;
		m_fShownHeight	+= (fTargetHeight - m_fShownHeight) * fT;
	}

	CTransform* pTransform = Get_Component<CTransform>();
	const Float2 vEngine = RoomView::To_Engine(m_vShownPos);
	pTransform->Set_State(STATE::POSITION, XMVectorSet(vEngine.x, vEngine.y, RoomView::Depth_Z(m_vShownPos.fY), 1.f));

	/* 좌우 반전 : CCharacter::Move와 같은 방식 (RIGHT 축을 -X로) */
	const bool isLeft = pGameManager->Net_Get<bool>(m_iOwnerKey, Proto::VarName::FLIP, false);
	pTransform->Set_State(STATE::RIGHT, XMVectorSet(isLeft ? -1.f : 1.f, 0.f, 0.f, 0.f));

	m_pMovementCom->Set_Height(m_fShownHeight);
}

void CRemotePlayer::Sync_Anim()
{
	const uint32_t iAnim = CGameManager::GetInstance()->Net_Get<uint32_t>(m_iOwnerKey, Proto::VarName::ANIM, UINT32_MAX);
	if (iAnim == UINT32_MAX || iAnim == m_iLastAnim) return;
	m_iLastAnim = iAnim;

	const auto&		vecClipPlays	= Get_PlayerClipPlays(static_cast<CHARACTER_STATE>(Proto::VarName::Anim_State(iAnim)));
	const uint32_t	iClip			= Proto::VarName::Anim_Clip(iAnim);
	if (iClip >= vecClipPlays.size()) return;

	Play_Clip(vecClipPlays[iClip].wstrClipName, vecClipPlays[iClip].wstrActionName, true);
}

CRemotePlayer* CRemotePlayer::Create(ComPtr<Device> pDevice, ComPtr<DeviceContext> pContext, void* pProtoArg)
{
	CRemotePlayer* pInstance = new CRemotePlayer(pDevice, pContext);

	if (FAILED(pInstance->Proto_Initialize(pProtoArg)))
	{
		MSG_BOX("CRemotePlayer::Create Failed, Proto_Initialize failed");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}

CGameObject* CRemotePlayer::Clone(void* pArg)
{
	CRemotePlayer* pInstance = new CRemotePlayer(*this);

	if (FAILED(pInstance->Clone_Initialize(pArg)))
	{
		MSG_BOX("CRemotePlayer::Clone Failed, Clone_Initialize failed");
		Safe_Release(pInstance);
		return nullptr;
	}

	return pInstance;
}
