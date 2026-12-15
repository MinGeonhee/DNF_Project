#pragma once
#include "CCharacterState.h"

NS_BEGIN(Client)

/* 제국기사 State마다 쓰는 (Clip, Action) 짝. 한곳에 두고 두 군데서 씀 */
/*  - CLoader : 플레이어 상태 머신 프로토타입을 만들 때 (State의 MAKE_DESC) */
/*  - CRemotePlayer : 받은 anim 값(종류, 클립 번호)으로 같은 클립을 찾을 때 */
/* TODO : 짝을 character.json 에서 읽어 오기. Action 이름이 비어 있으면 Clip 원래 속도로 재생 */
const vector<CCharacterState::CLIP_PLAY>&	Get_PlayerClipPlays(CHARACTER_STATE eState);

NS_END
