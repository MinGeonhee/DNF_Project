#pragma once
#include "CPlayerState.h"

NS_BEGIN(Client)

/* 평타. 넘겨받은 클립이 곧 타수 (0번 = 1타, 1번 = 2타 ...). 클립 개수만큼 이어짐 */
/* 한 타가 재생되는 동안 X를 누르면 그 타가 끝난 뒤 다음 타로, 안 누르면 Idle로 돌아감 */
/* 타수 클립은 반복하지 않는 클립이어야 함 (반복이면 끝나지 않아 여기서 못 나감) */
class CPlayerState_Attack final : public CPlayerState
{
private:
	explicit CPlayerState_Attack(const MAKE_DESC& tMakeDesc) : CPlayerState(tMakeDesc) {}
	CPlayerState_Attack(const CPlayerState_Attack& tCopy) = default;
	virtual ~CPlayerState_Attack() = default;
public:
	virtual HRESULT	Enter(CStateMachine* pMyStateMachine)				override;
	virtual HRESULT	Exit(CStateMachine* pMyStateMachine)				override { return S_OK; }
	virtual HRESULT	Update(CStateMachine* pMyStateMachine, float DT)	override;
	virtual CHARACTER_STATE	Get_Kind() const override { return CHARACTER_STATE::Attack; }
private:
	uint32			m_iStep{};				/* 지금 몇 번째 타인지 (= 클립 순번) */
	bool			m_isNextInput{ false };	/* 이번 타 동안 X가 눌렸는지 */
public:
	static CPlayerState_Attack*	Create(const MAKE_DESC& tMakeDesc) { return new CPlayerState_Attack(tMakeDesc); }
	virtual CState*				Clone() override { return new CPlayerState_Attack(*this); }
};

NS_END
