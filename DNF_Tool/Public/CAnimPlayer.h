#pragma once

// [AnimCore] 엔진을 모른다. 표준 라이브러리만 쓴다 (나중에 엔진으로 그대로 옮김).
// 클립 하나를 시간에 따라 재생하는 상태 (인스턴스마다 하나). 클립 데이터는 읽기만 한다.
// 이벤트는 직접 알리지 않고 지나간 키를 돌려준다. 델리게이트로 알리는 일은 래퍼(컴포넌트)가 한다 (ANIM_TOOL.md 4절).
//
// 이벤트 커서 규칙 (이전 프로젝트 CModel::Emit_Notifies 방식을 개선):
//  - 클립의 키는 프레임 오름차순으로 정렬돼 있고, 커서는 "다음에 볼 키"를 가리킨다.
//  - 프레임에 들어갈 때 그 프레임 이하의 키를 모두 발행한다 → 한 틱에 여러 프레임을 넘어도 빠지지 않는다.
//  - 재생 시작과 반복 직후는 닫힌 구간: 프레임 0(반복 시엔 loopFrom)의 키도 발행한다.
//  - 반복: 끝 키(프레임 수 위치)를 발행한 뒤 커서를 loopFrom으로 옮긴다. 도입부 이벤트는 다시 발행하지 않는다.
//  - 커서는 클립이 아니라 재생기에 있다 (클립은 여러 인스턴스가 공유).
//  - 반복 후 커서는 "loopFrom의 Begin 키"부터. loopFrom 위치의 End 키는 도입부 이벤트의 끝이라 다시 발행하지 않는다.
//
// 열린 이벤트 (Begin은 나갔고 End는 아직인 이벤트):
//  - Stop은 열린 이벤트의 End를 발행해 짝을 맞춘다.
//  - Play(재시작)·Seek·Step·Refresh_Clip은 열린 목록을 End 없이 비운다. End가 필요하면 먼저 Stop을 호출한다.

#include <cstdint>
#include <vector>
#include "CAnimClip.h"

NS_BEGIN(Tool)
// Tick 한 번의 결과 (이벤트 키는 별도 출력 배열로 돌려준다)
struct ANIM_TICK_REPORT
{
	int32_t		iLoopCount{ 0 };		// 이번 틱에 반복으로 돈 횟수
	bool		bFinished{ false };		// 반복 없는 클립이 이번 틱에 끝났는지 (OnClipEnd 발행 근거)
};

class CAnimPlayer final
{
public:
	static constexpr int32_t	MAX_STEPS_PER_TICK = 100000;	// 중단점 등으로 dt가 비정상적으로 클 때 멈춤 방지

public:
	// 클립 재생. bRestart가 false이고 같은 클립이 재생 중이면 처음으로 돌리지 않는다 (매 프레임 호출해도 안전).
	// 진행 중인 이벤트의 End가 필요하면 먼저 Stop을 호출한다
	void						Play(const CAnimClip* pClip, bool bRestart = false);

	// 재생을 멈춘다. 지금 진행 중인(Begin은 나갔고 End는 아직인) 이벤트의 End 키를 vecOutKeys에 덧붙인다
	void						Stop(std::vector<ANIM_EVENT_KEY>& vecOutKeys);

	// 시간 진행. 지나간 키를 vecOutKeys에 덧붙인다 (비우지 않음, 호출하는 쪽이 재사용)
	ANIM_TICK_REPORT			Tick(float fTimeDelta, std::vector<ANIM_EVENT_KEY>& vecOutKeys);

public:
	// ===== 툴용: 이동은 키를 발행하지 않는다 =====
	void						Set_Paused(bool bPaused) { m_bPaused = bPaused; }
	bool						Is_Paused() const { return m_bPaused; }

	// 프레임 iFrame의 시작으로 이동 (범위 밖은 붙인다)
	void						Seek_Frame(int32_t iFrame);
	// 데이터 시간 fMs 위치로 이동 (트랙 스크럽)
	void						Seek_Ms(float fMs);
	// 한 프레임씩 이동. 반복 클립은 끝에서 처음으로 돈다
	void						Step(int32_t iDelta);

	// 클립을 다시 만든 뒤(편집) 같은 시간 위치를 유지한 채 새 클립으로 바꾼다.
	// 이전 클립은 읽지 않는다: 문서가 같은 주소에 클립을 다시 만들면 이전 포인터가 이미 새 내용을 가리킨다
	void						Refresh_Clip(const CAnimClip* pClip);

public:
	// 클립 배속에 곱하는 추가 배율 (툴 재생 속도, 게임의 공격 속도 버프 등)
	void						Set_PlayRate(float fRate) { m_fPlayRate = fRate > 0.f ? fRate : 0.f; }
	float						Get_PlayRate() const { return m_fPlayRate; }

	const CAnimClip*			Get_Clip() const { return m_pClip; }
	int32_t						Get_Frame() const { return m_iFrame; }				// 펼친 목록 안의 순서 (이벤트 기준)
	int32_t						Get_SpriteIndex() const;							// 원작 스프라이트 번호, 클립 없으면 -1
	float						Get_ClipMs() const;									// 클립 시작부터의 데이터 시간
	bool						Is_Finished() const { return m_bFinished; }
	bool						Is_Playing() const { return nullptr != m_pClip && !m_bFinished && !m_bPaused; }
	// 열린 이벤트 번호들 (발행 순서). 트랙에서 "지금 켜진 이벤트" 강조에 쓴다
	const std::vector<int32_t>&	Get_OpenEvents() const { return m_vecOpenEvents; }

private:
	void						Reset_ToStart();
	void						Emit_Through(int32_t iFrame, std::vector<ANIM_EVENT_KEY>& vecOutKeys);	// 커서부터 iFrame 이하 키 발행
	void						Move_CursorAfter(int32_t iFrame);	// iFrame 이하 키를 지나간 것으로 (발행 없음)
	void						Move_CursorToLoopStart();			// 반복 직후 커서 위치 (loopFrom의 End 키는 건너뜀)
	void						Jump_ToMs(float fMs);				// 시간 위치로 이동 (Seek_Ms·Refresh_Clip 공통)
	void						Set_Frame(int32_t iFrame);			// 현재 프레임과 그 시작 ms를 함께 바꾼다 (m_iFrame은 이 함수로만 바꾼다)

private:
	const CAnimClip*			m_pClip{ nullptr };
	int32_t						m_iFrame{ 0 };
	int32_t						m_iFrameStartMs{ 0 };		// m_iFrame의 시작 시간. 클립을 다시 만들어도 재생 위치를 알 수 있게 따로 기억한다
	float						m_fElapsed{ 0.f };			// 현재 프레임에서 지난 데이터 시간(초). 프레임이 넘어갈 때 길이만큼 뺀다
	size_t						m_iCursor{ 0 };				// 다음에 볼 이벤트 키
	std::vector<int32_t>		m_vecOpenEvents;			// Begin은 나갔고 End는 아직인 이벤트
	float						m_fPlayRate{ 1.f };
	bool						m_bPendingStart{ false };	// 다음 Tick에서 프레임 0의 키를 먼저 발행
	bool						m_bPaused{ false };
	bool						m_bFinished{ false };
};
NS_END
