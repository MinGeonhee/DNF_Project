#include "CState.h"

HRESULT CState::Request_ChangeState(CStateMachine* pMyStateMachine, const CStateMachine::CHANGE_DESC& tChangeDesc)
{
	NULLPTR_RETURN_EFAIL(pMyStateMachine);
	pMyStateMachine->Request_ChangeState(tChangeDesc);

	return S_OK;
}


void CState::Free()
{
	Super::Free();
}
