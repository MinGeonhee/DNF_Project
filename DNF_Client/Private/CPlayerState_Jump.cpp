#include "pch.h"
#include "CPlayerState_Jump.h"
#include "CCharacter.h"
#include "CMovement.h"

USING(Client)
USING(Engine)

HRESULT CPlayerState_Jump::Enter(CStateMachine* pMyStateMachine)
{
	/* 단계마다 클립이 하나씩 있어야 함 */
	if (Get_ClipCnt() < Cast_Uint(PHASE::END))
	{
		MSG_BOX("PlayerState_Jump : 4 Clips are needed (Ready, Rise, Fall, Land)");
		return E_FAIL;
	}

	Change_Phase(pMyStateMachine, PHASE::Ready);

	return S_OK;
}

HRESULT CPlayerState_Jump::Update(CStateMachine* pMyStateMachine, float DT)
{
	CCharacter* pCharacter = Get_Character(pMyStateMachine);
	NULLPTR_RETURN_EFAIL(pCharacter);

	CMovement* pMovement = pCharacter->Get_Movement();

	switch (m_ePhase)
	{
	case PHASE::Ready:
		/* 준비 동작이 끝나면 뜀 */
		if (Is_ClipEnd(pMyStateMachine))
		{
			pMovement->Launch(JUMP_SPEED);
			Change_Phase(pMyStateMachine, PHASE::Rise);
		}
		return S_OK;

	case PHASE::Rise:
		/* 올라가는 속도가 0 이하가 되는 프레임 = 떨어지기 시작 */
		if (pMovement->Get_HeightSpeed() <= 0.f)
			Change_Phase(pMyStateMachine, PHASE::Fall);
		break;

	case PHASE::Fall:
		/* 높이와 중력은 CMovement가 계산함 */
		if (!pMovement->Is_InAir())
		{
			Change_Phase(pMyStateMachine, PHASE::Land);
			return S_OK;
		}
		break;

	case PHASE::Land:
		if (Is_ClipEnd(pMyStateMachine))
			Change_State(pMyStateMachine, CHARACTER_STATE::Idle);
		return S_OK;
	}

	/* 공중(상승, 하강)에서만 방향키로 움직임. 키를 떼면 그 자리에서 떨어짐 (공중은 속도가 유지되므로 0을 넣어 멈춤) */
	/* ponytail: 달리다 뛰어도 걷는 속도로 움직인다. 직전 State를 알 방법이 생기면 달리기 속도를 이어받게 할 것 */
	const Float2 vInput = Get_MoveInput();
	pCharacter->Move(Float2(vInput.x * WALK_SPEED * s_fSpeedRatio, vInput.y * DEPTH_SPEED * s_fSpeedRatio));

	return S_OK;
}

void CPlayerState_Jump::Change_Phase(CStateMachine* pMyStateMachine, PHASE ePhase)
{
	m_ePhase = ePhase;
	Play_Clip(pMyStateMachine, Cast_Uint(ePhase), true);
}
