#include "pch.h"
#include "CPlayerState.h"
#include "CGameManager.h"
#include "Packet.h"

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

bool CPlayerState::Play_Clip(CStateMachine* pMyStateMachine, uint32 iClipIndex, bool isRestart) const
{
	if (!CCharacterState::Play_Clip(pMyStateMachine, iClipIndex, isRestart))
		return false;

	/* 순번 : 클립을 시작할 때마다 +1. 같은 클립을 다시 틀어도 받는 쪽 값이 바뀜 */
	static uint32 s_iAnimSeq = 0;
	++s_iAnimSeq;

	/* 같은 이름이면 이미 등록된 항목을 돌려받음 (처음 한 번만 등록) */
	CGameManager::GetInstance()->Net_Register<uint32_t>(Proto::VarName::ANIM, 0u)
		.Set(Proto::VarName::Pack_Anim(Cast_Uint(Get_Kind()), iClipIndex, s_iAnimSeq));

	return true;
}

void CPlayerState::Change_State(CStateMachine* pMyStateMachine, CHARACTER_STATE eState)
{
	Request_ChangeState(pMyStateMachine, CStateMachine::CHANGE_DESC{ Cast_Uint(eState) });
}
