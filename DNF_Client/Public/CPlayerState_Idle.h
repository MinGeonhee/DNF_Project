#pragma once
#include "CPlayerState.h"

NS_BEGIN(Client)

/* 대기. 방향키를 누르면 Walk, 같은 좌우 키를 짧게 두 번 누르면 Run */
/* 클립 : 0번 = 기본 대기 (반복), 1번 이후 = 가끔 한 번씩 섞이는 대기 동작 (없어도 됨) */
class CPlayerState_Idle final : public CPlayerState
{
private:
	explicit CPlayerState_Idle(const MAKE_DESC& tMakeDesc) : CPlayerState(tMakeDesc) {}
	CPlayerState_Idle(const CPlayerState_Idle& tCopy) = default;
	virtual ~CPlayerState_Idle() = default;
public:
	virtual HRESULT	Enter(CStateMachine* pMyStateMachine)				override;
	virtual HRESULT	Exit(CStateMachine* pMyStateMachine)				override { return S_OK; }
	virtual HRESULT	Update(CStateMachine* pMyStateMachine, float DT)	override;
	virtual CHARACTER_STATE	Get_Kind() const override { return CHARACTER_STATE::Idle; }
private:
	/* 좌우 키를 두 번 눌렀는지. 눌린 키와 시각은 Walk를 다녀와도 남아 있음 */
	bool			Check_RunInput();
private:
	float			m_fIdleTime{ 0.f };				/* 기본 대기를 재생한 시간 */
	bool			m_isPlayingExtra{ false };		/* 섞이는 대기 동작을 재생 중인지 */

	KEY_TYPE		m_eLastTapKey{ KEY_TYPE::UP };	/* 마지막으로 눌린 좌우 키 (UP = 아직 없음) */
	ULONGLONG		m_iLastTapTick{ 0 };			/* 그 키가 눌린 시각 (ms) */
public:
	static CPlayerState_Idle*	Create(const MAKE_DESC& tMakeDesc) { return new CPlayerState_Idle(tMakeDesc); }
	virtual CState*				Clone() override { return new CPlayerState_Idle(*this); }
};

NS_END
