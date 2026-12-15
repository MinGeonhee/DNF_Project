#pragma once
#include "CPlayerState.h"

NS_BEGIN(Client)

/* 점프. 네 단계로 진행하고 단계마다 클립이 하나씩 있음 (반복하지 않는 클립이라 끝나면 마지막 칸에 멈춰 있음) */
/*   준비(0번) : 재생이 끝나면 위로 뜀 */
/*   상승(1번) : 떨어지기 시작할 때까지 */
/*   하강(2번) : 바닥에 닿을 때까지 */
/*   착지(3번) : 재생이 끝나면 Idle */
/* 공중(상승, 하강)에서만 방향키로 움직임. 준비와 착지 동안은 제자리 */
class CPlayerState_Jump final : public CPlayerState
{
private:
	/* 값이 곧 클립 순번 */
	enum class PHASE : uint32 { Ready, Rise, Fall, Land, END };
private:
	explicit CPlayerState_Jump(const MAKE_DESC& tMakeDesc) : CPlayerState(tMakeDesc) {}
	CPlayerState_Jump(const CPlayerState_Jump& tCopy) = default;
	virtual ~CPlayerState_Jump() = default;
public:
	virtual HRESULT	Enter(CStateMachine* pMyStateMachine)				override;
	virtual HRESULT	Exit(CStateMachine* pMyStateMachine)				override { return S_OK; }
	virtual HRESULT	Update(CStateMachine* pMyStateMachine, float DT)	override;
	virtual CHARACTER_STATE	Get_Kind() const override { return CHARACTER_STATE::Jump; }
private:
	/* 단계를 바꾸고 그 단계의 클립을 처음부터 재생 */
	void			Change_Phase(CStateMachine* pMyStateMachine, PHASE ePhase);
private:
	PHASE			m_ePhase{ PHASE::Ready };
public:
	static CPlayerState_Jump*	Create(const MAKE_DESC& tMakeDesc) { return new CPlayerState_Jump(tMakeDesc); }
	virtual CState*				Clone() override { return new CPlayerState_Jump(*this); }
};

NS_END
