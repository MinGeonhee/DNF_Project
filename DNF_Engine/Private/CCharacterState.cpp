#include "CCharacterState.h"
#include "CCharacter.h"

CCharacterState::CCharacterState(const MAKE_DESC& tMakeDesc)
	: CState(tMakeDesc)
	, m_vecClipPlay{ tMakeDesc.vecClipPlay }
{
}

CCharacter* CCharacterState::Get_Character(CStateMachine* pMyStateMachine) const
{
	NULLPTR_RETURN_NULLPTR(pMyStateMachine);
	return static_cast<CCharacter*>(pMyStateMachine->Get_Owner());
}

bool CCharacterState::Play_Clip(CStateMachine* pMyStateMachine, uint32 iClipIndex, bool isRestart) const
{
	if (iClipIndex >= m_vecClipPlay.size()) return false;

	CCharacter* pCharacter = Get_Character(pMyStateMachine);
	if (nullptr == pCharacter) return false;

	const CLIP_PLAY& tClipPlay = m_vecClipPlay[iClipIndex];
	return pCharacter->Play_Clip(tClipPlay.wstrClipName, tClipPlay.wstrActionName, isRestart);
}

bool CCharacterState::Is_ClipEnd(CStateMachine* pMyStateMachine) const
{
	CCharacter* pCharacter = Get_Character(pMyStateMachine);
	if (nullptr == pCharacter) return true;

	return !pCharacter->Is_ClipPlaying();
}
