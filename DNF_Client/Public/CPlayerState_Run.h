#pragma once
#include "CPlayerState.h"

NS_BEGIN(Client)

/* 달리기. 좌우 키를 누르고 있는 동안 그쪽으로 달리고, 좌우 키를 떼면 Idle. 위아래 키로 깊이 이동 가능 */
/* 클립 : 0번 = 달리기 (반복) */
class CPlayerState_Run final : public CPlayerState
{
private:
	explicit CPlayerState_Run(const MAKE_DESC& tMakeDesc) : CPlayerState(tMakeDesc) {}
	CPlayerState_Run(const CPlayerState_Run& tCopy) = default;
	virtual ~CPlayerState_Run() = default;
public:
	virtual HRESULT	Enter(CStateMachine* pMyStateMachine)				override;
	virtual HRESULT	Exit(CStateMachine* pMyStateMachine)				override { return S_OK; }
	virtual HRESULT	Update(CStateMachine* pMyStateMachine, float DT)	override;
	virtual CHARACTER_STATE	Get_Kind() const override { return CHARACTER_STATE::Run; }
public:
	static CPlayerState_Run*	Create(const MAKE_DESC& tMakeDesc) { return new CPlayerState_Run(tMakeDesc); }
	virtual CState*				Clone() override { return new CPlayerState_Run(*this); }
};

NS_END
