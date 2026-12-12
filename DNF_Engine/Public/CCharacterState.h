#pragma once
#include "CState.h"

NS_BEGIN(Engine)

FD CCharacter;

/* 주인이 CCharacter인 State들의 부모. 이 State가 쓸 (Clip, Action) 짝들을 갖고, 주인의 재생기로 재생함 */
/* 짝은 State를 만들 때 넘김 (MAKE_DESC). 몇 번째 짝이 무엇인지는 각 State가 정함 */
/* 예) Idle : 0번 = 기본 대기, 1번 이후 = 가끔 섞이는 대기 동작 */
class ENGINE_DLL CCharacterState abstract : public CState
{
public:
	/* 재생 한 번의 단위 : 무엇을(Clip) 어떻게(Action) */
	typedef struct Clip_Play
	{
		wstring			wstrClipName{};		/* 재생할 Clip 이름 */
		wstring			wstrActionName{};	/* 붙일 Action 이름. 비어 있으면 Clip 기본 재생 */
	}CLIP_PLAY;

	typedef struct Make_Desc : public CState::MAKE_DESC
	{
		vector<CLIP_PLAY>	vecClipPlay{};	/* 이 State가 쓰는 (Clip, Action) 짝들 */
	}MAKE_DESC;
protected:
	explicit CCharacterState(const MAKE_DESC& tMakeDesc);
	CCharacterState(const CCharacterState& tCopy) = default;
	virtual ~CCharacterState() = default;
protected:
	/* 이 State가 붙은 머신의 주인. 주인이 CCharacter가 아닌 머신에 넣으면 안 됨 */
	CCharacter*		Get_Character(CStateMachine* pMyStateMachine) const;

	uint32			Get_ClipCnt() const { return Cast_Uint(m_vecClipPlay.size()); }
	/* iClipIndex번째 짝을 재생. false = 그 자리에 짝이 없음, 없는 Clip, 없는 Action, Action의 칸 수가 Clip과 다름 */
	bool			Play_Clip(CStateMachine* pMyStateMachine, uint32 iClipIndex, bool isRestart = false) const;
	/* 재생이 끝났는지. 반복하는 클립은 끝나지 않으므로 계속 false */
	bool			Is_ClipEnd(CStateMachine* pMyStateMachine) const;
private:
	vector<CLIP_PLAY>	m_vecClipPlay;
};

NS_END
