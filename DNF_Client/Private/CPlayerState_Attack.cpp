#include "pch.h"
#include "CPlayerState_Attack.h"

USING(Client)
USING(Engine)

HRESULT CPlayerState_Attack::Enter(CStateMachine* pMyStateMachine)
{
	m_iStep			= 0;
	m_isNextInput	= false;

	/* 클립이 하나도 없으면 재생에 실패함 */
	if (!Play_Clip(pMyStateMachine, m_iStep, true))
	{
		MSG_BOX("PlayerState_Attack : Clip is needed (1 or more)");
		return E_FAIL;
	}

	return S_OK;
}

HRESULT CPlayerState_Attack::Update(CStateMachine* pMyStateMachine, float DT)
{
	/* ponytail: 타 도중 아무 때나 누른 X를 기억했다가 클립이 끝나야 다음 타로 넘어간다 */
	/* 입력을 받는 구간, 중간에 끊고 넘어가는 프레임이 필요해지면 Action에 구간을 넣어 읽을 것 */
	if (Is_KeyDown(KEY_TYPE::X))
		m_isNextInput = true;

	if (!Is_ClipEnd(pMyStateMachine))
		return S_OK;

	if (m_isNextInput && m_iStep + 1 < Get_ClipCnt())
	{
		++m_iStep;
		m_isNextInput = false;
		Play_Clip(pMyStateMachine, m_iStep, true);
	}
	else
		Change_State(pMyStateMachine, CHARACTER_STATE::Idle);

	return S_OK;
}
