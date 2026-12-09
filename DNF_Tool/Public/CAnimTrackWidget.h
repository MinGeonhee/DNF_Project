#pragma once

// 애니메이션 트랙 위젯 (ANIM_TOOL.md 8절). 언리얼 시퀀서처럼 왼쪽 이름 열 + 오른쪽 타임라인(눈금자, 프레임 칸, 이벤트 막대)으로 그린다.
// 시간에 관한 조작(재생 컨트롤, 스크럽, 프레임, 이벤트)은 모두 여기 한 곳에 둔다 (예전 "재생" 창을 도구 줄로 합침).
// 데이터는 인자로만 받고 문서·재생기를 직접 고치지 않는다. 사용자의 조작은 ANIM_TRACK_REQUEST로 돌려주고, 부르는 쪽이 반영한다.
// (문서·재생기를 모르므로 다른 툴 화면에서도 같은 위젯을 쓸 수 있다)

#include <set>
#include <string>

#include "CAnimDocument.h"

NS_BEGIN(Tool)

// 이번 프레임에 그릴 데이터
struct ANIM_TRACK_INPUT
{
	const ANIM_CLIP_SOURCE*		pSource{ nullptr };		// 필수. 프레임 길이·이벤트 (나열 입력 중 오류여도 마지막 성공한 길이로 그린다)
	const CAnimClip*			pClip{ nullptr };		// 선택. 있으면 프레임 칸에 원작 스프라이트 번호를 쓴다
	float						fPlayheadMs{ 0.f };		// 재생 위치 (데이터 시간)
	int32_t						iPlayingFrame{ -1 };	// 강조할 프레임. -1이면 없음

	// 재생 상태 (도구 줄 표시용). bCanPlay가 false면(클립 오류 등) 재생 버튼을 끈다
	bool						bCanPlay{ false };
	bool						bPlaying{ false };
	bool						bFinished{ false };		// 반복 없는 클립이 끝까지 재생됨
	float						fPlayRate{ 1.f };		// 툴 미리보기 배율 (저장 안 함)
	int32_t						iLoopCount{ 0 };
};

// 마우스 조작 종류
enum class ANIM_TRACK_DRAG : uint8_t
{
	NONE,
	SCRUB,			// 눈금자·빈 곳을 끌어 재생 위치 이동
	FRAME_SELECT,	// 프레임 줄을 끌어 프레임 구간 선택
	MOVE,			// 이벤트 막대 이동
	RESIZE_BEGIN,	// 막대 앞쪽 끝 (시작 프레임 변경, 끝은 고정)
	RESIZE_END,		// 막대 뒤쪽 끝 (길이 변경)
};

// 위젯이 프레임을 넘어 기억하는 화면 상태 (확대·스크롤·접힘·선택·드래그). 문서에는 저장하지 않는다
struct ANIM_TRACK_STATE
{
	float						fPixelsPerMs{ 0.5f };	// 확대 배율
	float						fScrollMs{ 0.f };		// 타임라인 왼쪽 끝의 시간
	bool						bFitRequested{ true };	// 다음 그리기에서 클립 전체가 보이게 맞춘다
	std::set<std::string>		setCollapsedTypes;		// 접은 종류 그룹 (종류 이름)

	// 선택은 이벤트 하나 또는 프레임 구간 하나 (동시에 두지 않는다. 인스펙터가 둘 중 하나를 보여 줌)
	int32_t						iSelectedEvent{ -1 };
	int32_t						iFrameSelBegin{ -1 };	// 프레임 구간 [Begin, End] (펼친 목록 안의 순서). -1이면 없음
	int32_t						iFrameSelEnd{ -1 };
	int32_t						iFrameSelAnchor{ -1 };	// 드래그·Shift+클릭의 기준 프레임

	bool						Has_FrameSelection() const { return iFrameSelBegin >= 0 && iFrameSelEnd >= iFrameSelBegin; }
	void						Select_Event(int32_t iEvent) { iSelectedEvent = iEvent; Clear_FrameSelection(); }
	void						Select_Frames(int32_t iAnchor, int32_t iOther)
	{
		iSelectedEvent = -1;
		iFrameSelAnchor = iAnchor;
		iFrameSelBegin = (std::min)(iAnchor, iOther);
		iFrameSelEnd = (std::max)(iAnchor, iOther);
	}
	void						Clear_FrameSelection() { iFrameSelBegin = iFrameSelEnd = iFrameSelAnchor = -1; }
	void						Clear_Selection() { iSelectedEvent = -1; Clear_FrameSelection(); }

	ANIM_TRACK_DRAG				eDrag{ ANIM_TRACK_DRAG::NONE };
	int32_t						iDragEvent{ -1 };
	int32_t						iDragStartFrame{ 0 };	// 드래그 시작 때 이벤트 위치·길이
	int32_t						iDragStartLength{ 1 };
	int32_t						iDragGrabOffset{ 0 };	// 잡은 프레임 - 이벤트 시작 프레임 (이동 중 잡은 자리 유지)

	int32_t						iMenuEvent{ -1 };		// 우클릭 메뉴 대상 이벤트
	int32_t						iMenuFrame{ 0 };		// 우클릭 "추가" 위치
};

// 사용자의 조작 결과. 매 그리기마다 새로 채운다 (부르는 쪽이 문서에 반영)
struct ANIM_TRACK_REQUEST
{
	bool						bTogglePlay{ false };	// 재생/일시정지 (끝난 클립이면 처음부터)
	bool						bRestart{ false };		// 처음부터 재생
	int32_t						iStepFrames{ 0 };		// 멈추고 이만큼 프레임 이동 (-1, +1)
	bool						bPlayRateChanged{ false };
	float						fPlayRate{ 1.f };

	bool						bSeek{ false };			// 재생 위치 이동 (멈추고 이동)
	float						fSeekMs{ 0.f };

	bool						bSpanChanged{ false };	// 이벤트 위치·길이 변경 (드래그 중 매 프레임)
	int32_t						iSpanEvent{ -1 };
	int32_t						iSpanFrame{ 0 };
	int32_t						iSpanLength{ 1 };
	bool						bEditEnded{ false };	// 드래그가 끝났다 (Undo 합치기 종료)

	std::string					strAddType;				// 비어 있지 않으면 이 종류를 iAddFrame에 추가
	int32_t						iAddFrame{ 0 };

	int32_t						iDeleteEvent{ -1 };
	// 이벤트 이름·값 편집은 인스펙터가 맡는다 (한 기능은 한 창에만)
};

// 트랙을 그린다. 창(ImGui::Begin) 안에서 부르며 남은 영역을 모두 쓴다
void Draw_AnimTrack(const ANIM_TRACK_INPUT& tInput, ANIM_TRACK_STATE& tState, ANIM_TRACK_REQUEST& tOutRequest);

// 트랙·메뉴에 쓰는 이벤트 표시 이름: 이름(없으면 종류 이름) + 첫 번째 문자열 값 ("판정 박스 · hit_1", "사운드 · swing")
std::string Make_AnimEventLabel(const ANIM_EVENT& tEvent);

NS_END
