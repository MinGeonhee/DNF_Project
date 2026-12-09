#include "pch.h"
#include "CAnimPlayer.h"

#include <algorithm>

USING(Tool)

void CAnimPlayer::Play(const CAnimClip* pClip, bool bRestart)
{
	// 같은 클립이 아직 재생 중이면 그대로 둔다 (상태 갱신 코드가 매 프레임 Play를 불러도 처음으로 돌아가지 않게)
	if (!bRestart && pClip == m_pClip && nullptr != m_pClip && !m_bFinished)
		return;

	m_pClip = pClip;
	Reset_ToStart();
}

void CAnimPlayer::Stop(std::vector<ANIM_EVENT_KEY>& vecOutKeys)
{
	if (nullptr != m_pClip)
	{
		// 열린 순서의 반대로 닫는다 (안쪽 이벤트부터 끝나도록)
		for (auto iter = m_vecOpenEvents.rbegin(); iter != m_vecOpenEvents.rend(); ++iter)
		{
			const ANIM_EVENT& tEvent = m_pClip->Get_Event(*iter);
			vecOutKeys.push_back(ANIM_EVENT_KEY{ tEvent.Get_EndFrame(), *iter, false });
		}
	}
	m_vecOpenEvents.clear();

	m_bPendingStart = false;
	m_bFinished = true;
}

ANIM_TICK_REPORT CAnimPlayer::Tick(float fTimeDelta, std::vector<ANIM_EVENT_KEY>& vecOutKeys)
{
	ANIM_TICK_REPORT tReport;

	if (nullptr == m_pClip || m_bPaused || m_bFinished)
		return tReport;

	// 재생 시작은 닫힌 구간: 프레임 0의 키를 먼저 발행한다
	if (m_bPendingStart)
	{
		m_bPendingStart = false;
		Emit_Through(m_iFrame, vecOutKeys);
	}

	const int32_t iCount = m_pClip->Get_FrameCount();
	const int32_t iLoopFrom = m_pClip->Get_LoopFrom();

	// 시간은 데이터 시간으로 쌓는다 (배속이 바뀌어도 프레임 ms 표와 바로 비교 가능)
	if (fTimeDelta > 0.f)
		m_fElapsed += fTimeDelta * m_pClip->Get_Speed() * m_fPlayRate;

	int32_t iSteps = 0;
	while (true)
	{
		const float fFrameSec = static_cast<float>(m_pClip->Get_FrameMs(m_iFrame)) * 0.001f;
		if (m_fElapsed < fFrameSec)
			break;

		if (++iSteps > MAX_STEPS_PER_TICK)
		{
			m_fElapsed = 0.f;	// 남은 시간은 버린다 (멈춤 방지)
			break;
		}

		m_fElapsed -= fFrameSec;

		// 다음 프레임으로
		if (m_iFrame + 1 < iCount)
		{
			Set_Frame(m_iFrame + 1);
			Emit_Through(m_iFrame, vecOutKeys);
			continue;
		}

		// 클립 끝: 끝 위치(프레임 수)의 End 키까지 발행
		Emit_Through(iCount, vecOutKeys);

		if (m_pClip->Is_Loop())
		{
			++tReport.iLoopCount;
			Set_Frame(iLoopFrom);
			Move_CursorToLoopStart();
			Emit_Through(iLoopFrom, vecOutKeys);	// 반복 직후도 닫힌 구간
			continue;
		}

		// 반복 없음: 마지막 프레임에 멈춘다. 위치는 클립 끝(= 총 시간)
		Set_Frame(iCount - 1);
		m_fElapsed = fFrameSec;
		m_bFinished = true;
		tReport.bFinished = true;
		break;
	}

	return tReport;
}

void CAnimPlayer::Seek_Frame(int32_t iFrame)
{
	if (nullptr == m_pClip)
		return;

	Set_Frame(std::clamp(iFrame, 0, m_pClip->Get_FrameCount() - 1));
	m_fElapsed = 0.f;
	Move_CursorAfter(m_iFrame);

	m_vecOpenEvents.clear();
	m_bPendingStart = false;
	m_bFinished = false;
}

void CAnimPlayer::Seek_Ms(float fMs)
{
	if (nullptr == m_pClip)
		return;

	Jump_ToMs(fMs);

	m_vecOpenEvents.clear();
	m_bPendingStart = false;
	m_bFinished = false;
}

void CAnimPlayer::Step(int32_t iDelta)
{
	if (nullptr == m_pClip)
		return;

	const int32_t iCount = m_pClip->Get_FrameCount();
	int32_t iFrame = m_iFrame + iDelta;

	if (m_pClip->Is_Loop())
		iFrame = ((iFrame % iCount) + iCount) % iCount;	// 음수도 뒤에서부터 돈다
	// 반복 없는 클립은 Seek_Frame이 범위에 붙인다

	Seek_Frame(iFrame);
}

void CAnimPlayer::Refresh_Clip(const CAnimClip* pClip)
{
	// 이전 클립을 읽지 않고 기억해 둔 시작 ms로 계산한다 (Refresh_Clip 선언 주석)
	const float fMs = nullptr == m_pClip ? 0.f : static_cast<float>(m_iFrameStartMs) + m_fElapsed * 1000.f;
	const bool bWasPending = m_bPendingStart;
	const bool bWasFinished = m_bFinished;

	m_pClip = pClip;
	m_vecOpenEvents.clear();	// 이벤트 번호가 바뀌었을 수 있다

	if (nullptr == m_pClip)
	{
		Reset_ToStart();
		return;
	}

	Jump_ToMs(fMs);

	// 아직 시작 전이었으면 프레임 0 발행을 유지, 끝난 상태는 새 클립도 반복이 없을 때만 유지
	m_bPendingStart = bWasPending && 0 == m_iFrame;
	if (m_bPendingStart)
		m_iCursor = 0;
	m_bFinished = bWasFinished && !m_pClip->Is_Loop();
}

int32_t CAnimPlayer::Get_SpriteIndex() const
{
	return nullptr == m_pClip ? -1 : m_pClip->Get_SpriteIndex(m_iFrame);
}

float CAnimPlayer::Get_ClipMs() const
{
	if (nullptr == m_pClip)
		return 0.f;

	return static_cast<float>(m_iFrameStartMs) + m_fElapsed * 1000.f;
}

void CAnimPlayer::Set_Frame(int32_t iFrame)
{
	m_iFrame = iFrame;
	m_iFrameStartMs = nullptr == m_pClip ? 0 : m_pClip->Get_FrameStartMs(iFrame);
}

void CAnimPlayer::Reset_ToStart()
{
	Set_Frame(0);
	m_fElapsed = 0.f;
	m_iCursor = 0;
	m_vecOpenEvents.clear();
	m_bPendingStart = nullptr != m_pClip;
	m_bPaused = false;
	m_bFinished = false;

	if (nullptr != m_pClip)
		m_vecOpenEvents.reserve(static_cast<size_t>(m_pClip->Get_EventCount()));
}

void CAnimPlayer::Emit_Through(int32_t iFrame, std::vector<ANIM_EVENT_KEY>& vecOutKeys)
{
	const std::vector<ANIM_EVENT_KEY>& vecKeys = m_pClip->Get_EventKeys();

	while (m_iCursor < vecKeys.size() && vecKeys[m_iCursor].iFrame <= iFrame)
	{
		const ANIM_EVENT_KEY& tKey = vecKeys[m_iCursor];
		vecOutKeys.push_back(tKey);

		if (tKey.bBegin)
			m_vecOpenEvents.push_back(tKey.iEventIndex);
		else
		{
			auto iter = std::find(m_vecOpenEvents.begin(), m_vecOpenEvents.end(), tKey.iEventIndex);
			if (iter != m_vecOpenEvents.end())
				m_vecOpenEvents.erase(iter);
		}

		++m_iCursor;
	}
}

void CAnimPlayer::Move_CursorAfter(int32_t iFrame)
{
	const std::vector<ANIM_EVENT_KEY>& vecKeys = m_pClip->Get_EventKeys();

	// iFrame 이하 키는 모두 지나간 것 → iFrame보다 큰 첫 키
	auto iter = std::partition_point(vecKeys.begin(), vecKeys.end(),
		[iFrame](const ANIM_EVENT_KEY& tKey) { return tKey.iFrame <= iFrame; });
	m_iCursor = static_cast<size_t>(iter - vecKeys.begin());
}

void CAnimPlayer::Move_CursorToLoopStart()
{
	const std::vector<ANIM_EVENT_KEY>& vecKeys = m_pClip->Get_EventKeys();
	const int32_t iLoopFrom = m_pClip->Get_LoopFrom();

	// loopFrom 위치의 End 키는 도입부 이벤트의 끝(이미 발행됨, Begin은 다시 안 나감) → 건너뛴다.
	// 같은 프레임에서 End가 Begin보다 앞에 정렬돼 있으므로 "loopFrom의 첫 Begin 키"가 시작점이다
	auto iter = std::partition_point(vecKeys.begin(), vecKeys.end(),
		[iLoopFrom](const ANIM_EVENT_KEY& tKey)
		{
			return tKey.iFrame < iLoopFrom || (tKey.iFrame == iLoopFrom && !tKey.bBegin);
		});
	m_iCursor = static_cast<size_t>(iter - vecKeys.begin());
}

void CAnimPlayer::Jump_ToMs(float fMs)
{
	const float fTotalMs = static_cast<float>(m_pClip->Get_TotalMs());
	if (!(fMs > 0.f))	// NaN·음수는 처음으로
		fMs = 0.f;
	if (fMs > fTotalMs)
		fMs = fTotalMs;

	Set_Frame(m_pClip->Find_FrameAtMs(static_cast<int32_t>(fMs)));
	m_fElapsed = (fMs - static_cast<float>(m_iFrameStartMs)) * 0.001f;
	if (m_fElapsed < 0.f)
		m_fElapsed = 0.f;

	Move_CursorAfter(m_iFrame);
}
