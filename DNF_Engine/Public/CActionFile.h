#pragma once
#include "Engine_Define.h"

NS_BEGIN(Engine)

/* <이름>.action.json 을 읽고 쓰는 곳은 여기 한 군데 (형식 : Docs/FORMAT.md 5절). 형식이 바뀌면 이 파일의 cpp 만 고치면 됨 */
/* 툴이 Save 하고, 툴과 클라가 Load 함. 읽은 값으로 CAction 을 만들어 ResourceManager 에 올리는 것은 부른 쪽 */
/*
	{
	  "version": 1,
	  "actions": {
	    "ik_Walk_Fast": { "speedRate": 1.5 },
	    "ik_Idle_Slow": { "speedRate": 1.0, "frameMs": [ 200, 200, 400, 200 ] }
	  }
	}
	speedRate 기본값 1. frameMs 는 없어도 됨 (없으면 Clip 의 속도)
*/

/* Action 하나 */
typedef struct Action_Data
{
	wstring			wstrName;				/* Action 이름 (파일에서는 키) */
	float			fSpeedRate{ 1.f };		/* 전체 속도 배율 */
	vector<float>	vecFrameMs;				/* 칸별 시간(ms). 비어 있으면 Clip 의 속도 */
}ACTION_DATA;

class ENGINE_DLL CActionFile
{
public:
	/* 실패하면 false, vecOutActions 는 건드리지 않음. pOutError 에 사람이 읽을 이유 (UTF-8) */
	static bool		Load(const wstring& wstrJsonPath, vector<ACTION_DATA>& vecOutActions, string* pOutError = nullptr);
	/* 넘긴 순서대로 적음. 이름이 비었거나 겹치면 저장하지 않고 false */
	static bool		Save(const wstring& wstrJsonPath, const vector<ACTION_DATA>& vecActions, string* pOutError = nullptr);
};

NS_END
