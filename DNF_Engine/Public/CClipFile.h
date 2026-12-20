#pragma once
#include "Engine_Define.h"

NS_BEGIN(Engine)

/* <이름>.clip.json 을 읽고 쓰는 곳은 여기 한 군데. 형식이 바뀌면 이 파일의 cpp 만 고치면 됨 */
/* 읽은 결과를 어디에 쓸지는 모름 : 부른 쪽이 이 값으로 CClip 을 만들어 ResourceManager 에 올림 */
/*
	{
	  "version": 1,
	  "defaultFrameMs": 100,                                          (없어도 됨)
	  "clips": {
	    "ik_Idle": { "start": 0, "end": 3, "loop": true, "frameMs": 167 },
	    "ik_Etc":  { "frames": [ 4, 5, 7 ] },
	    "ik_Cast": { "start": 8, "end": 15, "loop": true, "loopFrom": 3 }
	  }
	}
	프레임은 start / end (양끝 포함) 또는 frames 중 하나. loop 기본값 false. frameMs 가 없으면 defaultFrameMs
	loopFrom 은 반복할 때 되돌아갈 칸 번호 (기본 0 = 처음부터). 칸 수보다 작아야 함. 반복이 아니면 무시
*/

/* 클립 하나 */
typedef struct Clip_Data
{
	wstring			wstrName;				/* 클립 이름 (파일에서는 키) */
	vector<uint32>	vecFrames;				/* 칸마다 그릴 프레임 번호 */
	float			fFPS{ 0.f };			/* 1초에 넘기는 칸 수 (파일의 frameMs 를 바꾼 값) */
	bool			isLoop{ false };
	uint32			iLoopFrom{ 0 };			/* 반복할 때 되돌아갈 칸 (0 = 처음). 앞부분은 한 번만 재생 */
}CLIP_DATA;

class ENGINE_DLL CClipFile
{
public:
	/* 실패하면 false, vecOutClips 는 건드리지 않음. pOutError 에 사람이 읽을 이유 (UTF-8) */
	static bool		Load(const wstring& wstrJsonPath, vector<CLIP_DATA>& vecOutClips, string* pOutError = nullptr);
	/* 넘긴 순서대로 적음. 이름이 비었거나 겹치면, 프레임이 비었거나 FPS 가 0 이하면 저장하지 않고 false */
	/* 프레임이 1씩 느는 한 구간이면 start / end 로, 아니면 frames 로 적음. frameMs 는 FPS 를 ms 로 바꿔 정수로 반올림 */
	/* loopFrom 은 반복이고 0 보다 클 때만 적음 (없으면 0 으로 읽으므로 기존 파일과 같음) */
	static bool		Save(const wstring& wstrJsonPath, const vector<CLIP_DATA>& vecClips, string* pOutError = nullptr);
};

NS_END
