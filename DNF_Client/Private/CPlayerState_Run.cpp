#include "pch.h"
#include "CPlayerState_Run.h"
#include "CCharacter.h"

USING(Client)
USING(Engine)

HRESULT CPlayerState_Run::Enter(CStateMachine* pMyStateMachine)
{
	if (!Play_Clip(pMyStateMachine, 0))
	{
		MSG_BOX("PlayerState_Run : Clip is not found");
		return E_FAIL;
	}

	return S_OK;
}

HRESULT CPlayerState_Run::Update(CStateMachine* pMyStateMachine, float DT)
{
	if (Check_ActionInput(pMyStateMachine)) return S_OK;

	/* 좌우 키를 뗐거나 양쪽을 같이 누르면 달리기를 멈춤 */
	const Float2 vInput = Get_MoveInput();
	if (0.f == vInput.x)
	{
		Change_State(pMyStateMachine, CHARACTER_STATE::Idle);
		return S_OK;
	}

	CCharacter* pCharacter = Get_Character(pMyStateMachine);
	NULLPTR_RETURN_EFAIL(pCharacter);

	pCharacter->Move(Float2(vInput.x * RUN_SPEED * s_fSpeedRatio, vInput.y * DEPTH_SPEED * s_fSpeedRatio));

	return S_OK;
}
