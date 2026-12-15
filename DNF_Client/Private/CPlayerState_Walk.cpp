#include "pch.h"
#include "CPlayerState_Walk.h"
#include "CCharacter.h"

USING(Client)
USING(Engine)

HRESULT CPlayerState_Walk::Enter(CStateMachine* pMyStateMachine)
{
	if (!Play_Clip(pMyStateMachine, 0))
	{
		MSG_BOX("PlayerState_Walk : Clip is not found");
		return E_FAIL;
	}

	return S_OK;
}

HRESULT CPlayerState_Walk::Update(CStateMachine* pMyStateMachine, float DT)
{
	if (Check_ActionInput(pMyStateMachine)) return S_OK;

	const Float2 vInput = Get_MoveInput();
	if (0.f == vInput.x && 0.f == vInput.y)
	{
		Change_State(pMyStateMachine, CHARACTER_STATE::Idle);
		return S_OK;
	}

	CCharacter* pCharacter = Get_Character(pMyStateMachine);
	NULLPTR_RETURN_EFAIL(pCharacter);

	pCharacter->Move(Float2(vInput.x * WALK_SPEED * s_fSpeedRatio, vInput.y * DEPTH_SPEED * s_fSpeedRatio));

	return S_OK;
}
