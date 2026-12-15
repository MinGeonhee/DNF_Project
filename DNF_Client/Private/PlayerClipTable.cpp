#include "pch.h"
#include "PlayerClipTable.h"

USING(Client)
USING(Engine)

const vector<CCharacterState::CLIP_PLAY>& Client::Get_PlayerClipPlays(CHARACTER_STATE eState)
{
	/* 0번 = 기본 대기. 뒤에 더 넣으면 가끔 섞여 나옴 */
	static const vector<CCharacterState::CLIP_PLAY> s_vecIdle	= { { L"ik_Idle", L"ik_Idle_Action" }, { L"ik_Idle_2", L"ik_Idle_2_Action" } };
	static const vector<CCharacterState::CLIP_PLAY> s_vecWalk	= { { L"ik_Walk", L"" } };
	static const vector<CCharacterState::CLIP_PLAY> s_vecRun	= { { L"ik_Run",  L"" } };
	/* 순서 고정 : 준비, 상승, 하강, 착지 */
	static const vector<CCharacterState::CLIP_PLAY> s_vecJump	= { { L"ik_jump_st", L"" }, { L"ik_jump", L"ik_jump_Action" }, { L"ik_jump_ed", L"" }, { L"ik_jump_rand", L"" } };
	/* 평타 : 넣은 순서가 곧 타수 (1타, 2타 ...) */
	static const vector<CCharacterState::CLIP_PLAY> s_vecAttack	= {
		{ L"ik_breaker_baseattack_a", L"ik_breaker_baseattack_a_Action" }, { L"ik_breaker_baseattack_b", L"ik_breaker_baseattack_b_Action" },
		{ L"ik_breaker_baseattack_c", L"ik_breaker_baseattack_c_Action" }, { L"ik_breaker_baseattack_d", L"ik_breaker_baseattack_d_Action" } };
	static const vector<CCharacterState::CLIP_PLAY> s_vecEmpty;

	switch (eState)
	{
	case CHARACTER_STATE::Idle:		return s_vecIdle;
	case CHARACTER_STATE::Walk:		return s_vecWalk;
	case CHARACTER_STATE::Run:		return s_vecRun;
	case CHARACTER_STATE::Jump:		return s_vecJump;
	case CHARACTER_STATE::Attack:	return s_vecAttack;
	default:						return s_vecEmpty;
	}
}
