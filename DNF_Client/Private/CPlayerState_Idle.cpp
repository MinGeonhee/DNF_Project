#include "pch.h"
#include "CPlayerState_Idle.h"

USING(Client)
USING(Engine)

namespace
{
	constexpr float		EXTRA_IDLE_INTERVAL	= 5.f;		/* 기본 대기를 이만큼 재생하면 섞이는 동작을 한 번 재생 (초) */
	constexpr ULONGLONG	RUN_TAP_INTERVAL	= 300;		/* 이 시간 안에 같은 좌우 키를 다시 누르면 Run (ms) */
}

HRESULT CPlayerState_Idle::Enter(CStateMachine* pMyStateMachine)
{
	m_fIdleTime			= 0.f;
	m_isPlayingExtra	= false;

	if (!Play_Clip(pMyStateMachine, 0))
	{
		MSG_BOX("PlayerState_Idle : Clip is not found");
		return E_FAIL;
	}

	return S_OK;
}

HRESULT CPlayerState_Idle::Update(CStateMachine* pMyStateMachine, float DT)
{
	if (Check_ActionInput(pMyStateMachine)) return S_OK;

	if (Check_RunInput())
	{
		Change_State(pMyStateMachine, CHARACTER_STATE::Run);
		return S_OK;
	}

	const Float2 vInput = Get_MoveInput();
	if (0.f != vInput.x || 0.f != vInput.y)
	{
		Change_State(pMyStateMachine, CHARACTER_STATE::Walk);
		return S_OK;
	}

	/* 섞이는 대기 동작이 없으면 기본 대기만 반복 */
	if (Get_ClipCnt() < 2) return S_OK;

	if (m_isPlayingExtra)
	{
		/* 섞인 동작이 끝나면 기본 대기로 */
		if (Is_ClipEnd(pMyStateMachine))
		{
			m_isPlayingExtra	= false;
			m_fIdleTime			= 0.f;
			Play_Clip(pMyStateMachine, 0, true);
		}
		return S_OK;
	}

	m_fIdleTime += DT;
	if (m_fIdleTime >= EXTRA_IDLE_INTERVAL)
	{
		/* 1번 이후 중 하나를 골라 처음부터 한 번 재생 */
		const uint32 iExtraIndex = 1 + rand() % (Get_ClipCnt() - 1);
		m_isPlayingExtra = Play_Clip(pMyStateMachine, iExtraIndex, true);
		m_fIdleTime = 0.f;
	}

	return S_OK;
}

bool CPlayerState_Idle::Check_RunInput()
{
	/* ponytail: 실제 시각(GetTickCount64)으로 잰다. 게임 시간을 멈추거나 느리게 하는 기능이 생기면 게임 시간으로 바꿀 것 */
	/* ponytail: 걷는 도중에 두 번 누르는 것은 못 잡는다 (Idle에 있을 때 눌린 것만 봄). 필요해지면 판정을 CPlayerState로 올릴 것 */
	for (KEY_TYPE eKey : { KEY_TYPE::LEFT, KEY_TYPE::RIGHT })
	{
		if (!Is_KeyDown(eKey)) continue;

		const ULONGLONG	iNow	= GetTickCount64();
		const bool		isRun	= (eKey == m_eLastTapKey) && (iNow - m_iLastTapTick <= RUN_TAP_INTERVAL);

		m_eLastTapKey	= eKey;
		m_iLastTapTick	= iNow;

		if (isRun) return true;
	}

	return false;
}
