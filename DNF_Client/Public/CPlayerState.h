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
protected:
	/* 방향키 입력. x : 오른쪽 +1, 왼쪽 -1 / y : 위 +1, 아래 -1. 양쪽을 같이 누르면 0 */
	Float2			Get_MoveInput() const;
	bool			Is_KeyDown(KEY_TYPE eKey) const;	/* 이번 프레임에 눌렸는지 */
	/* 바닥에 있는 State들(Idle, Walk, Run)이 Update 맨 앞에서 부름 */
	/* 점프 키(C)면 Jump, 평타 키(X)면 Attack으로 전환을 요청하고 true */
	bool			Check_ActionInput(CStateMachine* pMyStateMachine);
	/* State 전환 요청 (다음 프레임 Pre_Update에서 바뀜) */
	void			Change_State(CStateMachine* pMyStateMachine, CHARACTER_STATE eState);
};

NS_END
