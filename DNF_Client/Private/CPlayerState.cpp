#include "pch.h"
#include "CPlayerState.h"
#include "CGameManager.h"

USING(Client)
USING(Engine)

Float2 CPlayerState::Get_MoveInput() const
{
	CGameManager* pGameManager = CGameManager::GetInstance();

	Float2 vInput{ 0.f, 0.f };
	if (pGameManager->InputManager_GetButtonPress(KEY_TYPE::RIGHT))	vInput.x += 1.f;
	if (pGameManager->InputManager_GetButtonPress(KEY_TYPE::LEFT))	vInput.x -= 1.f;
	if (pGameManager->InputManager_GetButtonPress(KEY_TYPE::UP))	vInput.y += 1.f;
	if (pGameManager->InputManager_GetButtonPress(KEY_TYPE::DOWN))	vInput.y -= 1.f;

	return vInput;
}

bool CPlayerState::Is_KeyDown(KEY_TYPE eKey) const
{
	return CGameManager::GetInstance()->InputManager_GetButtonDown(eKey);
}

bool CPlayerState::Check_ActionInput(CStateMachine* pMyStateMachine)
{
	if (Is_KeyDown(KEY_TYPE::C))
	{
		Change_State(pMyStateMachine, CHARACTER_STATE::Jump);
		return true;
	}
	if (Is_KeyDown(KEY_TYPE::X))
	{
		Change_State(pMyStateMachine, CHARACTER_STATE::Attack);
		return true;
	}
	return false;
}

void CPlayerState::Change_State(CStateMachine* pMyStateMachine, CHARACTER_STATE eState)
{
	Request_ChangeState(pMyStateMachine, CStateMachine::CHANGE_DESC{ Cast_Uint(eState) });
}
