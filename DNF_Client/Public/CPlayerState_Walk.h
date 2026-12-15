#pragma once
#include "CPlayerState.h"

NS_BEGIN(Client)

/* 걷기. 방향키대로 움직이고, 키를 떼면 Idle */
/* 클립 : 0번 = 걷기 (반복) */
class CPlayerState_Walk final : public CPlayerState
{
private:
	explicit CPlayerState_Walk(const MAKE_DESC& tMakeDesc) : CPlayerState(tMakeDesc) {}
	CPlayerState_Walk(const CPlayerState_Walk& tCopy) = default;
	virtual ~CPlayerState_Walk() = default;
public:
	virtual HRESULT	Enter(CStateMachine* pMyStateMachine)				override;
	virtual HRESULT	Exit(CStateMachine* pMyStateMachine)				override { return S_OK; }
	virtual HRESULT	Update(CStateMachine* pMyStateMachine, float DT)	override;
	virtual CHARACTER_STATE	Get_Kind() const override { return CHARACTER_STATE::Walk; }
public:
	static CPlayerState_Walk*	Create(const MAKE_DESC& tMakeDesc) { return new CPlayerState_Walk(tMakeDesc); }
	virtual CState*				Clone() override { return new CPlayerState_Walk(*this); }
};

NS_END
