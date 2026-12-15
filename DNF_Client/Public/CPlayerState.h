#pragma once
#include "CCharacterState.h"

NS_BEGIN(Client)

/* 플레이어 State들의 부모. 키 입력을 읽는 일과 플레이어 공통 수치를 맡음 */
/* 직업과 무관하게 같이 씀 : 직업마다 다른 것은 State를 만들 때 넘기는 (Clip, Action) 짝뿐 */
class CPlayerState abstract : public CCharacterState
{
protected:
	/* 1초에 움직이는 양 (픽셀). 화면을 보면서 맞출 값 */
	static constexpr float	WALK_SPEED	= 150.f;	/* 걷기 좌우 */
	static constexpr float	RUN_SPEED	= 300.f;	/* 달리기 좌우 */
	static constexpr float	DEPTH_SPEED	= 100.f;	/* 위아래 (깊이). 걷기, 달리기 같이 씀 */
	static constexpr float	JUMP_SPEED	= 600.f;	/* 점프할 때 처음 올라가는 속도. 높이는 CMovement의 중력과 같이 정해짐 */
protected:
	explicit CPlayerState(const MAKE_DESC& tMakeDesc) : CCharacterState(tMakeDesc) {}
	CPlayerState(const CPlayerState& tCopy) = default;
	virtual ~CPlayerState() = default;
public:
	/* 이 State의 종류 (머신에 넣은 Key와 같은 값). 동기화 변수에 실어 원격 플레이어가 같은 클립을 찾게 함 */
	virtual CHARACTER_STATE	Get_Kind() const PURE;

	/* 이동 속도 배율. 1 = 평소, 0.5 = 절반 (피우 둔화 디버프. CPiuArena가 정함) */
	/* 조작하는 플레이어는 하나뿐이라 static으로 둠 */
	static void		Set_SpeedRatio(float fRatio)	{ s_fSpeedRatio = fRatio; }
protected:
	/* 부모(CCharacterState)의 Play_Clip을 같은 이름으로 가림 : State들이 부르는 코드는 그대로 */
	/* 재생에 성공하면 (종류, 클립 번호, 순번)을 동기화 변수 anim에 씀 (Proto::VarName::Pack_Anim) */
	bool			Play_Clip(CStateMachine* pMyStateMachine, uint32 iClipIndex, bool isRestart = false) const;
protected:
	/* 방향키 입력. x : 오른쪽 +1, 왼쪽 -1 / y : 위 +1, 아래 -1. 양쪽을 같이 누르면 0 */
	Float2			Get_MoveInput() const;
	bool			Is_KeyDown(KEY_TYPE eKey) const;	/* 이번 프레임에 눌렸는지 */
	/* 바닥에 있는 State들(Idle, Walk, Run)이 Update 맨 앞에서 부름 */
	/* 점프 키(C)면 Jump, 평타 키(X)면 Attack으로 전환을 요청하고 true */
	bool			Check_ActionInput(CStateMachine* pMyStateMachine);
	/* State 전환 요청 (다음 프레임 Pre_Update에서 바뀜) */
	void			Change_State(CStateMachine* pMyStateMachine, CHARACTER_STATE eState);
protected:
	static inline float	s_fSpeedRatio{ 1.f };	/* Move에 넣는 속도에 곱함 */
};

NS_END
