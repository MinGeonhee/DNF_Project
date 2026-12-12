#pragma once

// 애니메이션 인스펙터 위젯 (ANIM_TOOL.md 9절). 트랙에서 고른 것의 상세 값을 보여 주고 편집한다.
// - 이벤트를 골랐으면: 이름 + 종류 표 스키마대로 값 입력 (숫자·정수·불·문자열). 위치·길이는 트랙 드래그로만 바꾼다
// - 프레임 구간을 골랐으면: 구간 프레임별 ms, 구간 ms 일괄, 구간 속도
// 트랙 위젯과 같이 문서를 모르고, 편집은 ANIM_INSPECTOR_REQUEST로 돌려준다 (반영은 부르는 쪽).

#include <string>

#include "CAnimDocument.h"

NS_BEGIN(Tool)

struct ANIM_INSPECTOR_INPUT
{
	const ANIM_PLAY_SOURCE*		pSource{ nullptr };		// 없으면 "클립 선택" 안내만
	const CAnimClip*			pClip{ nullptr };		// 선택. 있으면 프레임 표에 스프라이트 번호를 쓴다
	int32_t						iSelectedEvent{ -1 };
	int32_t						iFrameSelBegin{ -1 };	// 프레임 구간 [Begin, End]. -1이면 없음
	int32_t						iFrameSelEnd{ -1 };
	int32_t						iPlayingFrame{ -1 };	// 프레임 표에서 강조
};

// 입력칸이 프레임을 넘어 기억하는 값 (적용 버튼을 누르기 전 입력값)
struct ANIM_INSPECTOR_STATE
{
	int32_t						iSegmentMs{ CAnimDocument::DEFAULT_FRAME_MS };
	float						fSegmentSpeed{ 1.f };	// 1 = 그대로 (누르기 전에는 아무것도 바꾸지 않는 값으로 시작)
};

// 한 프레임에 바뀌는 입력칸은 하나뿐이라 요청도 한 건씩 담는다
struct ANIM_INSPECTOR_REQUEST
{
	// ===== 이벤트 =====
	int32_t						iEvent{ -1 };			// 아래 이벤트 수정의 대상
	bool						bNameChanged{ false };
	std::string					strName;
	bool						bNumChanged{ false };	// 숫자·정수·불 (불은 0/1)
	bool						bStrChanged{ false };
	std::string					strKey;					// 바뀐 파라미터 키
	float						fNum{ 0.f };
	std::string					strStr;

	// ===== 프레임 =====
	bool						bFrameMsChanged{ false };	// 프레임 하나의 ms
	int32_t						iFrame{ -1 };
	int32_t						iFrameMs{ 0 };
	bool						bApplySegmentMs{ false };	// 선택 구간 전체를 iSegmentMs로
	int32_t						iSegmentMs{ 0 };
	bool						bApplySegmentSpeed{ false };// 선택 구간을 fSegmentSpeed배 빠르게
	float						fSegmentSpeed{ 1.f };
	bool						bSelectAllFrames{ false };

	// ===== 공통 =====
	std::string					strMergeKey;			// 같은 입력칸의 연속 수정을 Undo 한 단계로
	bool						bEditEnded{ false };	// 입력칸에서 손을 뗐다 (Undo 합치기 종료)
};

// 인스펙터를 그린다. 창(ImGui::Begin) 안에서 부른다
void Draw_AnimInspector(const ANIM_INSPECTOR_INPUT& tInput, ANIM_INSPECTOR_STATE& tState, ANIM_INSPECTOR_REQUEST& tOutRequest);

NS_END
